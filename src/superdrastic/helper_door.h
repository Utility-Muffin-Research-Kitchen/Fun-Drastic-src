/*
 * DraStic's helper threads wait until the locks they use exist.
 *
 * From SuperDrastic (https://github.com/Bananalinux/SuperDrastic, commit
 * 38ddea8, src/dsflip.c), Copyright (c) 2026 JorreFog and the SuperDrastic
 * contributors, MIT licence: see LICENSE next to this file. Changed for Fun
 * Drastic: only the four threads' start is here, it needs the known build of
 * drastic64, and it has this project's names. Included by funhook.c.
 *
 * DraStic r2.5.2.2 (aarch64) starts four of its helper threads before it
 * initialises what they wait on: pthread_create, then pthread_mutex_init twice
 * and pthread_cond_init twice. That is at 0x312ac for the thread that draws a
 * screen's lines, and at 0x597b4, three times, for the ones that draw the 3D
 * bins. A quick helper is already in pthread_cond_wait when its creator wipes
 * that condition variable. glibc keeps the waiters in the variable, so the
 * first pthread_cond_signal wakes nobody, and the game shows no frame, or
 * stops at the first one that needs that helper.
 *
 * So these four start through helper_start, which first waits for its
 * creator's second pthread_cond_init. It waits 2 s at most.
 *
 * FUN_HELPER_DOOR=0       start them the way DraStic does
 * FUN_HELPER_RACE=<ms>    the creator sleeps that long after each of the four.
 *                         Without the door that is the freeze on every start;
 *                         with it nothing changes. A test, not a setting.
 */

#define DS_HELPER_LINES 0x2fa50
#define DS_HELPER_BINS  0x58e50

#define DOORS 16
typedef struct {
    void    *(*fn)(void *);
    void     *arg;
    unsigned  off;
    int       open;
} helper_door_t;

static helper_door_t   g_doors[DOORS];
static unsigned        g_door_n;
static uintptr_t       g_door_base;      /* 0: not the known build, no doors */
static int             g_door_on, g_door_race_ms;
static pthread_once_t  g_door_once = PTHREAD_ONCE_INIT;
/* The creator's: the helper it started last, and its cond_inits since. */
static __thread helper_door_t *t_door;
static __thread int            t_door_inits;

static int  (*real_pthread_create)(pthread_t *, const pthread_attr_t *,
                                   void *(*)(void *), void *);
static int  (*real_pthread_cond_init)(pthread_cond_t *, const pthread_condattr_t *);

static void door_setup(void) {
    real_pthread_create    = dlsym(RTLD_NEXT, "pthread_create");
    real_pthread_cond_init = dlsym(RTLD_NEXT, "pthread_cond_init");
    const char *on = getenv("FUN_HELPER_DOOR"), *race = getenv("FUN_HELPER_RACE");
    g_door_on      = !(on && on[0] == '0');
    g_door_race_ms = race ? atoi(race) : 0;
    g_door_base    = drastic_is_known() ? find_exe_base() : 0;
}

static void door_sleep_us(long us) {
    struct timespec t = { us / 1000000, (us % 1000000) * 1000 };
    nanosleep(&t, NULL);
}

static void door_open(helper_door_t *d) {
    __atomic_store_n(&d->open, 1, __ATOMIC_RELEASE);
}

static void *helper_start(void *p) {
    helper_door_t *d = p;
    void *(*fn)(void *) = d->fn;
    void *arg = d->arg;
    int i = 0;
    while (i < 20000 && !__atomic_load_n(&d->open, __ATOMIC_ACQUIRE)) {
        door_sleep_us(100);
        i++;
    }
    if (i == 20000)
        fprintf(stderr, "[fun] helper +0x%x: its locks didn't come in 2 s\n", d->off);
    else if (g_door_race_ms || fun_evlog())
        fprintf(stderr, "[fun] helper +0x%x: waited for its locks\n", d->off);
    return fn(arg);
}

int pthread_create(pthread_t *th, const pthread_attr_t *attr,
                   void *(*fn)(void *), void *arg) {
    pthread_once(&g_door_once, door_setup);
    uintptr_t off = (uintptr_t)fn - g_door_base;
    if (!g_door_base || (off != DS_HELPER_LINES && off != DS_HELPER_BINS))
        return real_pthread_create(th, attr, fn, arg);

    helper_door_t *d = NULL;
    if (g_door_on) {
        if (t_door) door_open(t_door);   /* never leave the one before waiting */
        d = &g_doors[__atomic_fetch_add(&g_door_n, 1, __ATOMIC_RELAXED) % DOORS];
        *d = (helper_door_t){ .fn = fn, .arg = arg, .off = (unsigned)off };
        t_door = d;
        t_door_inits = 0;
    }
    int r = d ? real_pthread_create(th, attr, helper_start, d)
              : real_pthread_create(th, attr, fn, arg);
    if (r) t_door = NULL;                /* no thread, nobody at the door */
    if (g_door_race_ms > 0) door_sleep_us(g_door_race_ms * 1000L);
    return r;
}

int pthread_cond_init(pthread_cond_t *c, const pthread_condattr_t *a) {
    pthread_once(&g_door_once, door_setup);
    int r = real_pthread_cond_init(c, a);
    if (t_door && ++t_door_inits == 2) {
        door_open(t_door);
        t_door = NULL;
    }
    return r;
}
