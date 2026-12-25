/* SPDX-License-Identifier: GPL-3.0-only */
#include "bb_slots.h"
#include "bb_store.h"
#include "bb_crc.h"
#include <string.h>

/* A header in sector zero cannot authorize erasing another sector. */
enum { HEAD = 16, DATA = BB_SLOT_SECTOR - HEAD, MAX_SECTORS = 31 };
static const uint8_t CLAIM[4] = {'B', 'B', 'S', '3'};
#define get32 bb_get32
#define put32 bb_put32
#define crc32 bb_crc32
static uint32_t sectors_of(uint32_t bytes) { return (bytes + DATA - 1u) / DATA; }
static int blank(const uint8_t *p, uint32_t n)
{
    for (uint32_t i = 0; i < n; i++) if (p[i] != 0xFFu) return 0;
    return 1;
}
static int geometry(const bb_flash *f)
{
    return f && f->slot_bytes >= BB_SLOT_SECTOR && f->slot_bytes % BB_SLOT_SECTOR == 0 &&
           f->slot_bytes / BB_SLOT_SECTOR <= MAX_SECTORS;
}
/* Returns used-sector count for a valid per-sector header, otherwise zero. */
static uint32_t header(const uint8_t *p, int slot, uint32_t sector, uint32_t limit)
{
    if (memcmp(p, CLAIM, 4) || p[4] != (uint8_t)slot || p[5] != sector || p[7] != 0xA5u ||
        p[6] < sector + 1u || p[6] > limit || get32(p + 12) != crc32(p, 12)) return 0;
    return p[6];
}
static void make_header(uint8_t *p, int slot, uint32_t sector, uint32_t used)
{
    memcpy(p, CLAIM, 4);
    p[4] = (uint8_t)slot; p[5] = (uint8_t)sector; p[6] = (uint8_t)used; p[7] = 0xA5u;
    put32(p + 8, crc32(p + HEAD, DATA));
    put32(p + 12, crc32(p, 12));
}

/* Reads a slot's sectors into `work` as one image: the sectors used, 0 if they are not all ours and whole. */
static int sectors(const bb_flash *f, int slot, uint8_t *work, uint32_t *span)
{
    if (!geometry(f)) return 0;
    uint32_t limit = f->slot_bytes / BB_SLOT_SECTOR, used = 0;
    uint32_t base = f->base + (uint32_t)slot * f->slot_bytes;
    for (uint32_t s = 0; s < (used ? used : 1u); s++) {
        uint8_t *raw = work + s * BB_SLOT_SECTOR;
        if (f->read(f->ctx, base + s * BB_SLOT_SECTOR, raw, BB_SLOT_SECTOR)) return BB_SLOTS_VERIFY;
        uint32_t n = header(raw, slot, s, limit);
        if (!n || (used && n != used) || crc32(raw + HEAD, DATA) != get32(raw + 8)) return 0;
        used = n;
        memmove(work + s * DATA, raw + HEAD, DATA);
    }
    *span = used;
    return 1;
}
static int good(const bb_flash *f, int slot, uint8_t *work, uint32_t *count, uint32_t *bytes)
{
    uint32_t used = 0;
    int rc = sectors(f, slot, work, &used);
    if (rc != 1) return rc;
    if (!bb_store_check(work, used * DATA, count)) return 0;
    uint32_t nbytes = BB_STORE_HEAD + get32(work + 12);
    if (nbytes > used * DATA || sectors_of(nbytes) != used) return 0;
    if (bytes) *bytes = nbytes;
    return 1;
}
/* A whole set of ours from a LATER build, which this one cannot read: every sector's claim and CRC hold. It is
 * somebody's work, so a save never goes over it (Ravel 1.24.1 lost banks this way). */
static int newer(const bb_flash *f, int slot, uint8_t *work, uint32_t *count)
{
    uint32_t used = 0;
    int rc = sectors(f, slot, work, &used);
    return rc != 1 ? rc : bb_store_newer(work, used * DATA, count);
}

int bb_slots_newest(const bb_flash *f, uint8_t *work, uint32_t *count, uint32_t *bytes)
{
    uint32_t c[2] = {0, 0}, b[2] = {0, 0};
    int ok[2] = {good(f, 0, work, &c[0], &b[0]), good(f, 1, work, &c[1], &b[1])};
    if (ok[0]<0 || ok[1]<0) return BB_SLOTS_VERIFY;
    int best = ok[0] && (!ok[1] || (int32_t)(c[0]-c[1]) > 0) ? 0 : ok[1] ? 1 : -1;
    if (best < 0) return -1;
    if (good(f,best,work,&c[best],&b[best])!=1) return BB_SLOTS_VERIFY;
    if (count) *count = c[best];
    if (bytes) *bytes = b[best];
    return best;
}

int bb_slots_target(const bb_flash *f, uint8_t *work, uint32_t *next_count)
{
    uint32_t count = 0, later[2] = {0, 0};
    int newest = bb_slots_newest(f, work, &count, 0);
    if (newest < -1) return newest;
    int slot = newest == 0 ? 1 : 0;
    int kept[2] = {newer(f, 0, work, &later[0]), newer(f, 1, work, &later[1])};
    if (kept[0] < 0 || kept[1] < 0) return BB_SLOTS_VERIFY;
    if (newest < 0) count = 0;
    /* the save must be the newest when the later build comes back, so it counts on from that build's set too */
    for (int i = 0; i < 2; i++) if (kept[i] && (int32_t)(later[i] - count) > 0) count = later[i];
    if (kept[slot]) {
        if (kept[!slot]) return BB_SLOTS_FOREIGN;           /* both hold a later build's sets: nothing is written */
        slot = !slot;                                        /* over this build's own set, not the later one */
    }
    if (next_count) *next_count = count + 1u;
    return slot;
}

int bb_slots_save(const bb_flash *f, int slot, const uint8_t *image, uint32_t bytes, uint8_t *work)
{
    if (!geometry(f) || slot < 0 || slot > 1 || !bytes || bytes > BB_STORE_MAX) return BB_SLOTS_SIZE;
    uint32_t limit = f->slot_bytes / BB_SLOT_SECTOR, need = sectors_of(bytes);
    if (need > limit || !bb_store_check(image, bytes, 0)) return BB_SLOTS_SIZE;
    uint32_t base = f->base + (uint32_t)slot * f->slot_bytes;
    uint32_t oldspan = 0, foreign = 0;
    /* No write before scanning every sector. A header claims only its own
     * sector, and its body must match the CRC or be wholly blank. */
    for (uint32_t s = 0; s < limit; s++) {
        if (f->read(f->ctx, base + s * BB_SLOT_SECTOR, work, BB_SLOT_SECTOR)) return BB_SLOTS_FOREIGN;
        if (blank(work, BB_SLOT_SECTOR)) continue;
        uint32_t used = header(work, slot, s, limit);
        if (used > oldspan) oldspan = used;
        if (!used || (crc32(work + HEAD, DATA) != get32(work + 8) && !blank(work + HEAD, DATA)))
            foreign |= 1u << s;
    }
    uint32_t span = need > oldspan ? need : oldspan;
    if (foreign & ((1u << span) - 1u)) return BB_SLOTS_FOREIGN;
    for (uint32_t s = span; s-- > 0;) if (f->erase(f->ctx, base + s * BB_SLOT_SECTOR)) return BB_SLOTS_ERASE;
    for (uint32_t s = 0; s < need; s++) {
        uint32_t at = s * DATA, left = bytes - at, n = left > DATA ? DATA : left;
        memset(work, 0xFF, BB_SLOT_SECTOR);
        memcpy(work + HEAD, image + at, n);
        make_header(work, slot, s, need);
        /* A cut between these calls leaves an identifiable empty sector;
         * an interrupted body write with a bad CRC fails closed. */
        if (f->program(f->ctx, base + s * BB_SLOT_SECTOR, work, HEAD)) return BB_SLOTS_PROGRAM;
        if (f->program(f->ctx, base + s * BB_SLOT_SECTOR + HEAD, work + HEAD, DATA)) return BB_SLOTS_PROGRAM;
    }
    uint32_t count, got;
    if (good(f, slot, work, &count, &got)!=1 || got != bytes || memcmp(work, image, bytes)) return BB_SLOTS_VERIFY;
    return BB_SLOTS_OK;
}

int bb_slots_move(const bb_flash *from, const bb_flash *to, uint8_t *work, uint8_t *image)
{
    uint32_t count = 0, bytes = 0, mine = 0, later = 0, next = 0;
    int here = bb_slots_newest(to, work, &mine, 0);
    if (here < -1) return here;                                  /* the new place cannot be read */
    for (int i = 0; i < 2; i++) {
        int rc = newer(to, i, work, &later);
        if (rc < 0) return rc;
        if (rc) return 0;                                         /* a later build's set: it is the newer work */
    }
    int old = bb_slots_newest(from, work, &count, &bytes);
    if (old < 0) return old == -1 ? 0 : old;
    if (here >= 0 && (int32_t)(count - mine) <= 0) return 0;     /* the new place's set is as new or newer */
    if (bytes > BB_STORE_MAX) return BB_SLOTS_SIZE;
    memcpy(image, work, bytes);
    int slot = here < 0 ? 0 : bb_slots_target(to, work, &next);  /* beside the set kept here, never over it */
    if (slot < 0) return slot;
    int rc = bb_slots_save(to, slot, image, bytes, work);
    return rc == BB_SLOTS_OK ? 1 : rc;
}
