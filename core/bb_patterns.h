/* SPDX-License-Identifier: GPL-3.0-only */
/* The existing panel exposes eight places. The original bank uses an 8 KiB
 * packed array; the target's optional pool adapter uses 24 KiB and immutable
 * revisions. The foreground owns bank mutation. The audio interrupt only
 * trades the separate full-pattern stage at a bar line. */
#ifndef BB_PATTERNS_H
#define BB_PATTERNS_H
#include "bb_seq.h"
#if defined(BB_PATTERN_POOL) && BB_PATTERN_POOL
#include "bb_pattern_slots.h"
enum { BB_PANEL_PATTERNS = 8, BB_PATTERNS = 16, BB_BANK_BYTES = 24 * 1024 };
#else
enum { BB_PANEL_PATTERNS = 8, BB_PATTERNS = 8, BB_BANK_BYTES = 8192 };
#endif
void bb_bank_clear(void);
int bb_bank_has(unsigned slot);
unsigned bb_bank_used(void);                               /* bytes of the bank in use */
unsigned bb_bank_bytes(unsigned slot);                     /* a place's compact pattern: how long, and where (0 if empty) */
/* Borrowed bytes remain valid until the next bank mutation. */
const uint8_t *bb_bank_data(unsigned slot, unsigned *loop);
/* Keep a pattern in a place. 0 if there is no room: what the place held before is still there. */
int bb_bank_put(unsigned slot, const bb_pattern *p, unsigned loop);
/* The same from compact bytes (a saved set). Checked whole first; 0 and nothing changed if they are not a pattern. */
int bb_bank_put_bytes(unsigned slot, const uint8_t *src, unsigned bytes, unsigned loop);
int bb_bank_valid(const uint8_t *src, unsigned bytes);     /* compact bytes are a pattern this instrument would play; nothing is unpacked */
int bb_bank_get(unsigned slot, bb_pattern *p, unsigned *loop);
void bb_bank_drop(unsigned slot);
bb_pattern *bb_bank_stage(void);                           /* the one spare pattern: the next to play, then the last played */
#if defined(BB_PATTERN_POOL) && BB_PATTERN_POOL
/* The audio reader borrows one immutable bank view. Mutating the bank can
 * invalidate it, so the foreground clears this pin before writing and selects
 * the new active slot only after publication. */
void bb_bank_active_clear(void);
int bb_bank_active_set(unsigned slot);
const bb_pattern_compact_view *bb_bank_active_view(void);
#endif
#endif
