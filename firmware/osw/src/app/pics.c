// The SSTV pictures, see pics.h.
// SPDX-License-Identifier: MIT
#include "pics.h"

#include <string.h>

#include "app.h"
#include "rx.h"
#include "sstvrx.h"
#include "tx.h"
#include "util.h"
#include "vmem.h"

#define MAGIC 0x5057534Fu         // "OSWP"
#define DATA HAL_PICS_SECTOR      // where the pixels begin
#define BLOCKS (PICS_BYTES / HAL_PICS_SECTOR)
#define MARKS HAL_PICS_PAGE       // the second page: a bit cleared per change of the mark
_Static_assert(PICS_BYTES % HAL_PICS_SECTOR == 0 && DATA + PICS_BYTES <= HAL_PICS_SIZE, "a picture fits into its place");

typedef struct {
    uint32_t magic, seq;
    pics_info i;
    uint32_t crc, spare;          // of the bytes before it
} pic_head;
_Static_assert(sizeof(pic_head) <= HAL_PICS_PAGE, "the header is one page");

pics_ram g_pic;

static struct {
    bool on;
    int8_t place;
    uint8_t step;                 // 0: the header's sector, then the blocks of the picture, then the header
    const uint16_t *img;
    pics_info i;
    const char *error;
    uint32_t seq;                 // the highest number so far: none comes twice, though its picture may be gone
    bool put;                     // a picture from the PC: its place is taken, ...
    uint32_t put_off, put_ms;     // ... its next byte, and when the last ones came
} P;

static const pic_head *head(int place) {
    if (place < 0 || place >= HAL_PICS_N)
        return NULL;
    const pic_head *h = (const pic_head *)(const void *)hal_pics(place);
    return h->magic == MAGIC && h->crc == osw_crc32(0, h, offsetof(pic_head, crc)) ? h : NULL;
}

const pics_info *pics_get(int place) {
    const pic_head *h = head(place);
    return h ? &h->i : NULL;
}

const uint16_t *pics_pixels(int place) {
    return (const uint16_t *)(const void *)(hal_pics(place) + DATA);
}

uint32_t pics_seq(int place) {
    const pic_head *h = head(place);
    return h ? h->seq : 0;
}

static uint32_t marks(int place) {   // how often the mark has changed
    const uint8_t *p = hal_pics(place) + MARKS;
    uint32_t n = 0;
    while (n < 8u * HAL_PICS_PAGE && !(p[n / 8] >> n % 8 & 1))
        n++;
    return n;
}

bool pics_marked(int place) {
    return head(place) && (marks(place) & 1u);
}

int pics_room(void) {
    int best = -1, base = -1;
    for (int k = 0; k < PICS_N; k++) {
        if ((P.on || P.put) && k == P.place)
            continue;
        if (!head(k))
            return k;
        if (pics_marked(k))
            continue;
        if (k == g_pic.base)
            base = k;
        else if (best < 0 || pics_seq(k) < pics_seq(best))
            best = k;
    }
    return best >= 0 ? best : base;
}

void pics_none(uint16_t *img) {
    memset(&g_pic, 0, sizeof g_pic);
    g_pic.img = img;
    g_pic.kept = g_pic.base = -1;
}

static bool write_head(int place, const pics_info *i, uint32_t seq) {
    uint8_t page[HAL_PICS_PAGE];
    pic_head h;
    memset(&h, 0, sizeof h);
    h.magic = MAGIC;
    h.seq = seq;
    h.i = *i;
    h.crc = osw_crc32(0, &h, offsetof(pic_head, crc));
    memset(page, 0xFF, sizeof page);
    memcpy(page, &h, sizeof h);
    return hal_pics_page(place, 0, page) && head(place);
}

static void next_seq(void) {      // P.seq for the next picture; before its place is erased, which may hold the newest
    for (int k = 0; k < HAL_PICS_N; k++)
        P.seq = pics_seq(k) > P.seq ? pics_seq(k) : P.seq;
    P.seq++;
}

static const char *why_not(void) {   // the flash cannot be written now
    const sstv_rx *d = sstvrx_dsp();
    if (d && d->state == SSTV_PICTURE)         // the gaps in the receiver's sound would cost it lines
        return "a picture is being received";
    if (P.on || P.put)
        return "a picture is being kept";
    if (tx_active())
        return "the radio transmits";
    if (vmem_busy())
        return "a voice memory is busy";
    return NULL;
}

// ---------------------------------------------------------------- keeping
const char *pics_save(int place, const uint16_t *img, const pics_info *i) {
    const char *why = why_not();
    if (why)
        return why;
    if (place < 0 || place >= HAL_PICS_N || !img)
        return "no such place";
    P.on = true;
    P.place = (int8_t)place;
    P.step = 0;
    P.img = img;
    P.i = *i;
    P.error = NULL;
    next_seq();
    if (img == g_pic.img || g_pic.kept == place)
        g_pic.kept = -1;
    return NULL;
}

const char *pics_keep(void) {
    if (!g_pic.img || g_pic.i.kind == PICS_NONE)
        return "there is no picture in the SSTV screen's memory";
    if (g_pic.kept >= 0 && g_pic.kept < PICS_N)
        return "it is kept already";
    int place = pics_room();
    if (place < 0)
        return "all eight places are marked";
    return pics_save(place, g_pic.img, &g_pic.i);
}

static void done(const char *error) {
    P.on = false;
    P.error = error;
    g_rx.hush = false;
    if (!error && P.img == g_pic.img)
        g_pic.kept = P.place;
}

static bool block(uint32_t off, const uint8_t *src) {   // a sector of the picture, and does the flash hold it?
    uint8_t page[HAL_PICS_PAGE];   // the picture may lie in the flash itself, which nobody reads while it is written
    if (!hal_pics_erase(P.place, off))
        return false;
    for (uint32_t k = 0; k < HAL_PICS_SECTOR; k += HAL_PICS_PAGE) {
        memcpy(page, src + k, sizeof page);
        if (!hal_pics_page(P.place, off + k, page))
            return false;
    }
    return !memcmp(hal_pics(P.place) + off, src, HAL_PICS_SECTOR);
}

void pics_poll(void) {
    if (P.put && hal_ms() - P.put_ms > 10000u)
        P.put = false;                         // the PC has gone
    if (!P.on || tx_active() || vmem_busy())   // a flash write parks core 1, and with it the transmitter
        return;
    g_rx.hush = true;
    bool ok;
    if (P.step == 0)
        ok = hal_pics_erase(P.place, 0);       // from now on the place is empty
    else if (P.step <= BLOCKS)
        ok = block(DATA + (P.step - 1u) * HAL_PICS_SECTOR,
                   (const uint8_t *)P.img + (P.step - 1u) * HAL_PICS_SECTOR);
    else
        ok = write_head(P.place, &P.i, P.seq);
    if (!ok)
        done("the flash write failed");
    else if (P.step++ > BLOCKS)
        done(NULL);
}

bool pics_busy(void) {
    return P.on;
}

bool pics_writing(int place) {
    return (P.on || P.put) && P.place == place;
}

int pics_done_pct(void) {
    return P.on ? P.step * 100 / (int)(BLOCKS + 2u) : 100;
}

bool pics_finish(void) {
    while (P.on) {
        if (tx_active() || vmem_busy()) {
            done("the radio transmits");
            return false;
        }
        pics_poll();
    }
    return !P.error;
}

const char *pics_error(void) {
    return P.error;
}

// ---------------------------------------------------------------- the mark, deleting
const char *pics_mark(int place, bool on) {
    const pic_head *h = head(place);
    if (place >= PICS_N || !h)
        return "no picture in this place";
    if (pics_marked(place) == on)
        return NULL;
    const char *why = why_not();
    if (why)
        return why;
    uint32_t n = marks(place);
    if (n >= 8u * HAL_PICS_PAGE - 1u) {        // no bit left: the header anew, without a mark
        pic_head keep = *h;
        if (!hal_pics_erase(place, 0) || !write_head(place, &keep.i, keep.seq))
            return "the flash write failed";
        if (!on)
            return NULL;
        n = 0;
    }
    uint8_t page[HAL_PICS_PAGE];
    memset(page, 0xFF, sizeof page);
    page[n / 8] = (uint8_t)~(1u << n % 8);     // the other bits stay as they are
    return hal_pics_page(place, MARKS, page) ? NULL : "the flash write failed";
}

const char *pics_delete(int place) {
    if (!head(place))
        return "no picture in this place";
    const char *why = why_not();
    if (why)
        return why;
    if (g_pic.kept == place)
        g_pic.kept = -1;
    return hal_pics_erase(place, 0) ? NULL : "the flash write failed";
}

// ---------------------------------------------------------------- from the PC
const char *pics_put_begin(int *place) {
    P.put = false;                             // one that was cut short
    const char *why = why_not();
    if (why)
        return why;
    int k = pics_room();
    if (k < 0)
        return "all eight places are marked";
    next_seq();
    if (!hal_pics_erase(k, 0))
        return "the flash write failed";
    if (g_pic.kept == k)
        g_pic.kept = -1;
    P.put = true;
    P.place = (int8_t)k;
    P.put_off = 0;
    P.put_ms = hal_ms();
    *place = k;
    return NULL;
}

const char *pics_put(uint32_t off, const uint8_t *b) {
    if (!P.put || off != P.put_off || off + PICS_PUT_N > PICS_BYTES)
        return "not the next part";
    if (tx_active())
        return "the radio transmits";
    if (off % HAL_PICS_SECTOR == 0 && !hal_pics_erase(P.place, DATA + off))
        return "the flash write failed";
    uint8_t page[HAL_PICS_PAGE];               // half of it: the other half stays as it is
    memset(page, 0xFF, sizeof page);
    memcpy(&page[off % HAL_PICS_PAGE], b, PICS_PUT_N);
    if (!hal_pics_page(P.place, DATA + off - off % HAL_PICS_PAGE, page) ||
        memcmp(hal_pics(P.place) + DATA + off, b, PICS_PUT_N))
        return "the flash write failed";
    P.put_off += PICS_PUT_N;
    P.put_ms = hal_ms();
    return NULL;
}

const char *pics_put_end(const pics_info *i) {
    if (!P.put || P.put_off != PICS_BYTES)
        return "the picture is not complete";
    P.put = false;
    return write_head(P.place, i, P.seq) ? NULL : "the flash write failed";
}

void pics_init(void) {
    memset(&P, 0, sizeof P);
    pics_none(NULL);
}
