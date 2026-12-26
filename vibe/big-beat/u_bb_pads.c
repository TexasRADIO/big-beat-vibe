/* SPDX-License-Identifier: GPL-3.0-only */
/* the instrument, unchanged: one of its units, compiled here for VIBE FM */
#include "bbv.h"
#define BB_LINKED_OUT 1
#include "../../voice/bb_pads.c"

unsigned vibe_listed_kind(unsigned e) { return engine_kind_of(e); }
