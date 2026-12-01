/*
 * Two panels, one DS screen on each (FUN_DUAL_PANEL). Included by funhook.c.
 *
 * DraStic's own window and renderer stay on the panel with the touch screen:
 * the DS touch screen, the menu, the one-panel layouts. A second fullscreen
 * window shows the other DS screen. SDL 2 textures belong to one renderer, so
 * the second window is fed from the pixels DraStic uploads its own textures
 * from, and drawn with a small GLES 2 program in its own context.
 *
 * FUN_DUAL=0         one window, as on a single-panel device
 * FUN_TOP_THREAD=1   draw the second panel on a thread of its own: the
 *                    emulation thread then pays for a copy of the frame
 * FUN_PANEL_MAIN=, FUN_PANEL_TOP=   a connector name, or an SDL display number
 */

/* ── DraStic's video state ─────────────────────────────────────────────── */

/* SDL_screen in drastic64 r2.5.2.2 (disassembly-verified: update_screen,
   set_screen_hires_mode, get_screen_ptr). update_screen copies `pixels` into
   the texture, so after it they hold the frame being presented. */
#define OFF_SDL_SCREEN 0x3f31520

typedef struct {
    SDL_Texture *tex;
    uint8_t     *pixels;
    int32_t      x, y, w, h;
    uint8_t      show, hires, pad[6];
} ds_screen_t;

typedef struct {
    ds_screen_t   screen[2];
    SDL_Window   *window;        /* 0x50 */
    SDL_Renderer *renderer;      /* 0x58 */
    SDL_Texture  *menu_tex;
    SDL_Texture  *stylus[2];
    uint8_t      *menu_pixels;
    uint32_t      format;        /* 0x80 */
    uint32_t      bits;          /* 0x84 */
    uint32_t      bytes;         /* 0x88 */
    uint8_t       gap[0xac - 0x8c];
    uint32_t      swap;          /* 0xac */
} ds_video_t;

_Static_assert(sizeof(ds_screen_t) == 0x28, "SDL_screen entry");
_Static_assert(offsetof(ds_video_t, format) == 0x80, "SDL_screen format");
_Static_assert(offsetof(ds_video_t, swap) == 0xac, "SDL_screen swap");

/* The live state, or NULL until it holds the window and renderer this hook
   handed out. A different drastic64 fails that check, and the second panel
   then stays off instead of showing some other memory. */
static ds_video_t *ds_video(void) {
    if (!app.base || !app.renderer) return NULL;
    ds_video_t *v = (ds_video_t *)(app.base + OFF_SDL_SCREEN);
    if (v->renderer != app.renderer || v->window != app.window) return NULL;
    if (v->bytes != 2 && v->bytes != 4) return NULL;
    return v;
}

/* Entry 0 is the DS's upper screen and entry 1 its touch screen, unless
   DraStic's own swap is on (screen_swap in drastic.cfg), which exchanges them
   the same way get_screen_ptr does. */
static ds_screen_t *ds_screen(ds_video_t *v, int touch) {
    return &v->screen[(touch ^ (v->swap & 1)) & 1];
}

/* DraStic destroys and recreates a texture when its resolution changes, so
   creation order isn't a screen's identity: read both from the state. */
static void dual_refresh_screens(void) {
    ds_video_t *v = ds_video();
    if (!v) return;
    app.screens[0] = ds_screen(v, 0)->tex;
    app.screens[1] = ds_screen(v, 1)->tex;
}

/* ── which SDL display is which panel ──────────────────────────────────── */

/* SDL 2's Wayland driver names a display after the monitor model, which is
   "unknown" for both panels here, and its display order is the compositor's.
   Ask the compositor for the connector names (wl_output version 4) on a
   connection of our own, and match by position. libwayland is loaded, not
   linked, like SDL. */
typedef struct { char name[32]; int x, y, have_name; } dual_out_t;
static dual_out_t g_outs[8];
static int        g_nouts;

static struct {
    void *(*ctor)(void *, uint32_t, const void *, ...);
    void *(*ctor_v)(void *, uint32_t, const void *, uint32_t, ...);
    int   (*listen)(void *, void (**)(void), void *);
    const struct { const char *name; int version; } *reg_if, *out_if;
} wlc;

static void out_geometry(void *d, void *o, int32_t x, int32_t y, int32_t pw, int32_t ph,
                         int32_t sub, const char *make, const char *model, int32_t t) {
    dual_out_t *out = d;
    (void)o; (void)pw; (void)ph; (void)sub; (void)make; (void)model; (void)t;
    out->x = x; out->y = y;
}
static void out_mode(void *d, void *o, uint32_t f, int32_t w, int32_t h, int32_t r) {
    (void)d; (void)o; (void)f; (void)w; (void)h; (void)r;
}
static void out_done(void *d, void *o) { (void)d; (void)o; }
static void out_scale(void *d, void *o, int32_t f) { (void)d; (void)o; (void)f; }
static void out_name(void *d, void *o, const char *name) {
    dual_out_t *out = d;
    (void)o;
    snprintf(out->name, sizeof(out->name), "%s", name);
    out->have_name = 1;
}
static void out_description(void *d, void *o, const char *s) { (void)d; (void)o; (void)s; }
static void (*const out_events[])(void) = {
    (void (*)(void))out_geometry, (void (*)(void))out_mode, (void (*)(void))out_done,
    (void (*)(void))out_scale, (void (*)(void))out_name, (void (*)(void))out_description,
};

static void reg_global(void *d, void *reg, uint32_t id, const char *iface, uint32_t version) {
    (void)d;
    if (strcmp(iface, "wl_output") != 0 || version < 4 || wlc.out_if->version < 4 ||
        g_nouts >= (int)(sizeof(g_outs) / sizeof(g_outs[0])))
        return;
    void *o = wlc.ctor_v(reg, 0 /* wl_registry.bind */, wlc.out_if, 4,
                         id, wlc.out_if->name, 4, NULL);
    if (!o) return;
    dual_out_t *out = &g_outs[g_nouts++];
    memset(out, 0, sizeof(*out));
    wlc.listen(o, (void (**)(void))out_events, out);
}
static void reg_remove(void *d, void *reg, uint32_t id) { (void)d; (void)reg; (void)id; }
static void (*const reg_events[])(void) = {
    (void (*)(void))reg_global, (void (*)(void))reg_remove,
};

static void dual_read_outputs(void) {
    void *lib = dlopen("libwayland-client.so.0", RTLD_NOW | RTLD_LOCAL);
    if (!lib) return;
    void *(*connect)(const char *) = dlsym(lib, "wl_display_connect");
    void  (*disconnect)(void *)    = dlsym(lib, "wl_display_disconnect");
    int   (*roundtrip)(void *)     = dlsym(lib, "wl_display_roundtrip");
    wlc.ctor   = dlsym(lib, "wl_proxy_marshal_constructor");
    wlc.ctor_v = dlsym(lib, "wl_proxy_marshal_constructor_versioned");
    wlc.listen = dlsym(lib, "wl_proxy_add_listener");
    wlc.reg_if = dlsym(lib, "wl_registry_interface");
    wlc.out_if = dlsym(lib, "wl_output_interface");
    if (!connect || !disconnect || !roundtrip || !wlc.ctor || !wlc.ctor_v ||
        !wlc.listen || !wlc.reg_if || !wlc.out_if)
        return;
    void *dpy = connect(NULL);
    if (!dpy) return;
    void *reg = wlc.ctor(dpy, 1 /* wl_display.get_registry */, wlc.reg_if, NULL);
    if (reg) {
        wlc.listen(reg, (void (**)(void))reg_events, NULL);
        roundtrip(dpy);   /* the outputs */
        roundtrip(dpy);   /* their events */
    }
    disconnect(dpy);
}

static int dual_display_for(const char *name) {
    /* By order, for a compositor that can't name its outputs. */
    if (name[0] >= '0' && name[0] <= '9') {
        int i = atoi(name);
        return i < SDL_GetNumVideoDisplays() ? i : -1;
    }
    for (int o = 0; o < g_nouts; o++) {
        if (!g_outs[o].have_name || strcmp(g_outs[o].name, name) != 0) continue;
        for (int i = 0; i < SDL_GetNumVideoDisplays(); i++) {
            SDL_Rect b;
            if (SDL_GetDisplayBounds(i, &b) == 0 && b.x == g_outs[o].x && b.y == g_outs[o].y)
                return i;
        }
    }
    /* A video driver that does name its displays after the connector. */
    for (int i = 0; i < SDL_GetNumVideoDisplays(); i++) {
        const char *n = SDL_GetDisplayName(i);
        if (n && strcmp(n, name) == 0) return i;
    }
    return -1;
}

/* ── the second panel ──────────────────────────────────────────────────── */

typedef struct {
    int      w, h, bytes;          /* bytes 0: show nothing (the panel is off) */
    int      nearest;
    unsigned mask_gen;             /* 0: no LCD mask */
    int      pen;                  /* draw the cursor at pen_x, pen_y (DS) */
    float    pen_x, pen_y;
} top_frame_t;

static struct {
    int            probed, found;  /* both panels are there */
    int            main_disp, top_disp;
    SDL_Window    *win;
    SDL_GLContext  ctx;
    int            on;             /* frames can be submitted */
    int            panel_w, panel_h;

    /* Mailbox of three: the emulation thread fills one, the newest waits, the
       presenter holds one. Only the indices are under the lock. */
    pthread_t       thread;
    int             threaded, stop;
    pthread_mutex_t mu;
    pthread_cond_t  cv;
    uint8_t        *buf[3];
    size_t          cap[3];
    top_frame_t     meta[3];
    int             fill, ready, held, fresh;

    /* GL, owned by whichever thread draws */
    int      gl_ok;
    unsigned prog, tex[2], mask_tex, cursor_tex;
    int      tex_w[2], tex_h[2], tex_bytes[2], tex_at;
    unsigned mask_gen;
    int      cursor_w, cursor_h;
    int      u_rect, u_swizzle, u_masked, u_opaque, u_tex, u_mask;

    uint32_t draws, draw_us;       /* profile */
} g_top = { .mu = PTHREAD_MUTEX_INITIALIZER, .cv = PTHREAD_COND_INITIALIZER,
            .fill = 0, .ready = 1, .held = 2, .tex_at = 0 };

static void dual_probe(void) {
    if (g_top.probed) return;
    g_top.probed = 1;
    const char *off = getenv("FUN_DUAL");
    if (off && off[0] == '0') return;
    const char *mn = getenv("FUN_PANEL_MAIN"), *tn = getenv("FUN_PANEL_TOP");
    if (!mn || !mn[0]) mn = FUN_PANEL_MAIN_NAME;
    if (!tn || !tn[0]) tn = FUN_PANEL_TOP_NAME;
    dual_read_outputs();
    g_top.main_disp = dual_display_for(mn);
    g_top.top_disp  = dual_display_for(tn);
    g_top.found = g_top.main_disp >= 0 && g_top.top_disp >= 0 &&
                  g_top.main_disp != g_top.top_disp;
    fprintf(stderr, "[fun] panels: main %s = display %d, top %s = display %d of %d%s\n",
            mn, g_top.main_disp, tn, g_top.top_disp, SDL_GetNumVideoDisplays(),
            g_top.found ? "" : " - one window");
}

static int layout_there(int layout) {
    return layout != LAYOUT_DUAL || g_top.found;
}

/* The GL subset, resolved through SDL: the hook links neither. */
#define GL_(ret, name, ...) static ret (*p_##name)(__VA_ARGS__)
GL_(unsigned, glCreateShader, unsigned);
GL_(void, glShaderSource, unsigned, int, const char *const *, const int *);
GL_(void, glCompileShader, unsigned);
GL_(void, glGetShaderiv, unsigned, unsigned, int *);
GL_(unsigned, glCreateProgram, void);
GL_(void, glAttachShader, unsigned, unsigned);
GL_(void, glBindAttribLocation, unsigned, unsigned, const char *);
GL_(void, glLinkProgram, unsigned);
GL_(void, glGetProgramiv, unsigned, unsigned, int *);
GL_(void, glUseProgram, unsigned);
GL_(int, glGetUniformLocation, unsigned, const char *);
GL_(void, glUniform1i, int, int);
GL_(void, glUniform1f, int, float);
GL_(void, glUniform4f, int, float, float, float, float);
GL_(void, glGenTextures, int, unsigned *);
GL_(void, glActiveTexture, unsigned);
GL_(void, glBindTexture, unsigned, unsigned);
GL_(void, glTexParameteri, unsigned, unsigned, int);
GL_(void, glPixelStorei, unsigned, int);
GL_(void, glTexImage2D, unsigned, int, int, int, int, int, unsigned, unsigned, const void *);
GL_(void, glTexSubImage2D, unsigned, int, int, int, int, int, unsigned, unsigned, const void *);
GL_(void, glVertexAttribPointer, unsigned, int, unsigned, unsigned char, int, const void *);
GL_(void, glEnableVertexAttribArray, unsigned);
GL_(void, glDrawArrays, unsigned, int, int);
GL_(void, glViewport, int, int, int, int);
GL_(void, glClearColor, float, float, float, float);
GL_(void, glClear, unsigned);
GL_(void, glEnable, unsigned);
GL_(void, glDisable, unsigned);
GL_(void, glBlendFunc, unsigned, unsigned);

static int top_gl_load(void) {
#define L(n) if (!(p_##n = SDL_GL_GetProcAddress(#n))) return 0
    L(glCreateShader); L(glShaderSource); L(glCompileShader); L(glGetShaderiv);
    L(glCreateProgram); L(glAttachShader); L(glBindAttribLocation); L(glLinkProgram);
    L(glGetProgramiv); L(glUseProgram); L(glGetUniformLocation); L(glUniform1i);
    L(glUniform1f); L(glUniform4f); L(glGenTextures); L(glActiveTexture);
    L(glBindTexture); L(glTexParameteri); L(glPixelStorei); L(glTexImage2D);
    L(glTexSubImage2D); L(glVertexAttribPointer); L(glEnableVertexAttribArray);
    L(glDrawArrays); L(glViewport); L(glClearColor); L(glClear); L(glEnable);
    L(glDisable); L(glBlendFunc);
#undef L
    return 1;
}

#define TGL_TEXTURE_2D     0x0DE1
#define TGL_NEAREST        0x2600
#define TGL_LINEAR         0x2601
#define TGL_CLAMP          0x812F
#define TGL_RGB            0x1907
#define TGL_RGBA           0x1908
#define TGL_UBYTE          0x1401
#define TGL_565            0x8363
#define TGL_FLOAT          0x1406
#define TGL_STRIP          0x0005
#define TGL_BLEND          0x0BE2

static unsigned top_shader(unsigned type, const char *src) {
    unsigned s = p_glCreateShader(type);
    int ok = 0;
    p_glShaderSource(s, 1, &src, NULL);
    p_glCompileShader(s);
    p_glGetShaderiv(s, 0x8B81 /* COMPILE_STATUS */, &ok);
    return ok ? s : 0;
}

static void top_tex_params(int nearest) {
    int f = nearest ? TGL_NEAREST : TGL_LINEAR;
    p_glTexParameteri(TGL_TEXTURE_2D, 0x2801 /* MIN */, f);
    p_glTexParameteri(TGL_TEXTURE_2D, 0x2800 /* MAG */, f);
    p_glTexParameteri(TGL_TEXTURE_2D, 0x2802 /* S */, TGL_CLAMP);
    p_glTexParameteri(TGL_TEXTURE_2D, 0x2803 /* T */, TGL_CLAMP);
}

static int top_gl_init(void) {
    static const char vs[] =
        "attribute vec2 p; uniform vec4 rect; varying vec2 v;\n"
        "void main() { v = p; vec2 q = rect.xy + p * rect.zw;\n"
        "  gl_Position = vec4(q.x * 2.0 - 1.0, 1.0 - q.y * 2.0, 0.0, 1.0); }\n";
    static const char fs[] =
        "#ifdef GL_FRAGMENT_PRECISION_HIGH\n"
        "precision highp float;\n"
        "#else\n"
        "precision mediump float;\n"
        "#endif\n"
        "varying vec2 v; uniform sampler2D tex, mask;\n"
        "uniform float swizzle, masked, opaque;\n"
        "void main() { vec4 c = texture2D(tex, v);\n"
        "  if (swizzle > 0.5) c = c.bgra;\n"
        "  if (opaque > 0.5) c.a = 1.0;\n"
        "  if (masked > 0.5) c.rgb *= texture2D(mask, v).rgb;\n"
        "  gl_FragColor = c; }\n";
    if (!top_gl_load()) return 0;
    unsigned a = top_shader(0x8B31 /* VERTEX */, vs), b = top_shader(0x8B30, fs);
    int ok = 0;
    if (!a || !b) return 0;
    g_top.prog = p_glCreateProgram();
    p_glAttachShader(g_top.prog, a);
    p_glAttachShader(g_top.prog, b);
    p_glBindAttribLocation(g_top.prog, 0, "p");
    p_glLinkProgram(g_top.prog);
    p_glGetProgramiv(g_top.prog, 0x8B82 /* LINK_STATUS */, &ok);
    if (!ok) return 0;
    g_top.u_rect    = p_glGetUniformLocation(g_top.prog, "rect");
    g_top.u_swizzle = p_glGetUniformLocation(g_top.prog, "swizzle");
    g_top.u_masked  = p_glGetUniformLocation(g_top.prog, "masked");
    g_top.u_opaque  = p_glGetUniformLocation(g_top.prog, "opaque");
    g_top.u_tex     = p_glGetUniformLocation(g_top.prog, "tex");
    g_top.u_mask    = p_glGetUniformLocation(g_top.prog, "mask");
    p_glGenTextures(2, g_top.tex);
    p_glGenTextures(1, &g_top.mask_tex);
    p_glPixelStorei(0x0CF5 /* UNPACK_ALIGNMENT */, 1);
    SDL_GL_SetSwapInterval(0);
    return 1;
}

static void top_load_cursor(void) {
    char path[MAX_PATH];
    int n;
    snprintf(path, sizeof(path), "%s/res/cursor/1.png", app.drastic_dir);
    unsigned char *px = stbi_load(path, &g_top.cursor_w, &g_top.cursor_h, &n, 4);
    if (!px) { g_top.cursor_w = -1; return; }
    p_glGenTextures(1, &g_top.cursor_tex);
    p_glBindTexture(TGL_TEXTURE_2D, g_top.cursor_tex);
    top_tex_params(0);
    p_glTexImage2D(TGL_TEXTURE_2D, 0, TGL_RGBA, g_top.cursor_w, g_top.cursor_h, 0,
                   TGL_RGBA, TGL_UBYTE, px);
    stbi_image_free(px);
}

#ifdef FUN_LCD_MASK
static void top_load_mask(unsigned gen) {
    if (g_top.mask_gen == gen) return;
    g_top.mask_gen = gen;
    size_t n = (size_t)g_top.panel_w * g_top.panel_h;
    uint32_t *px = malloc(n * 4);
    if (!px) return;
    if (lcd_grid_fill(px, g_top.panel_w, g_top.panel_h)) {
        /* RGBA8888 is a packed format: R is the high byte */
        for (size_t i = 0; i < n; i++) px[i] = __builtin_bswap32(px[i]);
        p_glActiveTexture(0x84C1);
        p_glBindTexture(TGL_TEXTURE_2D, g_top.mask_tex);
        top_tex_params(1);
        p_glTexImage2D(TGL_TEXTURE_2D, 0, TGL_RGBA, g_top.panel_w, g_top.panel_h, 0,
                       TGL_RGBA, TGL_UBYTE, px);
        p_glActiveTexture(0x84C0);
    }
    free(px);
}
#endif

static uint32_t top_now_us(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint32_t)(ts.tv_sec * 1000000ull + ts.tv_nsec / 1000);
}

/* Draw one frame. The second window's context is current on this thread. */
static void top_draw(const top_frame_t *f, const uint8_t *px) {
    static const float quad[] = { 0, 0, 1, 0, 0, 1, 1, 1 };
    uint32_t t0 = top_now_us();
    if (!g_top.gl_ok) {
        g_top.gl_ok = top_gl_init() ? 1 : -1;
        if (g_top.gl_ok < 0) fprintf(stderr, "[fun] top panel: no GL program\n");
    }
    if (g_top.gl_ok < 0) return;
    int w = g_top.panel_w, h = g_top.panel_h;
    SDL_GL_GetDrawableSize(g_top.win, &w, &h);
    p_glViewport(0, 0, w, h);
    p_glClearColor(0, 0, 0, 1);
    p_glClear(0x4000);
    if (f->bytes) {
        int at = g_top.tex_at ^= 1;   /* not the one the last frame draws from */
        unsigned fmt = f->bytes == 2 ? TGL_RGB : TGL_RGBA;
        unsigned typ = f->bytes == 2 ? TGL_565 : TGL_UBYTE;
        p_glActiveTexture(0x84C0);
        p_glBindTexture(TGL_TEXTURE_2D, g_top.tex[at]);
        top_tex_params(f->nearest);
        if (g_top.tex_w[at] != f->w || g_top.tex_h[at] != f->h ||
            g_top.tex_bytes[at] != f->bytes) {
            p_glTexImage2D(TGL_TEXTURE_2D, 0, fmt, f->w, f->h, 0, fmt, typ, px);
            g_top.tex_w[at] = f->w; g_top.tex_h[at] = f->h; g_top.tex_bytes[at] = f->bytes;
        } else {
            p_glTexSubImage2D(TGL_TEXTURE_2D, 0, 0, 0, f->w, f->h, fmt, typ, px);
        }
        p_glUseProgram(g_top.prog);
        p_glUniform1i(g_top.u_tex, 0);
        p_glUniform1i(g_top.u_mask, 1);
        p_glUniform1f(g_top.u_swizzle, f->bytes == 4 ? 1.0f : 0.0f);
        p_glUniform1f(g_top.u_opaque, 1.0f);
#ifdef FUN_LCD_MASK
        if (f->mask_gen) top_load_mask(f->mask_gen);
        p_glUniform1f(g_top.u_masked, f->mask_gen ? 1.0f : 0.0f);
#else
        p_glUniform1f(g_top.u_masked, 0.0f);
#endif
        p_glUniform4f(g_top.u_rect, 0, 0, 1, 1);
        p_glVertexAttribPointer(0, 2, TGL_FLOAT, 0, 0, quad);
        p_glEnableVertexAttribArray(0);
        p_glDisable(TGL_BLEND);
        p_glDrawArrays(TGL_STRIP, 0, 4);
        if (f->pen) {
            if (!g_top.cursor_tex && g_top.cursor_w >= 0) top_load_cursor();
            if (g_top.cursor_tex) {
                /* the size and origin the main panel's cursor has */
                float s = (float)h / 480.0f;
                p_glBindTexture(TGL_TEXTURE_2D, g_top.cursor_tex);
                p_glUniform1f(g_top.u_swizzle, 0.0f);
                p_glUniform1f(g_top.u_opaque, 0.0f);
                p_glUniform1f(g_top.u_masked, 0.0f);
                p_glUniform4f(g_top.u_rect, f->pen_x / 256.0f, f->pen_y / 192.0f,
                              g_top.cursor_w * s / w, g_top.cursor_h * s / h);
                p_glEnable(TGL_BLEND);
                p_glBlendFunc(0x0302, 0x0303);
                p_glDrawArrays(TGL_STRIP, 0, 4);
            }
        }
    }
    SDL_GL_SwapWindow(g_top.win);
    __atomic_add_fetch(&g_top.draw_us, top_now_us() - t0, __ATOMIC_RELAXED);
    __atomic_add_fetch(&g_top.draws, 1, __ATOMIC_RELAXED);
}

static void *top_thread(void *arg) {
    (void)arg;
    if (SDL_GL_MakeCurrent(g_top.win, g_top.ctx) != 0) {
        fprintf(stderr, "[fun] top panel: %s\n", SDL_GetError());
        return NULL;
    }
    for (;;) {
        pthread_mutex_lock(&g_top.mu);
        while (!g_top.fresh && !g_top.stop)
            pthread_cond_wait(&g_top.cv, &g_top.mu);
        if (g_top.stop) { pthread_mutex_unlock(&g_top.mu); break; }
        int t = g_top.held; g_top.held = g_top.ready; g_top.ready = t;
        g_top.fresh = 0;
        pthread_mutex_unlock(&g_top.mu);
        top_draw(&g_top.meta[g_top.held], g_top.buf[g_top.held]);
    }
    SDL_GL_MakeCurrent(g_top.win, NULL);
    return NULL;
}

/* px: the frame's pixels, for the emulation thread; the second thread has its
   own copy. */
static void top_present(const uint8_t *px) {
    if (g_top.threaded) {
        pthread_mutex_lock(&g_top.mu);
        int t = g_top.fill; g_top.fill = g_top.ready; g_top.ready = t;
        g_top.fresh = 1;
        pthread_cond_signal(&g_top.cv);
        pthread_mutex_unlock(&g_top.mu);
        return;
    }
    /* SDL's GLES renderer makes its own context current when it draws, but not
       when it binds a render target: that would land in this one. */
    SDL_Window   *win = SDL_GL_GetCurrentWindow();
    SDL_GLContext ctx = SDL_GL_GetCurrentContext();
    if (SDL_GL_MakeCurrent(g_top.win, g_top.ctx) == 0)
        top_draw(&g_top.meta[g_top.fill], px);
    if (ctx) SDL_GL_MakeCurrent(win, ctx);
}

/* Show nothing on the second panel: before the game's first frame, in the
   one-panel layouts, on the way out. Once; it then costs nothing. */
static int g_top_blank = 0;
static void top_blank(void) {
    if (!g_top.on || g_top_blank) return;
    g_top_blank = 1;
    g_top.meta[g_top.fill] = (top_frame_t){0};
    top_present(NULL);
}

/* One frame for the second panel, from DraStic's pixels. */
static void top_submit(void) {
    if (!g_top.on) return;
    ds_video_t *v = ds_video();
    if (!v || app.layout != LAYOUT_DUAL) { top_blank(); return; }
    const ds_screen_t *s = ds_screen(v, app.swap_screens ? 1 : 0);
    if (!s->pixels) { top_blank(); return; }
    int scale = s->hires ? 2 : 1;
    size_t n = (size_t)DS_W * DS_H * scale * scale * v->bytes;
    int b = g_top.fill;
    if (g_top.threaded) {
        if (g_top.cap[b] < n) {
            uint8_t *p = realloc(g_top.buf[b], n);
            if (!p) return;
            g_top.buf[b] = p;
            g_top.cap[b] = n;
        }
        memcpy(g_top.buf[b], s->pixels, n);
    }
    top_frame_t f = { .w = DS_W * scale, .h = DS_H * scale, .bytes = (int)v->bytes,
                      .nearest = app.crisp };
#ifdef FUN_LCD_MASK
    if (lcd_grid_is_enabled()) { f.mask_gen = lcd_grid_generation(); f.nearest = 1; }
#endif
    if (app.swap_screens) {   /* the touch screen is up here, so is the cursor */
        if (g_pen.down) {
            f.pen = 1; f.pen_x = (float)g_pen.x; f.pen_y = (float)g_pen.y;
        } else if (app.cursor_mode ||
                   (app.cursor_stick_seen &&
                    (app.cursor_touch_down ||
                     real_SDL_GetTicks() - app.cursor_move_ms < CURSOR_SHOW_MS))) {
            f.pen = 1; f.pen_x = app.cursor_nx; f.pen_y = app.cursor_ny;
        }
    }
    g_top.meta[b] = f;
    g_top_blank = 0;
    top_present(s->pixels);
}

/* The second window comes first, so the main one is the last to take focus.
   It has GLES 2 attributes from the start: SDL would otherwise recreate it. */
static void top_create_window(void) {
    if (!g_top.found || g_top.win) return;
    SDL_DisplayMode m;
    if (SDL_GetCurrentDisplayMode(g_top.top_disp, &m) != 0) return;
    g_top.panel_w = m.w;
    g_top.panel_h = m.h;
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    int at = SDL_WINDOWPOS_UNDEFINED_DISPLAY(g_top.top_disp);
    g_top.win = real_SDL_CreateWindow("DraStic (top)", at, at, m.w, m.h,
        SDL_WINDOW_OPENGL | SDL_WINDOW_FULLSCREEN_DESKTOP);
    if (!g_top.win) {
        fprintf(stderr, "[fun] top panel: %s\n", SDL_GetError());
        g_top.found = 0;
    }
}

static void top_start(void) {
    if (!g_top.win || g_top.ctx) return;
    const char *th = getenv("FUN_TOP_THREAD");
    SDL_Window   *win = SDL_GL_GetCurrentWindow();   /* SDL's renderer's */
    SDL_GLContext ctx = SDL_GL_GetCurrentContext();
    app.plat_busy++;
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_SHARE_WITH_CURRENT_CONTEXT, 0);
    g_top.ctx = SDL_GL_CreateContext(g_top.win);
    if (!g_top.ctx) {
        fprintf(stderr, "[fun] top panel: %s\n", SDL_GetError());
    } else {
        g_top.threaded = th && th[0] == '1';
        g_top.on = 1;
        if (g_top.threaded) {
            SDL_GL_MakeCurrent(g_top.win, NULL);   /* the thread takes it */
            if (pthread_create(&g_top.thread, NULL, top_thread, NULL) != 0)
                g_top.threaded = 0;
        }
        if (ctx) SDL_GL_MakeCurrent(win, ctx);
        top_blank();
        fprintf(stderr, "[fun] top panel: %dx%d, %s\n", g_top.panel_w, g_top.panel_h,
                g_top.threaded ? "own thread" : "emulation thread");
    }
    app.last_render_ticks = SDL_GetTicks();
    app.plat_busy--;
}

static void top_teardown(void) {
    if (!g_top.win) return;
    g_top.on = 0;
    if (g_top.threaded) {
        pthread_mutex_lock(&g_top.mu);
        g_top.stop = 1;
        pthread_cond_signal(&g_top.cv);
        pthread_mutex_unlock(&g_top.mu);
        if (!pthread_equal(pthread_self(), g_top.thread)) {
            struct timespec until;
            clock_gettime(CLOCK_REALTIME, &until);
            until.tv_sec += 1;
            if (pthread_timedjoin_np(g_top.thread, NULL, &until) != 0)
                return;   /* stuck in a swap: leave it to the exit */
        }
        g_top.threaded = 0;
    }
    if (g_top.ctx) { SDL_GL_DeleteContext(g_top.ctx); g_top.ctx = NULL; }
    if (real_SDL_DestroyWindow) real_SDL_DestroyWindow(g_top.win);
    g_top.win = NULL;
}

/* ── the pen ───────────────────────────────────────────────────────────── */

/* Where the DS touch screen is on the main panel. With one screen per panel,
   and with one screen alone, the whole panel is the touch screen even while
   it shows the other picture: swapping doesn't take touch away. */
static SDL_Rect pen_rect(void) {
    if (app.layout == LAYOUT_DUAL)
        return layout_slots[LAYOUT_DUAL][1].rect;
    if (app.layout == 1) {
        const screen_slot_t (*slots)[2] = app.pixel_perfect ? layout_slots_pp : layout_slots;
        return slots[1][0].rect;
    }
    return cursor_touch_rect();
}

/* A tap can come and go within one of DraStic's input reads, and a game may
   want to see the pen on two or three in a row: hold it down for at least
   PEN_MIN_READS of them. */
#define PEN_MIN_READS 3

static int  g_tap_pending = 0;   /* a tap in the menu, in panel pixels */
static int  g_tap_x, g_tap_y;

static void pen_drop(void) {
    g_pen.down = g_pen.lifting = 0;
}

static void pen_finger(const SDL_TouchFingerEvent *e) {
    if (!app.window || app.quitting) return;
    if (e->windowID != SDL_GetWindowID(app.window)) return;
    int w = g_vfb_w, h = g_vfb_h;
    float x = e->x * w, y = e->y * h;
    if (app.in_menu) {
        if (e->type == SDL_FINGERDOWN) {
            g_tap_pending = 1;
            g_tap_x = (int)x; g_tap_y = (int)y;
        }
        return;
    }
    if (e->type == SDL_FINGERUP) {
        if (g_pen.down && g_pen.dev == e->touchId && g_pen.id == e->fingerId)
            g_pen.lifting = 1;
        return;
    }
    if (e->type == SDL_FINGERDOWN) {
        if (g_pen.down && !g_pen.lifting) return;   /* one pen, the first finger */
    } else if (!g_pen.down || g_pen.lifting ||
               g_pen.dev != e->touchId || g_pen.id != e->fingerId) {
        return;
    }
    SDL_Rect r = pen_rect();
    if (r.w <= 0 || r.h <= 0) return;
    if (e->type == SDL_FINGERDOWN) {
        if (x < r.x || x >= r.x + r.w || y < r.y || y >= r.y + r.h) return;
        g_pen.down = 1; g_pen.lifting = 0; g_pen.reads = 0;
        g_pen.dev = e->touchId; g_pen.id = e->fingerId;
    }
    float dx = (x - r.x) * DS_W / r.w, dy = (y - r.y) * DS_H / r.h;
    g_pen.x = (uint32_t)fminf(DS_W - 1, fmaxf(0, dx));
    g_pen.y = (uint32_t)fminf(DS_H - 1, fmaxf(0, dy));
    app.cursor_nx = (float)g_pen.x;   /* the stick cursor goes on from here */
    app.cursor_ny = (float)g_pen.y;
    if (fun_evlog() && e->type == SDL_FINGERDOWN)
        fprintf(stderr, "[fun] pen %.3f,%.3f -> %u,%u\n", e->x, e->y, g_pen.x, g_pen.y);
    nds_touch_enforce();
}

/* DraStic has read all its events for this frame. */
static void pen_read(void) {
    if (!g_pen.down) return;
    if (++g_pen.reads > PEN_MIN_READS && g_pen.lifting) pen_drop();
    nds_touch_enforce();
}

/* Touch and mouse events are the hook's: DraStic truncates SDL's 0..1 finger
   positions to 0, and any mouse motion moves its own cursor. */
static int dual_event(const SDL_Event *e) {
    switch (e->type) {
    case SDL_FINGERDOWN: case SDL_FINGERMOTION: case SDL_FINGERUP:
        pen_finger(&e->tfinger);
        return 1;
    case SDL_MOUSEMOTION: case SDL_MOUSEBUTTONDOWN:
    case SDL_MOUSEBUTTONUP: case SDL_MOUSEWHEEL:
        return 1;
    default:
        return 0;
    }
}

/* ── touch in the menu ─────────────────────────────────────────────────── */

/* Every list draws its rows through draw_list_row, top to bottom, with the
   selected one marked, so a tapped row is so many steps from the selection. */
#define TAP_ROWS 32
static SDL_Rect g_tap_rows[TAP_ROWS];
static int      g_tap_nrows, g_tap_sel = -1;

static void tap_rows_reset(void) { g_tap_nrows = 0; g_tap_sel = -1; }
static void tap_row(int x, int y, int w, int h, int sel) {
    if (g_tap_nrows >= TAP_ROWS) return;
    if (sel) g_tap_sel = g_tap_nrows;
    g_tap_rows[g_tap_nrows++] = (SDL_Rect){ x, y, w, h };
}

/* The button a pending tap stands for, or -1. A tap on another row moves the
   selection there; a tap on the selected one is A, and on the value at its
   right end LEFT or RIGHT. The footer's two halves are B and A. */
static int tap_button(void (*step)(int), int modal) {
    if (!g_tap_pending) return -1;
    g_tap_pending = 0;
    int x = g_tap_x, y = g_tap_y;
    if (y >= FOOTER_Y) return x < VFB_W / 2 ? JOY_B : JOY_A;
    if (modal) return -1;   /* a popup over the rows */
    for (int i = 0; i < g_tap_nrows; i++) {
        const SDL_Rect *r = &g_tap_rows[i];
        if (x < r->x || x >= r->x + r->w || y < r->y || y >= r->y + r->h) continue;
        if (g_tap_sel < 0) return -1;
        if (i != g_tap_sel) {
            int b = i > g_tap_sel ? JOY_DOWN : JOY_UP;
            for (int n = abs(i - g_tap_sel); n > 0; n--) step(b);
            return -1;
        }
        int at = (x - r->x) * 100 / r->w;
        int has_value = app.view == VIEW_AUDIOVISUAL || app.view == VIEW_EMULATOR ||
                        app.view == VIEW_USER;
        if (has_value && at >= 55) return at >= 80 ? JOY_RIGHT : JOY_LEFT;
        return JOY_A;
    }
    return -1;
}

/* ── numbers ───────────────────────────────────────────────────────────── */

/* FUN_PROFILE=1: once a second, frames presented, frames emulated, and what
   presenting costs. FUN_BENCH=1: no frame limit and no skipped frames, so the
   emulated rate is the speed left over (DraStic's fast-forward flag, with the
   field that stops it from skipping frames, as its benchmark mode sets). With
   either, a stamp every 600 emulated frames, so two runs can be compared over
   the same stretch of a game. */
static struct {
    int      on, bench;
    uint32_t presents, reads, present_us, submit_us, t0;
    uint32_t frames;
} g_prof = { -1, 0 };

static int prof_on(void) {
    if (g_prof.on < 0) {
        const char *p = getenv("FUN_PROFILE"), *b = getenv("FUN_BENCH");
        g_prof.on    = p && *p == '1';
        g_prof.bench = b && *b == '1';
    }
    return g_prof.on;
}

static void prof_report(void) {
    uint32_t now = top_now_us();
    if (!g_prof.t0) { g_prof.t0 = now; return; }
    uint32_t dt = now - g_prof.t0;
    if (dt < 1000000) return;
    uint32_t d  = __atomic_exchange_n(&g_top.draws, 0, __ATOMIC_RELAXED);
    uint32_t du = __atomic_exchange_n(&g_top.draw_us, 0, __ATOMIC_RELAXED);
    float s = dt / 1e6f;
    fprintf(stderr, "[fun-prof] emulated %.1f presented %.1f top %.1f /s; per frame:"
            " present %u us, top copy %u us, top draw %u us\n",
            g_prof.reads / s, g_prof.presents / s, d / s,
            g_prof.presents ? g_prof.present_us / g_prof.presents : 0,
            g_prof.presents ? g_prof.submit_us / g_prof.presents : 0,
            d ? du / d : 0);
    g_prof.t0 = now;
    g_prof.presents = g_prof.reads = g_prof.present_us = g_prof.submit_us = 0;
}

/* DraStic read its input: one emulated frame. */
static void prof_frame(void) {
    g_prof.reads++;
    if (prof_on() && ++g_prof.frames % 600 == 0)
        fprintf(stderr, "[fun-bench] frame %u at %u ms\n", g_prof.frames, top_now_us() / 1000);
}

static void bench_enforce(void) {
    prof_on();
    if (!g_prof.bench || app.in_menu || app.quitting) return;
    uint8_t *sys = drastic_system();
    if (!sys) return;
    *(volatile uint32_t *)(sys + NDS_NATIVE_FF_OFF) = 1;
    *(volatile uint32_t *)(sys + 0x8a378) = 1;
}
