/* The DS pen under a finger, counted in DraStic's input reads, one a frame.

   A tap can come and go within one read, and a game may want to see the pen on
   two or three in a row, so a tap is held for PEN_DOWN_READS. A game that
   looks at every second frame also has to see the pen up between two taps, or
   it takes them for one that was dragged: a finger that lands before
   PEN_UP_READS have passed waits for them. Needs <stdint.h>, nothing else. */
#ifndef FUN_PEN_H
#define FUN_PEN_H

#define PEN_DOWN_READS 3
#define PEN_UP_READS   2

typedef struct {
    int      on;       /* a finger has this pen */
    int      lifted;   /* it is off the panel, the pen still to be seen */
    int64_t  dev, id;
    uint32_t x, y;
} pen_finger_t;

typedef struct {
    int          down, reads;    /* what the game sees, and for how many reads */
    pen_finger_t now, next;
} pen_t;

static void pen_reset(pen_t *p) {
    *p = (pen_t){ .reads = PEN_UP_READS };
}

static int pen_is(const pen_finger_t *f, int64_t dev, int64_t id) {
    return f->on && !f->lifted && f->dev == dev && f->id == id;
}

/* Puts down the finger that waited, once the pen was up for long enough. */
static int pen_due(pen_t *p) {
    if (p->down || !p->next.on || p->reads < PEN_UP_READS) return 0;
    p->now = p->next;
    p->next.on = 0;
    p->down = 1; p->reads = 0;
    return 1;
}

/* One pen, so the first finger has it; 0 when this one doesn't get it. Of
   several that come and go while the pen has to be up, the last one counts. */
static int pen_press(pen_t *p, int64_t dev, int64_t id, uint32_t x, uint32_t y) {
    if (p->now.on && !p->now.lifted)   return 0;
    if (p->next.on && !p->next.lifted) return 0;
    pen_finger_t f = { 1, 0, dev, id, x, y };
    pen_due(p);   /* the tap before this one goes first */
    if (p->down || p->reads < PEN_UP_READS) { p->next = f; return 1; }
    p->now = f;
    p->down = 1; p->reads = 0;
    return 1;
}

static void pen_move(pen_t *p, int64_t dev, int64_t id, uint32_t x, uint32_t y) {
    pen_finger_t *f = pen_is(&p->now, dev, id) ? &p->now :
                      pen_is(&p->next, dev, id) ? &p->next : 0;
    if (f) { f->x = x; f->y = y; }
}

static void pen_lift(pen_t *p, int64_t dev, int64_t id) {
    if (pen_is(&p->now, dev, id))  p->now.lifted = 1;
    if (pen_is(&p->next, dev, id)) p->next.lifted = 1;
}

/* DraStic reads its input now, after this. */
static void pen_read(pen_t *p) {
    if (p->down) {
        if (p->reads < PEN_DOWN_READS || !p->now.lifted) {
            if (p->reads < PEN_DOWN_READS) p->reads++;
            return;
        }
        p->now.on = p->down = p->reads = 0;
    } else if (pen_due(p)) {
        p->reads = 1;
        return;
    }
    if (p->reads < PEN_UP_READS) p->reads++;
}

#endif
