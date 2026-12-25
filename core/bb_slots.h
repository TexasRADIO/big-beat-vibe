/* SPDX-License-Identifier: GPL-3.0-only */
/* Big Beat: where a kept set lives in flash, with no hardware in it. Two slots; a save goes to the slot that does
 * NOT hold the newest good set, so the older one survives anything that goes wrong.
 *
 * The slots sit in flash that other FM-1 firmwares also use for their own data, so a save may only touch sectors
 * that are BLANK or ALREADY BIG BEAT'S. Every sector carries its own header
 * and payload CRC. A saved set is read only when all its sectors validate.
 * Anything else found in a sector a save would erase refuses the save before
 * a single erase or program. No button press overrides that.
 *
 * Order of work, so a save cut at any point leaves the slot recognisably ours and the other slot untouched:
 * erase every used or needed sector from the LAST to the FIRST, then program
 * each sector's claim before its body, then read all of it back. A cut during
 * the header or body itself may leave an unverifiable sector and refuse future saves;
 * the other slot remains intact. */
#ifndef BB_SLOTS_H
#define BB_SLOTS_H
#include <stdint.h>

enum { BB_SLOT_SECTOR = 4096, BB_SLOT_CLAIM = 16 };
enum { BB_SLOTS_OK = 0, BB_SLOTS_FOREIGN = -6, BB_SLOTS_ERASE = -3, BB_SLOTS_PROGRAM = -4, BB_SLOTS_VERIFY = -5, BB_SLOTS_SIZE = -2 };

typedef struct {
    int (*read)(void *ctx, uint32_t off, uint8_t *dst, uint32_t n);          /* 0 = done */
    int (*erase)(void *ctx, uint32_t off);                                    /* one 4 KiB sector */
    int (*program)(void *ctx, uint32_t off, const uint8_t *src, uint32_t n);
    void *ctx;
    uint32_t base, slot_bytes;                    /* slot 0 at base, slot 1 at base + slot_bytes; whole sectors */
} bb_flash;

/* The newest good set: 0 or 1, or -1 for none. `work` must hold slot_bytes; on success it holds that set
 * (the image for bb_store_unpack) and *bytes its length. */
int bb_slots_newest(const bb_flash *f, uint8_t *work, uint32_t *count, uint32_t *bytes);
/* Which slot the next save goes to, and the count it should carry. */
int bb_slots_target(const bb_flash *f, uint8_t *work, uint32_t *next_count);
/* Keeps `image` (from bb_store_pack, already carrying its count) in `slot`. `work` must hold slot_bytes.
 * Returns BB_SLOTS_OK or one of the errors above. BB_SLOTS_FOREIGN means nothing was erased or programmed. */
int bb_slots_save(const bb_flash *f, int slot, const uint8_t *image, uint32_t bytes, uint8_t *work);
/* Joe's option B (6 December): Big Beat's slots move to a place of their own. On the first start after the move,
 * the newest good set in the OLD place (`from`) is copied into the NEW place (`to`), keeping its count, when `to`
 * holds no good set, or only an older one (by count: a set saved after going back to an older build, which still
 * keeps its sets in the old place). The copy goes beside the set kept in `to`, never over it, and never over a later
 * build's set (then nothing is copied). `from` is only read, never erased or programmed:
 * it may belong to another firmware by then. `work` holds the larger slot_bytes, `image` BB_STORE_MAX bytes.
 * Returns 1 when a set was copied, 0 when there was nothing to do, or an error above (`to` refused or failed). */
int bb_slots_move(const bb_flash *from, const bb_flash *to, uint8_t *work, uint8_t *image);
#endif
