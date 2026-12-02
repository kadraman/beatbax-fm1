/* SPDX-License-Identifier: GPL-3.0-or-later
* Copyright (C) 2026 BeatBax FM-1 contributors
*
* MASTER pot taper shared by the device player (004) and the composer (005).
*/
#ifndef BB_MASTER_TAPER_H
#define BB_MASTER_TAPER_H

#include <stdint.h>

/* MASTER knob: audio (log) taper. The ADC reads 0..1023; index = knob>>3 gives
 * 128 steps. index 0 = mute, then a -40 dB -> 0 dB linear-in-dB curve so the
 * quiet end of the knob has usable resolution. A linear taper packed all the
 * attenuation into the last few % of rotation (full knob = deafening, half
 * knob = only -6 dB), which is why the device felt "too loud".
 *   idx 1   = -40 dB (gain 0.01)
 *   idx 32  = -30 dB (gain 0.032)
 *   idx 64  = -20 dB (gain 0.10)
 *   idx 95  = -10 dB (gain 0.32)
 *   idx 127 =   0 dB (gain 1.0) */
static const uint16_t master_taper[128] = {
        0,   328,   340,   353,   366,   379,   393,   408,   423,   439,   455,   472,
      490,   508,   527,   547,   567,   588,   610,   633,   656,   681,   706,   732,
      759,   788,   817,   847,   879,   912,   946,   981,  1017,  1055,  1095,  1135,
     1178,  1221,  1267,  1314,  1363,  1414,  1466,  1521,  1578,  1636,  1697,  1760,
     1826,  1894,  1964,  2037,  2113,  2192,  2274,  2358,  2446,  2537,  2631,  2729,
     2831,  2936,  3046,  3159,  3277,  3399,  3525,  3656,  3793,  3934,  4080,  4232,
     4390,  4553,  4722,  4898,  5081,  5270,  5466,  5669,  5880,  6099,  6326,  6562,
     6806,  7059,  7322,  7595,  7878,  8171,  8475,  8790,  9118,  9457,  9809, 10174,
    10553, 10946, 11353, 11776, 12214, 12669, 13140, 13630, 14137, 14663, 15209, 15775,
    16362, 16972, 17603, 18259, 18938, 19643, 20375, 21133, 21920, 22736, 23582, 24460,
    25370, 26315, 27294, 28310, 29364, 30457, 31591, 32767,
};

#endif /* BB_MASTER_TAPER_H */
