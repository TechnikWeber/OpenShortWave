// The QSO log, see qlog.h. The records follow one another round the 32 kB, and each carries the parity of its round in
// the magic number: the records of this round run from the first one up to the newest, followed by a blank one or one
// of the round before (a sector filled to its end leaves no blank one behind the newest); a broken record among them
// (cut short by a power cut) is passed over. Entering a sector that still holds old records erases it first, so there
// is always room ahead.
// SPDX-License-Identifier: MIT
#include "qlog.h"

#include <ctype.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "app.h"
#include "bands.h"
#include "tx.h"
#include "util.h"

#define MAGIC 0x5350u   // "PS", and the round's parity in bit 0
#define PER_SECTOR (int)(HAL_QLOG_SECTOR / sizeof(qlog_rec))
#define PER_PAGE (int)(HAL_QLOG_PAGE / sizeof(qlog_rec))
#define WAIT_N 4

static struct {
    int w;                    // the next free record
    int lap;                  // the parity of the round it is in
    int used;                 // records written (valid or not)
    int valid;
    qlog_rec wait[WAIT_N];    // QSOs waiting for the receiver, the oldest first
    int nwait;
    uint32_t written, bad;
} Q;

static const qlog_rec *at(int i) {
    return (const qlog_rec *)(const void *)(hal_qlog() + (size_t)i * sizeof(qlog_rec));
}

static bool blank(const qlog_rec *r) {
    const uint8_t *p = (const uint8_t *)r;
    for (size_t k = 0; k < sizeof *r; k++)
        if (p[k] != 0xFF)
            return false;
    return true;
}

static uint16_t crc_of(const qlog_rec *r) {
    return (uint16_t)osw_crc32(0, r, offsetof(qlog_rec, crc));
}

static bool valid(const qlog_rec *r) {
    return (r->magic | 1u) == (MAGIC | 1u) && r->crc == crc_of(r);
}

static int lap_of(const qlog_rec *r) {
    return r->magic & 1;
}

static void scan(void) {
    Q.used = Q.valid = 0;
    int any = -1;   // a valid record
    for (int i = 0; i < QLOG_N; i++) {
        const qlog_rec *r = at(i);
        if (blank(r))
            continue;
        Q.used++;
        if (valid(r)) {
            Q.valid++;
            any = i;
        }
    }
    Q.w = 0;   // the first record not written in this round: a new round begins there, after the old one's records
    Q.lap = any >= 0 ? !lap_of(at(any)) : 0;
    if (!valid(at(0)))
        return;
    int f = lap_of(at(0)), last = 0, i = 1;
    for (; i < QLOG_N; i++) {
        const qlog_rec *r = at(i);
        if (blank(r))
            break;
        if (!valid(r))
            continue;   // broken: the round may go on after it
        if (lap_of(r) != f)
            break;
        last = i;
    }
    // after the round's newest: the blank record, else the one after the newest (a sector of the round before)
    Q.w = (i < QLOG_N && blank(at(i)) ? i : last + 1) % QLOG_N;
    Q.lap = Q.w ? f : !f;
}

typedef enum { W_OK, W_LATER, W_BAD } w_result;

static w_result write_one(const qlog_rec *r) {   // W_LATER: not now (the transmitter); W_BAD: try the next record
    if (Q.w % PER_SECTOR == 0) {   // a new sector: make room
        int s = Q.w / PER_SECTOR, lost = 0, gone = 0;
        for (int i = 0; i < PER_SECTOR; i++) {
            const qlog_rec *o = at(s * PER_SECTOR + i);
            gone += !blank(o);
            lost += !blank(o) && valid(o);
        }
        if (gone) {
            if (!hal_qlog_erase((uint32_t)s * HAL_QLOG_SECTOR))
                return W_LATER;
            Q.used -= gone;
            Q.valid -= lost;
        }
    }
    static uint8_t page[HAL_QLOG_PAGE];
    qlog_rec rec = *r;
    rec.magic = (uint16_t)(MAGIC | (unsigned)Q.lap);
    rec.crc = crc_of(&rec);
    memset(page, 0xFF, sizeof page);
    memcpy(page + (size_t)(Q.w % PER_PAGE) * sizeof rec, &rec, sizeof rec);
    uint32_t off = (uint32_t)(Q.w / PER_PAGE) * HAL_QLOG_PAGE;
    bool fresh = blank(at(Q.w));
    if (!hal_qlog_page(off, page))
        return W_LATER;
    bool ok = valid(at(Q.w));
    Q.used += fresh;
    Q.valid += ok;
    Q.w = (Q.w + 1) % QLOG_N;
    if (Q.w == 0)
        Q.lap ^= 1;
    if (ok)
        return W_OK;
    Q.bad++;   // that record was not blank after all: the QSO goes into the next one
    return W_BAD;
}

void qlog_poll(void) {
    if (!Q.nwait || tx_active())
        return;
    for (int tries = 0; tries < 4 && Q.nwait; tries++) {
        w_result w = write_one(&Q.wait[0]);
        if (w == W_LATER)
            return;
        if (w == W_OK) {
            Q.written++;
            Q.nwait--;
            memmove(&Q.wait[0], &Q.wait[1], sizeof Q.wait[0] * (size_t)Q.nwait);
        }
    }
}

bool qlog_add(const qlog_rec *r) {
    if (Q.nwait >= WAIT_N)
        return false;
    Q.wait[Q.nwait++] = *r;   // its magic number and CRC when it is written
    return true;
}

int qlog_count(void) {
    return Q.valid + Q.nwait;
}

bool qlog_get(int i, qlog_rec *r) {
    if (i < 0)
        return false;
    if (i < Q.nwait) {
        *r = Q.wait[Q.nwait - 1 - i];
        return true;
    }
    i -= Q.nwait;   // the flash's, back from the newest; a broken record is skipped
    for (int k = 0, seen = 0; k < Q.used && k < QLOG_N; k++) {
        const qlog_rec *o = at((Q.w - 1 - k + 2 * QLOG_N) % QLOG_N);
        if (blank(o))
            return false;
        if (!valid(o))
            continue;
        if (seen++ == i) {
            *r = *o;
            return true;
        }
    }
    return false;
}

bool qlog_clear(void) {
    if (tx_active())
        return false;
    for (uint32_t off = 0; off < HAL_QLOG_SIZE; off += HAL_QLOG_SECTOR) {
        bool any = false;
        for (int i = 0; i < PER_SECTOR && !any; i++)
            any = !blank(at((int)(off / sizeof(qlog_rec)) + i));
        if (any && !hal_qlog_erase(off))
            return false;
    }
    Q.nwait = 0;
    scan();
    return true;
}

// ---------------------------------------------------------------- console
static void civil(uint32_t t, int *y, int *mo, int *d) {   // days since 1970 to the date (proleptic Gregorian)
    int32_t z = (int32_t)(t / 86400u) + 719468;
    int32_t era = z / 146097, doe = z - era * 146097;
    int32_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int32_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
    *d = (int)(doy - (153 * mp + 2) / 5 + 1);
    *mo = (int)(mp < 10 ? mp + 3 : mp - 9);
    *y = (int)(yoe + era * 400 + (*mo <= 2));
}

static void rec_text(const qlog_rec *r, char *call, char *grid) {
    memcpy(call, r->call, sizeof r->call);
    call[sizeof r->call] = '\0';
    memcpy(grid, r->grid, sizeof r->grid);
    grid[sizeof r->grid] = '\0';
}

static const char *band_of(uint32_t f) {
    const osw_band *b = bands_get(bands_find(g_app.radio.region, f));
    return b ? b->name : "";
}

static int c_list(out_t *o, int argc, char **argv) {
    long n = 20;
    if (arg_kv(argc, argv, "n") && (!arg_long(argc, argv, "n", &n) || n < 1 || n > QLOG_N)) {
        out_errorf(o, "usage: qso list [n=<count>]");
        return -1;
    }
    out_int(o, "qsos", qlog_count());
    out_arr(o, "list");
    qlog_rec r;
    for (int i = 0; i < n && qlog_get(i, &r); i++) {
        char call[13], grid[5], t[24];
        int y, mo, d;
        rec_text(&r, call, grid);
        civil(r.t_on, &y, &mo, &d);
        snprintf(t, sizeof t, "%04d-%02d-%02d %02u:%02u", y, mo, d, (unsigned)(r.t_on / 3600u % 24u),
                 (unsigned)(r.t_on / 60u % 60u));
        out_obj(o, NULL);
        out_str(o, "utc", t);
        out_str(o, "call", call);
        out_str(o, "grid", grid);
        out_str(o, "mode", r.mode == QLOG_FT4 ? "FT4" : "FT8");
        out_str(o, "band", band_of(r.f_hz));
        out_uint(o, "f_hz", r.f_hz);
        if (r.rst_sent != QLOG_NO_RST)
            out_int(o, "sent", r.rst_sent);
        if (r.rst_rcvd != QLOG_NO_RST)
            out_int(o, "rcvd", r.rst_rcvd);
        out_uint(o, "w", r.pwr_w);
        out_close(o);
    }
    out_close(o);
    return 0;
}

static size_t field(char *p, size_t n, const char *name, const char *v) {   // <NAME:len>value and a space
    if (!v[0])
        return 0;
    int k = snprintf(p, n, "<%s:%u>%s ", name, (unsigned)strlen(v), v);
    return k > 0 && (size_t)k < n ? (size_t)k : 0;
}

static int c_adif(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    const osw_settings *s = &g_app.set;
    char me[13], my_grid[7];
    osw_strlcpy(me, s->callsign, sizeof me);
    for (char *c = me; *c; c++)
        *c = (char)toupper((unsigned char)*c);
    osw_strlcpy(my_grid, s->locator, sizeof my_grid);
    out_int(o, "qsos", qlog_count());
    out_arr(o, "adif");
    out_str(o, NULL, "OpenShortWave QSO log <ADIF_VER:5>3.1.4 <PROGRAMID:13>OpenShortWave <EOH>");
    qlog_rec r;
    for (int i = qlog_count() - 1; i >= 0; i--) {   // the oldest first
        if (!qlog_get(i, &r))
            continue;
        char call[13], grid[5], v[24], line[320];
        size_t n = 0;
        int y, mo, d;
        rec_text(&r, call, grid);
        civil(r.t_on, &y, &mo, &d);
        n += field(line + n, sizeof line - n, "CALL", call);
        n += field(line + n, sizeof line - n, "GRIDSQUARE", grid);
        n += field(line + n, sizeof line - n, "MODE", r.mode == QLOG_FT4 ? "MFSK" : "FT8");
        if (r.mode == QLOG_FT4)
            n += field(line + n, sizeof line - n, "SUBMODE", "FT4");
        if (r.rst_sent != QLOG_NO_RST) {
            snprintf(v, sizeof v, "%+03d", r.rst_sent);
            n += field(line + n, sizeof line - n, "RST_SENT", v);
        }
        if (r.rst_rcvd != QLOG_NO_RST) {
            snprintf(v, sizeof v, "%+03d", r.rst_rcvd);
            n += field(line + n, sizeof line - n, "RST_RCVD", v);
        }
        snprintf(v, sizeof v, "%04d%02d%02d", y, mo, d);
        n += field(line + n, sizeof line - n, "QSO_DATE", v);
        snprintf(v, sizeof v, "%02u%02u%02u", (unsigned)(r.t_on / 3600u % 24u), (unsigned)(r.t_on / 60u % 60u),
                 (unsigned)(r.t_on % 60u));
        n += field(line + n, sizeof line - n, "TIME_ON", v);
        n += field(line + n, sizeof line - n, "BAND", band_of(r.f_hz));
        snprintf(v, sizeof v, "%lu.%06lu", (unsigned long)(r.f_hz / 1000000u), (unsigned long)(r.f_hz % 1000000u));
        n += field(line + n, sizeof line - n, "FREQ", v);
        snprintf(v, sizeof v, "%u", (unsigned)r.pwr_w);
        n += field(line + n, sizeof line - n, "TX_PWR", v);
        if (strcmp(me, "N0CALL"))
            n += field(line + n, sizeof line - n, "STATION_CALLSIGN", me);
        n += field(line + n, sizeof line - n, "MY_GRIDSQUARE", my_grid);
        snprintf(line + n, sizeof line - n, "<EOR>");
        out_str(o, NULL, line);
    }
    out_close(o);
    return 0;
}

static int c_clear(out_t *o, int argc, char **argv) {
    if (argc < 2 || strcmp(argv[1], "yes")) {
        out_errorf(o, "qso clear yes: this erases all %d QSOs of the log", qlog_count());
        return -1;
    }
    if (!qlog_clear()) {
        out_errorf(o, "qso clear: not while the transmitter runs");
        return 1;
    }
    out_int(o, "qsos", qlog_count());
    return 0;
}

static int c_status(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    out_int(o, "qsos", qlog_count());
    out_int(o, "room", QLOG_N);
    out_int(o, "waiting", Q.nwait);
    out_uint(o, "written", Q.written);
    if (Q.used > Q.valid)
        out_int(o, "broken", Q.used - Q.valid);
    return 0;
}

static const cons_cmd k_qso[] = {
    {"status", "", "the log: QSOs in it, room, waiting for the receiver", c_status},
    {"list", "[n=<count>]", "the newest QSOs", c_list},
    {"adif", "", "all QSOs as ADIF records, the oldest first, for a logbook program", c_adif},
    {"clear", "yes", "erase the log", c_clear},
};
static const cons_group g_qso = {"qso", "the QSO log of FT8 in the radio", k_qso, (int)(sizeof k_qso / sizeof k_qso[0])};

void qlog_init(cons *con) {
    memset(&Q, 0, sizeof Q);
    scan();
    if (con)
        cons_add(con, &g_qso);
}
