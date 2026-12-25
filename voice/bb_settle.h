/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef BB_SETTLE_H
#define BB_SETTLE_H

/* Values strictly inside this band cannot affect audible output, but can make some processors run much more slowly. */
static inline float bb_settle(float x)
{
    return x < 1.0e-20f && x > -1.0e-20f ? 0.0f : x;
}

#endif
