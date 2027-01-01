#!/usr/bin/env python3
"""Write shared/microphone/microphone.wav: someone blowing into a DS microphone.

DraStic plays this file to the game while the microphone button is held. Games
don't take just any noise for blowing. Mario Kart DS, Yoshi Touch & Go and
Phantom Hourglass share one test, on 8-bit samples at 8 kHz (0 = silence). Once
a frame it looks at the last 1024 of them. For a sound like this one, between
800 and 1100 Hz, it wants:

  - at least 8 of the newest 128 samples at 125 or beyond, on either side
  - the loudest of those 128 at exactly 127. -128 counts as 128 and fails
  - hardly any wave longer than 25 samples and none longer than 50, but at
    least one of 20 or more

and it wants that two or three frames in a row, or the blowing starts over. So
the sound is noise around one pitch, loud enough to be cut off at both ends,
with a slower wave every 50 ms.

BOTTOM is -126 in 8 bits. DraStic can put the last bit of one sample on the
sample before it, and that would turn -127 into -128.

The end runs into the start, so the hook can play it round and round.

    python3 tools/gen_microphone_wav.py > shared/microphone/microphone.wav
"""

import math
import random
import struct
import sys

RATE = 16000
SAMPLES = 3 * RATE
SEED = 1

PITCH, Q = 620, 1.4         # the noise, before the slower waves
SLOW_EVERY = RATE // 20     # one slower wave in this many samples
SLOW_WIDTH = RATE // 100
SLOW_SPEED = 0.15

LOUDNESS = 36000            # RMS before it is cut off
TOP, BOTTOM = 32767, -126 * 256


def band_pass(x):
    w = 2 * math.pi * PITCH / RATE
    alpha = math.sin(w) / (2 * Q)
    b, a1, a2 = alpha / (1 + alpha), -2 * math.cos(w) / (1 + alpha), (1 - alpha) / (1 + alpha)
    x1 = x2 = y1 = y2 = 0.0
    for _ in range(2):      # the second time round starts where the end left off
        out = []
        for x0 in x:
            y0 = b * (x0 - x2) - a1 * y1 - a2 * y2
            x2, x1, y2, y1 = x1, x0, y1, y0
            out.append(y0)
    return out


def speed(i):
    """How fast the noise is read at sample i: 1, and slower around every SLOW_EVERY."""
    d = (i + SLOW_EVERY // 2) % SLOW_EVERY - SLOW_EVERY // 2
    if abs(d) >= SLOW_WIDTH / 2:
        return 1.0
    return 1 - (1 - SLOW_SPEED) * (0.5 + 0.5 * math.cos(2 * math.pi * d / SLOW_WIDTH))


def blow():
    speeds = [speed(i) for i in range(SAMPLES)]
    n = int(sum(speeds))
    rnd = random.Random(SEED)
    noise = band_pass([rnd.gauss(0, 1) for _ in range(n)])
    gain = LOUDNESS / math.sqrt(sum(v * v for v in noise) / n)
    step = n / sum(speeds)
    pos, out = 0.0, []
    for s in speeds:
        i, t = int(pos), pos % 1
        v = noise[i % n] * (1 - t) + noise[(i + 1) % n] * t
        out.append(max(BOTTOM, min(TOP, int(v * gain))))
        pos += s * step
    return out


def main():
    data = struct.pack("<%dh" % SAMPLES, *blow())
    fmt = struct.pack("<4sIHHIIHH", b"fmt ", 16, 1, 1, RATE, RATE * 2, 2, 16)
    body = b"WAVE" + fmt + struct.pack("<4sI", b"data", len(data)) + data
    sys.stdout.buffer.write(struct.pack("<4sI", b"RIFF", len(body)) + body)


if __name__ == "__main__":
    main()
