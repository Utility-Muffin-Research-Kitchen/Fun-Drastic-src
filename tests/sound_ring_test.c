/* src/sound_ring.h: after a fast forward DraStic must not wait for the queue,
   wherever the ring's two ends are, and the queue must last for one read. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "../src/sound_ring.h"

#define LATENCY 0x1000u             /* DraStic's, in samples */
#define READ    (LATENCY / 2)       /* what its sound thread takes at once */

int main(void) {
    for (uint32_t rd = 0; rd < SOUND_RING; rd += 1022)
        for (uint32_t fill = 0; fill < SOUND_RING; fill += 2) {
            uint32_t wr = (rd + fill) % SOUND_RING, w = sound_ring_cut(rd, wr, LATENCY);
            uint32_t left = (w - rd) % SOUND_RING;
            assert(w < SOUND_RING && !(w & 1));
            assert(left < LATENCY * 3 / 4);          /* audio_sync() goes on at once */
            if (fill < LATENCY * 3 / 4) assert(w == wr);
            else assert(left >= READ);               /* also if a read is going on */
        }
    puts("sound ring: ok");
    return 0;
}
