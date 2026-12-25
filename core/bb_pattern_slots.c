/* SPDX-License-Identifier: GPL-3.0-only */
#include "bb_pattern_slots.h"
#include <string.h>

enum { FREE, RESERVED, LIVE, RETIRED };

void bb_slots_init(bb_pattern_slots *p) { if (p) memset(p, 0, sizeof *p); }

int bb_slots_compact(bb_pattern_slots *p)
{
    if (!p) return 0;
    unsigned live = 0;
    for (unsigned i = 0; i < BB_SLOTS_BLOCKS; i++) {
        const bb_slots_block *b = &p->block[i];
        if (b->state == FREE) continue;
        if (b->state != LIVE || b->pins || !b->view.data) return 0;
        live++;
    }
    /* The next original block begins at or after the packed end. Blocks
     * already moved end at or before it, so they cannot be selected again. */
    unsigned end = 0;
    while (live--) {
        bb_slots_block *next = NULL;
        for (unsigned i = 0; i < BB_SLOTS_BLOCKS; i++) {
            bb_slots_block *b = &p->block[i];
            if (b->state == LIVE && b->offset >= end &&
                (!next || b->offset < next->offset)) next = b;
        }
        /* Valid pools always have exactly one next block. */
        if (!next) return 0;
        if (next->offset != end) {
            memmove(p->data + end, p->data + next->offset, next->bytes);
            next->offset = (uint16_t)end;
            next->view.data = p->data + end;
        }
        end += next->bytes;
    }
    return 1;
}

int bb_slots_replace(bb_pattern_slots *p, unsigned slot, const bb_pattern *src, unsigned loop)
{
    if (!p || !src || slot >= BB_SLOTS_COUNT || loop > BB_STEPS ||
        !p->current[slot] || p->serial == UINT32_MAX || p->revision[slot] == UINT32_MAX) return 0;
    bb_slots_block *b = &p->block[p->current[slot] - 1u];
    if (b->state != LIVE || b->pins) return 0;
    unsigned bytes = bb_pattern_compact_measure(src);
    if (!bytes || bytes >= BB_PATTERN_COMPACT_MAX) return 0;
    if (bytes > b->bytes) {
        /* A second full allocation may not fit even though replacing this
         * image would. Moving the tail requires exclusive access to every
         * live image and no outstanding reservations or pins. */
        unsigned used = 0;
        for (unsigned i = 0; i < BB_SLOTS_BLOCKS; i++) {
            const bb_slots_block *other = &p->block[i];
            if (other->state == FREE) continue;
            if (other->state != LIVE || other->pins) return 0;
            used += other->bytes;
        }
        if (used - b->bytes + bytes > BB_SLOTS_BYTES || !bb_slots_compact(p)) return 0;
        unsigned end = b->offset + b->bytes, extra = bytes - b->bytes;
        memmove(p->data + end + extra, p->data + end, used - end);
        for (unsigned i = 0; i < BB_SLOTS_BLOCKS; i++) {
            bb_slots_block *other = &p->block[i];
            if (other->state == LIVE && other->offset >= end) {
                other->offset = (uint16_t)(other->offset + extra);
                other->view.data = p->data + other->offset;
            }
        }
    }

    /* A measured sparse encoding is structurally valid by construction:
     * sparse_shape checks every referenced lock, and the encoder emits the
     * bitmap, ordered lock IDs and exact lengths consumed by view_init.
     * No reader may hold this allocation during the rewrite. */
    uint8_t *dst = p->data + b->offset;
    bb_pattern_compact_view view;
    if (bb_pattern_compact_pack(src, dst, bytes) != bytes ||
        !bb_pattern_compact_view_init(&view, dst, bytes)) return 0;
    b->view = view;
    b->bytes = (uint16_t)bytes;
    b->loop = (uint8_t)loop;
    b->serial = ++p->serial;
    b->revision = ++p->revision[slot];
    return 1;
}

static bb_slots_block *lookup(bb_pattern_slots *p, bb_slots_token t)
{
    if (!p || !t.block || t.block > BB_SLOTS_BLOCKS) return NULL;
    bb_slots_block *b = &p->block[t.block - 1u];
    return b->state != FREE && b->serial == t.serial ? b : NULL;
}

static const bb_slots_block *lookup_const(const bb_pattern_slots *p, bb_slots_token t)
{
    if (!p || !t.block || t.block > BB_SLOTS_BLOCKS) return NULL;
    const bb_slots_block *b = &p->block[t.block - 1u];
    return b->state != FREE && b->serial == t.serial ? b : NULL;
}

int bb_slots_reserve(bb_pattern_slots *p, unsigned slot, unsigned bytes, unsigned loop, bb_slots_token *ticket)
{
    if (!p || !ticket || slot >= BB_SLOTS_COUNT || loop > BB_STEPS || !bytes || bytes > BB_PATTERN_COMPACT_MAX) return 0;
    unsigned index = 0;
    while (index < BB_SLOTS_BLOCKS && p->block[index].state != FREE) index++;
    if (index == BB_SLOTS_BLOCKS || p->serial == UINT32_MAX) return 0;

    /* First fit, without moving any live, retired or reserved image. */
    unsigned at = 0;
    for (;;) {
        if (at > BB_SLOTS_BYTES || bytes > BB_SLOTS_BYTES - at) return 0;
        unsigned next = at;
        for (unsigned i = 0; i < BB_SLOTS_BLOCKS; i++) {
            const bb_slots_block *b = &p->block[i];
            if (b->state == FREE) continue;
            unsigned end = (unsigned)b->offset + b->bytes;
            if (at < end && b->offset < at + bytes && end > next) next = end;
        }
        if (next == at) break;
        at = next;
    }
    bb_slots_block *b = &p->block[index];
    memset(b, 0, sizeof *b);
    b->serial = ++p->serial;
    b->revision = p->revision[slot];
    b->offset = (uint16_t)at;
    b->bytes = (uint16_t)bytes;
    b->slot = (uint8_t)slot;
    b->loop = (uint8_t)loop;
    b->state = RESERVED;
    *ticket = (bb_slots_token){b->serial, (uint8_t)(index + 1u)};
    return 1;
}

int bb_slots_fill(bb_pattern_slots *p, bb_slots_token ticket, const uint8_t *src, unsigned bytes)
{
    bb_slots_block *b = lookup(p, ticket);
    bb_pattern_compact_view view;
    if (!b || b->state != RESERVED || b->view.data || !src || bytes != b->bytes ||
        !bb_pattern_compact_view_init(&view, src, bytes)) return 0;
    memcpy(p->data + b->offset, src, bytes);
    view.data = p->data + b->offset;
    b->view = view;
    return 1;
}

int bb_slots_pack(bb_pattern_slots *p, bb_slots_token ticket, const bb_pattern *src)
{
    bb_slots_block *b = lookup(p, ticket);
    bb_pattern_compact_view view;
    if (!b || b->state != RESERVED || b->view.data || !src) return 0;
    uint8_t *dst = p->data + b->offset;
    if (bb_pattern_compact_pack(src, dst, b->bytes) != b->bytes ||
        !bb_pattern_compact_view_init(&view, dst, b->bytes)) return 0;
    b->view = view;
    return 1;
}

static void retire_current(bb_pattern_slots *p, unsigned slot)
{
    unsigned old = p->current[slot];
    if (!old) return;
    bb_slots_block *prior = &p->block[old - 1u];
    prior->state = prior->pins ? RETIRED : FREE;
}

int bb_slots_publish(bb_pattern_slots *p, bb_slots_token ticket)
{
    bb_slots_block *b = lookup(p, ticket);
    if (!b || b->state != RESERVED || !b->view.data || b->revision != p->revision[b->slot] ||
        p->revision[b->slot] == UINT32_MAX) return 0;
    retire_current(p, b->slot);
    p->current[b->slot] = ticket.block;
    p->revision[b->slot]++;
    b->state = LIVE;
    return 1;
}

int bb_slots_cancel(bb_pattern_slots *p, bb_slots_token ticket)
{
    bb_slots_block *b = lookup(p, ticket);
    if (!b || b->state != RESERVED) return 0;
    b->state = FREE;
    return 1;
}

int bb_slots_drop(bb_pattern_slots *p, unsigned slot)
{
    if (!p || slot >= BB_SLOTS_COUNT || !p->current[slot] || p->revision[slot] == UINT32_MAX) return 0;
    retire_current(p, slot);
    p->current[slot] = 0;
    p->revision[slot]++;
    return 1;
}

int bb_slots_pin(bb_pattern_slots *p, unsigned slot, bb_slots_token *pin)
{
    if (!p || !pin || slot >= BB_SLOTS_COUNT || !p->current[slot]) return 0;
    unsigned index = p->current[slot] - 1u;
    bb_slots_block *b = &p->block[index];
    if (b->state != LIVE || b->pins == UINT16_MAX) return 0;
    b->pins++;
    *pin = (bb_slots_token){b->serial, (uint8_t)(index + 1u)};
    return 1;
}

const bb_pattern_compact_view *bb_slots_view(const bb_pattern_slots *p, bb_slots_token pin)
{
    const bb_slots_block *b = lookup_const(p, pin);
    return b && b->pins && (b->state == LIVE || b->state == RETIRED) ? &b->view : NULL;
}

int bb_slots_loop(const bb_pattern_slots *p, bb_slots_token pin, unsigned *loop)
{
    const bb_slots_block *b = lookup_const(p, pin);
    if (!loop || !b || !b->pins || (b->state != LIVE && b->state != RETIRED)) return 0;
    *loop = b->loop;
    return 1;
}

int bb_slots_unpin(bb_pattern_slots *p, bb_slots_token pin)
{
    bb_slots_block *b = lookup(p, pin);
    if (!b || !b->pins || (b->state != LIVE && b->state != RETIRED)) return 0;
    if (!--b->pins && b->state == RETIRED) b->state = FREE;
    return 1;
}
