/* DraStic's sound queue at the end of a fast forward.

   DraStic mixes into a ring of 0x10000 samples, left and right in turn, and
   then waits until less than 3/4 of its latency is queued. It doesn't
   wait during a fast forward, so the ring fills over and over, and whatever
   happens to be queued at the end has to play first: the game stood still for
   up to 0.7 s. Needs <stdint.h>, nothing else. */
#ifndef FUN_SOUND_RING_H
#define FUN_SOUND_RING_H

#define SOUND_RING 0x10000u

/* Where the ring is to be written next, for no more to be queued than DraStic
   goes on with. That is more than the sound thread takes at once (half the
   latency), so a read that is going on can't run past the end. */
static inline uint32_t sound_ring_cut(uint32_t rd, uint32_t wr, uint32_t latency) {
    uint32_t keep = (latency * 3 / 4 - 2) & ~1u;
    return ((wr - rd) & (SOUND_RING - 1)) > keep ? (rd + keep) & (SOUND_RING - 1) : wr;
}
#endif
