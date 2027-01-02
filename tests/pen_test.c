/* The pen of src/pen.h, one character for each of DraStic's input reads: what
   a game sees of a few taps. No emulator or display is needed. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../src/pen.h"

static pen_t pen;
static char  seen[64];
static int   n;

static void start(void) { pen_reset(&pen); n = 0; }

/* '.' for a pen that is up, else the x it is at, as a digit */
static void reads(int count) {
    while (count-- > 0) {
        pen_read(&pen);
        seen[n++] = pen.down ? (char)('0' + pen.now.x) : '.';
        seen[n] = '\0';
    }
}

static void expect(const char *what, const char *want) {
    if (strcmp(seen, want)) fprintf(stderr, "%s: %s, not %s\n", what, seen, want);
    assert(!strcmp(seen, want));
}

int main(void) {
    start(); reads(2);
    pen_press(&pen, 1, 0, 1, 0); pen_lift(&pen, 1, 0);
    reads(6);
    expect("a tap within one read", "..111...");

    start();
    pen_press(&pen, 1, 0, 1, 0); reads(4);
    pen_move(&pen, 1, 0, 2, 0);  reads(2);
    pen_lift(&pen, 1, 0);        reads(2);
    expect("a drag", "111122..");

    start();
    pen_press(&pen, 1, 0, 1, 0); pen_lift(&pen, 1, 0);
    pen_press(&pen, 1, 0, 2, 0); pen_lift(&pen, 1, 0);
    reads(10);
    expect("two taps within one read", "111..222..");

    start();
    pen_press(&pen, 1, 0, 1, 0); pen_lift(&pen, 1, 0); reads(2);
    pen_press(&pen, 1, 0, 2, 0); reads(6);
    pen_lift(&pen, 1, 0);        reads(2);
    expect("a tap, then a finger that stays", "111..222..");

    /* one thumb leaves as the other lands */
    start();
    pen_press(&pen, 1, 0, 1, 0); reads(6);
    pen_lift(&pen, 1, 0); pen_press(&pen, 1, 1, 2, 0); reads(4);
    pen_move(&pen, 1, 1, 3, 0); reads(1);
    pen_lift(&pen, 1, 1); reads(1);
    expect("two thumbs", "111111..223.");

    start();
    pen_press(&pen, 1, 0, 1, 0); reads(4);
    pen_lift(&pen, 1, 0); reads(1);
    pen_press(&pen, 1, 0, 2, 0); reads(4);
    expect("a finger just after the pen went up", "1111..222");

    start();
    assert(pen_press(&pen, 1, 0, 1, 0)); reads(1);
    assert(!pen_press(&pen, 1, 1, 2, 0));
    pen_move(&pen, 1, 1, 2, 0); pen_lift(&pen, 1, 1); reads(5);
    expect("a second finger", "111111");

    start();
    pen_press(&pen, 1, 0, 1, 0); pen_lift(&pen, 1, 0);
    pen_press(&pen, 1, 1, 2, 0); pen_lift(&pen, 1, 1);
    pen_press(&pen, 1, 2, 3, 0); reads(9);
    expect("the last of three", "111..3333");

    /* the third lands just before the second would be shown */
    start();
    pen_press(&pen, 1, 0, 1, 0); pen_lift(&pen, 1, 0);
    pen_press(&pen, 1, 0, 2, 0); pen_lift(&pen, 1, 0); reads(5);
    pen_press(&pen, 1, 0, 3, 0); pen_lift(&pen, 1, 0); reads(12);
    expect("three taps, the last after five reads", "111..222..333....");

    /* whenever three taps come, each place is seen once at most and in order */
    for (int a = 0; a < 12; a++) for (int b = 0; b < 12; b++) {
        start();
        pen_press(&pen, 1, 0, 1, 0); pen_lift(&pen, 1, 0); reads(a);
        pen_press(&pen, 1, 0, 2, 0); pen_lift(&pen, 1, 0); reads(b);
        pen_press(&pen, 1, 0, 3, 0); pen_lift(&pen, 1, 0); reads(16);
        char order[16] = ""; int k = 0;
        for (int i = 0; i < n; i++)
            if (seen[i] != '.' && (!i || seen[i - 1] != seen[i])) order[k++] = seen[i];
        assert(!strcmp(order, "123") || (!strcmp(order, "13") && a + b < 5));
    }

    start();
    pen_press(&pen, 1, 0, 1, 0); pen_lift(&pen, 1, 0);
    pen_press(&pen, 1, 0, 2, 0); reads(1);
    pen_reset(&pen); reads(4);
    expect("the menu opens", "1....");

    puts("pen: ok");
    return 0;
}
