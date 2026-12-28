// The voice memories, see vmem.h.
// SPDX-License-Identifier: MIT
#include "vmem.h"

#include <stdio.h>
#include <string.h>

#include "adpcm.h"
#include "app.h"
#include "pics.h"
#include "rx.h"
#include "tx.h"

#define MAGIC 0x56575341u      // "OSWV" little-endian ... with its complement after the count
#define DATA_OFF HAL_VMEM_PAGE
#define MAX_N ((HAL_VMEM_SIZE - DATA_OFF) * 2u)   // samples
#define RING 512u              // two pages between core 1 and core 0

typedef struct {
    uint32_t magic, n, check, spare;
} vm_head;

// ---- both: the recorder's ring and the player's state (core 0 sets them up, core 1 runs them)
static struct {
    uint8_t ring[RING];
    volatile uint32_t w, r;    // bytes
    volatile bool on;
    volatile uint32_t lost, n; // samples lost, samples coded
    adpcm_state st;
    float dl[7];               // the half-band filter's delay line
    int phase;
    uint8_t nib;               // the first nibble of a byte
    bool half;
} R;

static struct {
    volatile bool on, tx, rx;  // playing; for the chain, for the loudspeaker
    volatile bool done;
    volatile uint32_t k;       // samples played at VMEM_FS
    const uint8_t *data;
    uint32_t n;
    adpcm_state st;
    float y0, y1;              // the decoded samples around the output
    int phase;
} P;

// ---- core 0
static struct {
    vmem_state state;
    int mem, repeat_s;
    uint32_t t0, sector, off;  // when the step began; erasing: the next sector; recording: the next page's offset
    bool hushed;
} V;

static const vm_head *head(int i) {
    return (const vm_head *)hal_vmem(i);
}

static uint32_t mem_n(int i) {
    if (i < 0 || i >= HAL_VMEM_N)
        return 0;
    const vm_head *h = head(i);
    return h->magic == MAGIC && h->n > 0 && h->n <= MAX_N && h->check == ~h->n ? h->n : 0;
}

float vmem_len_s(int i) {
    return (float)mem_n(i) / VMEM_FS;
}

bool vmem_busy(void) {
    return V.state != VM_IDLE;
}

static bool voice(void) {
    osw_mode m = g_app.radio.mode;
    return m == MODE_USB || m == MODE_LSB || m == MODE_AM || m == MODE_FM;
}

static void hush(bool on) {
    V.hushed = on;
    g_rx.hush = on;
}

static void player_start(int i, bool tx) {
    P.on = false;
    P.data = hal_vmem(i) + DATA_OFF;
    P.n = mem_n(i);
    P.k = 0;
    P.st = (adpcm_state){0, 0};
    P.y0 = P.y1 = 0.0f;
    P.phase = 0;
    P.done = false;
    P.tx = tx;
    P.rx = !tx;
    P.on = true;
}

static void player_stop(void) {
    P.on = P.tx = P.rx = false;
}

const char *vmem_rec(int i) {
    if (i < 0 || i >= HAL_VMEM_N)
        return "no such memory";
    if (V.state != VM_IDLE)
        return "busy: vmem stop first";
    if (app_transmitting())
        return "not while transmitting";
    if (pics_busy())
        return "an SSTV picture is being kept: a moment";
    V.state = VM_ERASE;
    V.mem = i;
    V.sector = 0;
    V.t0 = hal_ms();
    return NULL;
}

const char *vmem_play(int i, int repeat_s) {
    if (i < 0 || i >= HAL_VMEM_N)
        return "no such memory";
    if (V.state != VM_IDLE)
        return "busy: vmem stop first";
    if (!mem_n(i))
        return "the memory is empty";
    if (!voice())
        return "voice memories play in SSB, AM and FM";
    player_start(i, true);
    bool fw;
    txg_reason r = app_tx_request(TXSRC_VMEM, true, &fw);
    if (r != TXR_OK || fw) {
        player_stop();
        return fw ? "this firmware does not transmit" : txg_reason_text(r);
    }
    V.state = VM_PLAY;
    V.mem = i;
    V.repeat_s = repeat_s;
    V.t0 = hal_ms();
    return NULL;
}

const char *vmem_listen(int i) {
    if (i < 0 || i >= HAL_VMEM_N)
        return "no such memory";
    if (V.state != VM_IDLE)
        return "busy: vmem stop first";
    if (!mem_n(i))
        return "the memory is empty";
    player_start(i, false);
    V.state = VM_LISTEN;
    V.mem = i;
    V.t0 = hal_ms();
    return NULL;
}

static bool rec_pages(void) {   // the full pages of the ring into the flash
    while (R.w - R.r >= HAL_VMEM_PAGE && V.off < HAL_VMEM_SIZE) {
        if (!hal_vmem_page(V.mem, V.off, &R.ring[R.r & (RING - 1u)]))
            return false;
        R.r += HAL_VMEM_PAGE;
        V.off += HAL_VMEM_PAGE;
    }
    return true;
}

static void rec_flush(void) {   // the rest of the ring, then the header: the memory is there
    static uint8_t page[HAL_VMEM_PAGE];
    if (!rec_pages())
        return;
    uint32_t left = R.w - R.r, n = R.n;
    if ((left || R.half) && V.off < HAL_VMEM_SIZE) {
        memset(page, 0xFF, sizeof page);
        for (uint32_t k = 0; k < left && k < HAL_VMEM_PAGE; k++)
            page[k] = R.ring[(R.r + k) & (RING - 1u)];
        if (R.half && left < HAL_VMEM_PAGE)   // the last sample's nibble alone
            page[left] = (uint8_t)(R.nib | 0xF0u);
        hal_vmem_page(V.mem, V.off, page);
        R.r = R.w;
    }
    n = n < MAX_N ? n : MAX_N;
    if (n) {
        memset(page, 0xFF, sizeof page);
        vm_head h = {MAGIC, n, ~n, 0};
        memcpy(page, &h, sizeof h);
        hal_vmem_page(V.mem, 0, page);
    }
}

void vmem_stop(void) {
    vmem_state s = V.state;
    V.state = VM_IDLE;
    switch (s) {
    case VM_REC:
        R.on = false;
        rec_flush();
        hush(false);
        break;
    case VM_ERASE:
        hush(false);
        break;
    case VM_PLAY:
        tx_release(TXSRC_VMEM);
        player_stop();
        break;
    case VM_LISTEN:
    case VM_WAIT:
        player_stop();
        break;
    default:
        break;
    }
}

bool vmem_erase(int i) {
    if (i < 0 || i >= HAL_VMEM_N || V.state != VM_IDLE || app_transmitting())
        return false;
    return hal_vmem_erase(i, 0);   // the header's sector: the memory is empty
}

void vmem_poll(void) {
    uint32_t now = hal_ms();
    switch (V.state) {
    case VM_ERASE:   // one sector a poll: core 0 stays responsive
        if (app_transmitting()) {
            vmem_stop();
            return;
        }
        if (!V.sector)
            hush(true);
        if (!hal_vmem_erase(V.mem, V.sector * HAL_VMEM_SECTOR)) {
            vmem_stop();
            return;
        }
        if (++V.sector * HAL_VMEM_SECTOR >= HAL_VMEM_SIZE) {
            memset((void *)R.ring, 0xFF, sizeof R.ring);
            R.w = R.r = 0;
            R.n = R.lost = 0;
            R.st = (adpcm_state){0, 0};
            memset(R.dl, 0, sizeof R.dl);
            R.phase = 0;
            R.half = false;
            V.off = DATA_OFF;
            V.state = VM_REC;
            V.t0 = now;
            R.on = true;
        }
        return;
    case VM_REC:
        if (!rec_pages() || V.off >= HAL_VMEM_SIZE || R.n >= MAX_N || app_transmitting())
            vmem_stop();   // full
        return;
    case VM_PLAY: {
        hal_lock();
        txg_state st = g_app.txg.state;
        txg_source src = g_app.txg.src;
        hal_unlock();
        if (st == TXS_RX && now - V.t0 > 200u) {   // over (the memory's end, the PTT, a trip)
            bool whole = P.done;
            player_stop();
            if (V.repeat_s > 0 && whole) {
                V.state = VM_WAIT;
                V.t0 = now;
            } else {
                V.state = VM_IDLE;
            }
        } else if (st != TXS_RX && src != TXSRC_VMEM) {
            V.state = VM_IDLE;
            player_stop();
        }
        return;
    }
    case VM_WAIT: {   // the CQ loop listens; any other transmission ends it
        hal_lock();
        txg_state st = g_app.txg.state;
        hal_unlock();
        if (st != TXS_RX) {
            V.state = VM_IDLE;
            return;
        }
        if (now - V.t0 >= (uint32_t)V.repeat_s * 1000u) {
            int i = V.mem, rs = V.repeat_s;
            V.state = VM_IDLE;
            if (vmem_play(i, rs))
                V.state = VM_IDLE;   // refused now (the band, the protection): the loop ends
        }
        return;
    }
    case VM_LISTEN:
        if (P.done || !P.on) {
            player_stop();
            V.state = VM_IDLE;
        }
        return;
    default:
        return;
    }
}

void vmem_get(vmem_view *v) {
    memset(v, 0, sizeof *v);
    v->state = V.state;
    v->mem = V.state == VM_IDLE ? -1 : V.mem;
    v->repeat_s = V.repeat_s;
    switch (V.state) {
    case VM_REC:
        v->s = (float)R.n / VMEM_FS;
        break;
    case VM_PLAY:
    case VM_LISTEN:
        v->s = (float)P.k / VMEM_FS;
        break;
    case VM_WAIT:
        v->s = (float)(hal_ms() - V.t0) * 1e-3f;
        break;
    default:
        break;
    }
    for (int i = 0; i < HAL_VMEM_N; i++)
        v->len_s[i] = vmem_len_s(i);
    v->lost = R.lost;
}

// ---------------------------------------------------------------- core 1
bool vmem_recording(void) {
    return R.on || V.state == VM_ERASE;
}

bool vmem_listening(void) {
    return P.on && P.rx;
}

static void rec_byte(uint8_t b) {
    if (R.w - R.r >= RING) {
        R.lost += 2;
        return;
    }
    R.ring[R.w & (RING - 1u)] = b;
    R.w = R.w + 1u;
}

void vmem_rec_feed(float x) {
    if (!R.on)
        return;
    // the half-band filter (-1 0 9 16 9 0 -1) / 32, every second output: 7.8125 kHz
    memmove(R.dl, R.dl + 1, sizeof R.dl - sizeof R.dl[0]);
    R.dl[6] = x;
    if (++R.phase < 2)
        return;
    R.phase = 0;
    float y = (16.0f * R.dl[3] + 9.0f * (R.dl[2] + R.dl[4]) - (R.dl[0] + R.dl[6])) * (1.0f / 32.0f);
    float v = y * 32767.0f;
    int16_t s = (int16_t)(v > 32767.0f ? 32767 : v < -32768.0f ? -32768 : (int)v);
    if (R.n >= MAX_N)
        return;
    uint8_t nib = adpcm_encode(&R.st, s);
    R.n++;
    if (!R.half) {
        R.nib = nib;
        R.half = true;
    } else {
        rec_byte((uint8_t)(R.nib | (nib << 4)));
        R.half = false;
    }
}

static float decode_next(void) {   // the next sample at VMEM_FS, or 0 past the end
    uint32_t k = P.k;
    if (k >= P.n)
        return 0.0f;
    uint8_t b = P.data[k >> 1];
    int16_t s = adpcm_decode(&P.st, (k & 1u) ? (uint8_t)(b >> 4) : (uint8_t)(b & 15u));
    P.k = k + 1u;
    return (float)s * (1.0f / 32768.0f);
}

float vmem_next(bool *end) {
    *end = false;
    if (!P.on) {
        *end = true;
        return 0.0f;
    }
    if (P.k >= P.n && P.phase == 0) {
        P.done = true;
        P.on = false;
        *end = true;
        return 0.0f;
    }
    float y;
    if (P.phase == 0) {   // twice the rate: the samples and the means between them
        P.y0 = P.y1;
        P.y1 = decode_next();
        y = P.y0;
        P.phase = 1;
    } else {
        y = 0.5f * (P.y0 + P.y1);
        P.phase = 0;
    }
    return y;
}

// ---------------------------------------------------------------- console
static int usage(out_t *o, const char *u) {
    out_errorf(o, "usage: %s", u);
    return -1;
}

static int mem_arg(int argc, char **argv) {   // 1..4 -> 0..3, -1 if not
    long v;
    if (argc < 2 || !parse_long(argv[1], &v) || v < 1 || v > HAL_VMEM_N)
        return -1;
    return (int)v - 1;
}

static const char *state_name(vmem_state s) {
    static const char *n[] = {"idle", "erasing", "recording", "playing", "waiting", "listening"};
    return (unsigned)s < sizeof n / sizeof n[0] ? n[s] : "?";
}

static void out_view(out_t *o) {
    vmem_view v;
    vmem_get(&v);
    out_str(o, "state", state_name(v.state));
    if (v.mem >= 0) {
        out_int(o, "mem", v.mem + 1);
        out_float(o, "s", v.s, 1);
    }
    if (v.repeat_s && (v.state == VM_PLAY || v.state == VM_WAIT))
        out_int(o, "repeat_s", v.repeat_s);
    out_arr(o, "len_s");
    for (int i = 0; i < HAL_VMEM_N; i++)
        out_float(o, NULL, v.len_s[i], 1);
    out_close(o);
    if (v.lost)
        out_uint(o, "lost", v.lost);
}

static int cmd_status(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    out_view(o);
    return 0;
}

static int done(out_t *o, const char *why) {
    if (why) {
        out_errorf(o, "%s", why);
        return 1;
    }
    out_view(o);
    return 0;
}

static int cmd_rec(out_t *o, int argc, char **argv) {
    int i = mem_arg(argc, argv);
    if (i < 0)
        return usage(o, "vmem rec <1-4>   (then speak; vmem stop ends it, 33 s at most)");
    return done(o, vmem_rec(i));
}

static int cmd_play(out_t *o, int argc, char **argv) {
    int i = mem_arg(argc, argv);
    double rs = 0.0;
    if (i < 0 || (arg_kv(argc, argv, "repeat") && (!arg_double(argc, argv, "repeat", &rs) || rs < VMEM_REPEAT_MIN ||
                                                   rs > VMEM_REPEAT_MAX)))
        return usage(o, "vmem play <1-4> [repeat=<2-120 s>]");
    return done(o, vmem_play(i, (int)rs));
}

static int cmd_listen(out_t *o, int argc, char **argv) {
    int i = mem_arg(argc, argv);
    if (i < 0)
        return usage(o, "vmem listen <1-4>");
    return done(o, vmem_listen(i));
}

static int cmd_stop(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    vmem_stop();
    out_view(o);
    return 0;
}

static int cmd_erase(out_t *o, int argc, char **argv) {
    int i = mem_arg(argc, argv);
    if (i < 0)
        return usage(o, "vmem erase <1-4>");
    return done(o, vmem_erase(i) ? NULL : "busy, or transmitting");
}

static const cons_cmd k_vmem[] = {
    {"status", "", "the memories' lengths and what runs", cmd_status},
    {"rec", "<1-4>", "record from the microphone until vmem stop (33 s at most)", cmd_rec},
    {"play", "<1-4> [repeat=<s>]", "transmit it; repeat: again after s seconds of receiving, until stopped", cmd_play},
    {"listen", "<1-4>", "play it on the loudspeaker", cmd_listen},
    {"stop", "", "end the recording, the playing or the loop", cmd_stop},
    {"erase", "<1-4>", "empty a memory", cmd_erase},
};
static const cons_group g_vmem = {"vmem", "the voice memories", k_vmem, (int)(sizeof k_vmem / sizeof k_vmem[0])};

void vmem_init(cons *con) {
    memset(&V, 0, sizeof V);
    V.mem = -1;
    memset(&R, 0, sizeof R);
    memset((void *)&P, 0, sizeof P);
    if (con)
        cons_add(con, &g_vmem);
}
