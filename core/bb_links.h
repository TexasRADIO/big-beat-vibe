/* SPDX-License-Identifier: GPL-3.0-only */
/* Track links (4 December, Joe's Elixir 1.7.1 audit: "Track links respond to another track's hit, accent or silence
 * ... A kick can suppress a following hat or a rest can invite a ghost hit"; its acceptance: "one directed relation
 * with bounded event count, no loops and clear probability composition"). A contract for the sequencer, a filter
 * over one step's hits, with no panel use and nothing saved until Will's studies give it a place.
 *
 * A link: when sound FROM does something on a step (plays, plays accented, or rests after playing), then, with its
 * chance (rolled once for that event, 127 = always), sound TO is changed:
 *   MUTE    TO's hits are removed on that step and the WINDOW steps after it (0: that step alone)
 *   ACCENT  TO's hits are accented over the same steps
 *   GHOST   TO gets one soft hit WINDOW steps later, if it has none of its own there and nothing mutes it
 * Rules that keep it bounded and clear:
 *   - a sound is never both a FROM and a TO (no chains, so no loops), and never linked to itself;
 *   - events are judged on the pattern's own hits, before any link: a link cannot trigger another;
 *   - each link holds one event at a time (a new event starts it again), so a step gains at most one ghost a link;
 *   - on one step, MUTE wins: a muted sound has no hit, no ghost and no accent; then ghosts; then accents, only on
 *     what plays. Ghosts are never accented.
 * Deterministic from the state's seed. Pure: tests/test_links.c. */
#ifndef BB_LINKS_H
#define BB_LINKS_H
#include <stdint.h>
#include "bb_seq.h"

enum { BB_LINK_ON_HIT, BB_LINK_ON_ACCENT, BB_LINK_ON_REST, BB_LINK_ONS };
enum { BB_LINK_MUTE, BB_LINK_ACCENT, BB_LINK_GHOST, BB_LINK_DOES };
enum { BB_LINKS = 8, BB_LINK_WINDOW = 4 };

typedef struct { uint8_t from, to, on, does, window, chance; } bb_link;

typedef struct {
    uint8_t span[BB_LINKS];             /* MUTE/ACCENT: steps left to act on, this one included; 0 idle */
    uint8_t ghost_in[BB_LINKS];         /* GHOST: steps until it lands; 0xFF none */
    uint32_t played_before;             /* last step's own hits, for REST */
    uint32_t rng;
} bb_links_state;

/* 1 when the links may be used together: lanes in range, ON and DOES known, WINDOW 0..4, chance 0..127, no sound
 * linked to itself, none both a FROM and a TO, at most BB_LINKS */
static inline int bb_links_valid(const bb_link *l, unsigned n)
{
    if (n > BB_LINKS) return 0;
    uint32_t froms = 0, tos = 0;
    for (unsigned i = 0; i < n; i++) {
        if (l[i].from >= BB_LANES || l[i].to >= BB_LANES || l[i].from == l[i].to) return 0;
        if (l[i].on >= BB_LINK_ONS || l[i].does >= BB_LINK_DOES || l[i].window > BB_LINK_WINDOW || l[i].chance > 127) return 0;
        froms |= 1u << l[i].from; tos |= 1u << l[i].to;
    }
    return !(froms & tos);
}

static inline void bb_links_start(bb_links_state *st, uint32_t seed)
{
    for (unsigned i = 0; i < BB_LINKS; i++) { st->span[i] = 0; st->ghost_in[i] = 0xFF; }
    st->played_before = 0; st->rng = seed ? seed : 1u;
}

static inline unsigned bb_links_roll(bb_links_state *st)   /* 0..126 */
{
    uint32_t r = st->rng; r ^= r << 13; r ^= r >> 17; r ^= r << 5; st->rng = r;
    return (r >> 8) % 127u;
}

/* One step. hits and accents: bit n for sound n, the pattern's own, changed in place. ghosts: the hits this step that
 * links added (to be played softly). Invalid links (bb_links_valid) change nothing. */
static inline void bb_links_step(const bb_link *l, unsigned n, bb_links_state *st, uint32_t *hits, uint32_t *accents, uint32_t *ghosts)
{
    *ghosts = 0;
    if (!bb_links_valid(l, n)) return;
    const uint32_t own = *hits, own_accent = *accents & own;
    /* the events of this step, on the pattern's own hits */
    for (unsigned i = 0; i < n; i++) {
        const uint32_t from = 1u << l[i].from;
        int event = l[i].on == BB_LINK_ON_HIT ? (own & from) != 0
                  : l[i].on == BB_LINK_ON_ACCENT ? (own_accent & from) != 0
                  : !(own & from) && (st->played_before & from);
        if (!event || bb_links_roll(st) >= l[i].chance) continue;
        if (l[i].does == BB_LINK_GHOST) st->ghost_in[i] = l[i].window;
        else st->span[i] = (uint8_t)(l[i].window + 1u);
    }
    st->played_before = own;
    /* what acts on this step */
    uint32_t mute = 0, ghost = 0, accent = 0;
    for (unsigned i = 0; i < n; i++) {
        const uint32_t to = 1u << l[i].to;
        if (st->span[i]) { if (l[i].does == BB_LINK_MUTE) mute |= to; else accent |= to; st->span[i]--; }
        if (st->ghost_in[i] != 0xFF) { if (!st->ghost_in[i]) { ghost |= to; st->ghost_in[i] = 0xFF; } else st->ghost_in[i]--; }
    }
    ghost &= ~own & ~mute;
    *hits = (own & ~mute) | ghost;
    *accents = (*accents | accent) & own & ~mute;
    *ghosts = ghost;
}
#endif
