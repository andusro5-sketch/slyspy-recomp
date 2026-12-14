#include "tape.h"
#include "kernal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---------------- TAP ---------------- */
static uint32_t *tap_read(const char *path, long *count, char *err, int errlen) {
    FILE *f = fopen(path, "rb");
    if (!f) { snprintf(err, errlen, "cannot open %s", path); return NULL; }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *d = malloc(n > 0 ? n : 1);
    if (n <= 0 || fread(d, 1, n, f) != (size_t)n) { fclose(f); free(d); snprintf(err, errlen, "read error %s", path); return NULL; }
    fclose(f);
    if (n < 20 || memcmp(d, "C64-TAPE-RAW", 12)) { free(d); snprintf(err, errlen, "%s is not a C64 .tap file", path); return NULL; }
    int ver = d[12];
    uint32_t *p = malloc(sizeof(uint32_t) * (n + 1)); long np = 0;
    for (long i = 20; i < n;) {
        uint8_t b = d[i++];
        if (b) p[np++] = b * 8u;
        else if (ver >= 1 && i + 3 <= n) { p[np++] = d[i] | d[i + 1] << 8 | d[i + 2] << 16; i += 3; }
        else p[np++] = 256 * 8u;
    }
    free(d); *count = np; return p;
}


/* ---------------- standard CBM tape blocks (the boot header the KERNAL loads) ---------------- */
typedef struct { long pos, end; int len; uint8_t data[256]; } CbmBlock;
static int peak(const long *h, int lo, int hi) { int b = lo; for (int v = lo; v < hi; v++) if (h[v] > h[b]) b = v; return b; }
static int cbm_blocks(const uint32_t *p, long n, CbmBlock *out, int max) {
    /* thresholds from the short, medium and long pulse peaks of the first 50000 pulses (each in its own range:
     * the turbo pulses that follow the boot would win an unrestricted search) */
    static long h[256]; memset(h, 0, sizeof h);
    long lim = n < 60000 ? n : 60000;
    for (long i = 0; i < lim; i++) { uint32_t v = p[i] / 8; if (v < 256) h[v]++; }
    int pk[3] = { peak(h, 0x24, 0x3A), peak(h, 0x3A, 0x4C), peak(h, 0x4C, 0x62) };
    if (h[pk[0]] < 20 || h[pk[1]] < 20 || h[pk[2]] < 20) return 0;
    uint32_t sm = (pk[0] + pk[1]) * 4, ml = (pk[1] + pk[2]) * 4;
    int nb = 0;
    for (long i = 0; i + 20 < lim && nb < max;) {
        #define CLS(x) ((x) < sm ? 0 : (x) < ml ? 1 : 2)
        if (!(CLS(p[i]) == 2 && CLS(p[i + 1]) == 1)) { i++; continue; }
        CbmBlock *b = &out[nb]; b->len = 0; b->pos = i;
        long j = i;
        while (j + 20 <= lim && CLS(p[j]) == 2 && CLS(p[j + 1]) == 1 && b->len < 256) {
            int v = 0, ok = 1;
            for (int k = 0; k < 9 && ok; k++) {
                int a = CLS(p[j + 2 + 2 * k]), c = CLS(p[j + 3 + 2 * k]);
                int bit = (a == 0 && c == 1) ? 0 : (a == 1 && c == 0) ? 1 : -1;
                if (bit < 0) ok = 0; else if (k < 8) v |= bit << k;
            }
            if (!ok) break;
            b->data[b->len++] = (uint8_t)v; j += 20;
        }
        b->end = j;
        if (b->len > 8) nb++;
        i = j > i ? j + 1 : i + 1;
        #undef CLS
    }
    return nb;
}

/* the boot header: name $05 $93 "SECRET AGENT" (white, clear screen), loaded to $02A7-$0333; the file's last bytes
 * are the BASIC and KERNAL vectors from $0300, the main loop's ($0302) pointing at $02A7. The header block itself
 * carries the turbo pulse reader ($0351 on, in the cassette buffer). */
#define BOOT_START 0x02A7
#define BOOT_END   0x0334                /* exclusive, as the header gives it */
static const char BOOT_NAME[] = "\x05\x93SECRET AGENT";
static int header_ok(const CbmBlock *blk, int nblk) {
    if (nblk < 4 || blk[0].len < 9 + 192 || blk[0].data[9] != 3) return 0;
    const uint8_t *hdr = blk[0].data + 9;
    if (memcmp(hdr + 5, BOOT_NAME, sizeof BOOT_NAME - 1)) return 0;
    if ((hdr[1] | hdr[2] << 8) != BOOT_START || (hdr[3] | hdr[4] << 8) != BOOT_END) return 0;
    const CbmBlock *d = &blk[2];
    return d->len >= 9 + (BOOT_END - BOOT_START) && d->data[9 + 0x302 - BOOT_START] == 0xA7 && d->data[9 + 0x303 - BOOT_START] == 0x02;
}

/* the pulse threshold this side's mastering uses: the boot file's LDA #lo / STA $DC04 / LDA #hi / STA $DC05 (the
 * two known recordings differ: $047C and $0368). The resident loader sets it from side A's boot; reading side B
 * with side B's own value lets any side A go with any side B. Returns 0 if not found. */
static int side_latch(const CbmBlock *blk) {
    const uint8_t *b = blk[2].data + 9; int n = BOOT_END - BOOT_START;
    for (int i = 0; i + 9 < n; i++)
        if (b[i] == 0xA9 && b[i + 2] == 0x8D && b[i + 3] == 0x04 && b[i + 4] == 0xDC &&
            b[i + 5] == 0xA9 && b[i + 7] == 0x8D && b[i + 8] == 0x05 && b[i + 9] == 0xDC) return b[i + 1] | b[i + 6] << 8;
    return 0;
}

/* ---------------- running the tape ---------------- */
static int trapped;
void (*tape_frame_hook)(long frame, int side);
static void on_trap(const char *why, u16 pc) { (void)why; (void)pc; trapped = 1; }

int tape_is_slyspy(const char *path) {
    long n; char err[64];
    uint32_t *p = tap_read(path, &n, err, sizeof err); if (!p) return 0;
    CbmBlock blk[8]; int ok = header_ok(blk, cbm_blocks(p, n, blk, 8));
    free(p);
    return ok;
}

static void extract_sid_write(u8 reg, u8 val, uint64_t cycle) { (void)reg; (void)val; (void)cycle; }

/* RAM at power-on: blocks of 64 bytes of $00 and $FF (as on real C64s and in VICE) */
static void power_on_ram(void) {
    for (int a = 0; a < 65536; a++) M.ram[a] = (u8)(((a & 64) ? 0xFF : 0) ^ ((a & 0x4000) ? 0xFF : 0));
}

static int loader_here(void) {   /* the resident loader at $0407 (JSR $0646 / LDA $04AA) */
    return M.ram[0x0407] == 0x20 && M.ram[0x0408] == 0x46 && M.ram[0x0409] == 0x06 && M.ram[0x040A] == 0xAD &&
           M.ram[0x040B] == 0xAA && M.ram[0x040C] == 0x04;
}

/* Boot one side: the machine as the KERNAL's tape load has ended and BASIC has gone back to its main loop (header in
 * the cassette buffer, the boot file at $02A7, motor off, interrupts on), then play on until the loader starts reading
 * part 0 (about frame 360 on side A). Returns 0 and leaves the machine there, 1 if the tape did not get there in a
 * minute (side B starts with the same boot file but not the rest of the boot), 2 if the loader finds a block of a
 * later part first (it shows SEARCHING, $04DD). */
static int boot_side(const uint32_t *p, long n, const CbmBlock *blk, int nblk, TapeProgress cb, char *err, int errlen) {
    machine_reset();
    memset(machine_hooks, 0, sizeof(NativeHook) * 65536);
    H.trap = on_trap; H.read_joy2 = NULL; H.read_keys = NULL; H.end_of_line = NULL; H.sid_write = extract_sid_write; H.end_of_frame = NULL;
    trapped = 0;
    power_on_ram();
    memset(M.ram + 0x200, 0, 0x200);
    memset(M.ram + 0x400, 0x20, 1000);
    for (int i = 0; i < 1000; i++) M.colram[i] = 14;
    memcpy(M.ram + 0x033C, blk[0].data + 9, 192);
    memcpy(M.ram + BOOT_START, blk[2].data + 9, BOOT_END - BOOT_START);
    M.ram[0x286] = 14;
    bus_write(0, 0x2F); bus_write(1, 0x37);     /* motor off (the KERNAL stops it at the end of a load) */
    M.vic[0x11] = 0x1B; M.vic[0x18] = 0x15; M.vic[0x20] = 14; M.vic[0x21] = 6;
    M.sp = 0xF8; M.fi = 0; M.pc = BOOT_START;
    kernal_install();
    machine_tape_insert(p, n, blk[nblk - 1].end); machine_tape_play(1);
    long ended = -1;
    int reading = 0;
    for (long fr = 0; ; fr++) {
        if (fr > 3000 || trapped) { snprintf(err, errlen, "the boot did not load (frame %ld, $%04X)", fr, M.pc); return 1; }
        uint64_t f0 = M.frame;
        while (M.frame == f0) {
            if (M.pc == TAPE_LOADER_READ && loader_here() && !reading) { reading = 1; return 0; }
            if (M.pc == 0x04DD && loader_here()) return 2;
            if (cpu_step() < 0) { snprintf(err, errlen, "emulation trap at $%04X", M.pc); return 1; }
        }
        if (machine_tape_position() >= n - 1) {
            if (ended < 0) ended = fr;
            if (fr - ended > 500) { snprintf(err, errlen, "the tape ended before the loader started"); return 1; }
        }
        if (tape_frame_hook) tape_frame_hook(fr, 0);
        if (cb && fr % 250 == 0) cb("Loading side A", 0);
    }
}

int tape_extract(const char *side_a, const char *side_b, TapeAssets *A, TapeProgress cb, char *err, int errlen) {
    long n[2];
    uint32_t *p[2] = { NULL, NULL };
    p[0] = tap_read(side_a, &n[0], err, errlen); if (!p[0]) return 1;
    p[1] = tap_read(side_b, &n[1], err, errlen); if (!p[1]) { free(p[0]); return 1; }
    static Machine before;
    static u8 trace[65536];
    CbmBlock blk[8]; int nblk = cbm_blocks(p[0], n[0], blk, 8);
    if (!header_ok(blk, nblk)) { snprintf(err, errlen, "not Sly Spy (Ocean cassette): boot header not found on %s", side_a); goto fail; }
    int r = boot_side(p[0], n[0], blk, nblk, cb, err, errlen);
    if (r) {   /* given the other way round? boot from the other file */
        char err0[256]; snprintf(err0, sizeof err0, "%s", err);
        uint32_t *t = p[0]; p[0] = p[1]; p[1] = t; long tn = n[0]; n[0] = n[1]; n[1] = tn;
        nblk = cbm_blocks(p[0], n[0], blk, 8);
        if (!header_ok(blk, nblk)) { snprintf(err, errlen, "side A: %s (and %s is not Sly Spy)", err0, side_b); goto fail; }
        r = boot_side(p[0], n[0], blk, nblk, cb, err, errlen);
        if (r) { snprintf(err, errlen, "neither file starts the game (side A: %s)", err0); goto fail; }
        err[0] = 0;
    }
    if (r) goto fail;
    int latch[2] = { side_latch(blk), 0 };
    { CbmBlock bb[8]; int nb2 = cbm_blocks(p[1], n[1], bb, 8);
      if (!header_ok(bb, nb2)) { snprintf(err, errlen, "side B is not Sly Spy (Ocean cassette): boot header not found"); goto fail; }
      latch[1] = side_latch(bb); }
    A->start = M;
    A->start.take_irq = A->start.take_nmi = 0;
    if (A->start.ram[TAPE_PART_NUMBER] != 0) { snprintf(err, errlen, "the loader asked for part %d first", A->start.ram[TAPE_PART_NUMBER]); goto fail; }

    /* each part: from the start state, run the original loader for it and record every byte it writes. The loader
     * finds the part by its block numbers, so it can start anywhere on its side before the part. */
    long pos[2] = { machine_tape_position(), 0 };
    for (int part = 0; part < TAPE_PARTS; part++) {
        int s = part >= TAPE_PARTS_SIDE_A;
        if (cb) cb(s ? "Loading side B" : "Loading side A", part * 100 / TAPE_PARTS);
        M = A->start;
        M.ram[TAPE_PART_NUMBER] = (u8)part;
        if (latch[s]) M.cia1.la = (u16)latch[s];
        machine_tape_insert(p[s], n[s], pos[s]); machine_tape_play(1);
        TapeFile *L = &A->part[part];
        L->tape_pos = (int32_t)pos[s];
        before = M;
        memset(trace, 0, sizeof trace); machine_write_trace = trace;
        long fr = 0; uint64_t f0 = M.frame;
        while (M.pc != TAPE_LOADER_DONE) {
            if (cpu_step() < 0 || trapped || M.frame - before.frame > 40000 || machine_tape_position() >= n[s] - 1) {
                machine_write_trace = NULL;
                snprintf(err, errlen, "side %c: part %d of %d could not be read", 'A' + s, part + 1, TAPE_PARTS); goto fail;
            }
            if (M.frame != f0) { f0 = M.frame; fr++; if (tape_frame_hook) tape_frame_hook(fr, 1 + s);
                if (cb && fr % 500 == 0) cb(s ? "Loading side B" : "Loading side A", (int)((part + (double)(machine_tape_position() - pos[s]) / (n[s] - pos[s] + 1)) * 100 / TAPE_PARTS)); }
        }
        machine_write_trace = NULL;
        L->n = 0;
        for (int a = 2; a < 65536; a++) {
            if (!trace[a]) continue;
            if (a >= 0x100 && a < 0x200) continue;                                /* the stack: what the interrupts left */
            if (a >= 0xD000 && a < 0xE000 && M.ram[a] == before.ram[a]) continue;   /* an I/O write, not RAM */
            if (L->n >= TAPE_MAX_PATCH) { snprintf(err, errlen, "part %d: too many writes", part); goto fail; }
            L->addr[L->n] = (uint16_t)a; L->val[L->n] = M.ram[a]; L->n++;
        }
        L->a = M.a; L->x = M.x; L->y = M.y;
        L->p = (u8)((M.fn << 7) | (M.fv << 6) | 0x20 | (M.fd << 3) | (M.fi << 2) | (M.fz << 1) | M.fc);
        L->port_dir = M.ram[0]; L->port_val = M.ram[1];
        L->cia1_before = before.cia1; L->cia1_after = M.cia1;
        L->cia2_before = before.cia2; L->cia2_after = M.cia2;
        memcpy(L->vic_before, before.vic, 64); memcpy(L->vic_after, M.vic, 64);
        memcpy(L->sid_before, before.sid, 32); memcpy(L->sid_after, M.sid, 32);
        memcpy(L->colram_before, before.colram, 1024); memcpy(L->colram, M.colram, 1024);
        pos[s] = machine_tape_position();
    }
    machine_tape_insert(NULL, 0, 0);
    free(p[0]); free(p[1]);
    if (cb) cb("Done", 100);
    return 0;
fail:
    machine_write_trace = NULL;
    machine_tape_insert(NULL, 0, 0);
    free(p[0]); free(p[1]);
    return 1;
}

static void apply_diff(u8 *dst, const u8 *before, const u8 *after, size_t n) {
    for (size_t i = 0; i < n; i++) if (before[i] != after[i]) dst[i] = after[i];
}
void tape_part_apply(const TapeAssets *A, int part) {
    const TapeFile *L = &A->part[part < 0 ? 0 : part >= TAPE_PARTS ? TAPE_PARTS - 1 : part];
    for (uint32_t i = 0; i < L->n; i++) M.ram[L->addr[i]] = L->val[i];
    bus_write(0, L->port_dir); bus_write(1, L->port_val);
    /* CIA: what the loader configured, but not the free-running counters and time-of-day clocks: those only
     * measure elapsed time, and the native load takes none (an infinitely fast tape) */
    for (int c = 0; c < 2; c++) {
        Cia *cia = c ? &M.cia2 : &M.cia1;
        u16 ta = cia->ta, tb = cia->tb; u8 tod[4]; memcpy(tod, cia->tod, 4); int div = cia->tod_div;
        apply_diff((u8 *)cia, (const u8 *)(c ? &L->cia2_before : &L->cia1_before), (const u8 *)(c ? &L->cia2_after : &L->cia1_after), sizeof(Cia));
        cia->ta = ta; cia->tb = tb; memcpy(cia->tod, tod, 4); cia->tod_div = div;
    }
    apply_diff(M.vic, L->vic_before, L->vic_after, 64);
    apply_diff(M.sid, L->sid_before, L->sid_after, 32);
    apply_diff(M.colram, L->colram_before, L->colram, 1024);
    M.irq_line = M.vic[0x12] | ((M.vic[0x11] & 0x80) << 1);
    M.a = L->a; M.x = L->x; M.y = L->y;   /* the stack pointer is the caller's: JSR $04AB / RTS leave it as it was */
    M.fn = L->p >> 7 & 1; M.fv = L->p >> 6 & 1; M.fd = L->p >> 3 & 1; M.fi = L->p >> 2 & 1; M.fz = L->p >> 1 & 1; M.fc = L->p & 1;
    M.pc = TAPE_LOADER_DONE;
}

static const char TMAGIC[8] = { 'S','L','Y','S','T','A','P','1' };
static int save_blob(const char *path, const char *magic, const void *p, uint32_t sz) {
    FILE *f = fopen(path, "wb"); if (!f) return 1;
    int ok = fwrite(magic, 1, 8, f) == 8 && fwrite(&sz, 4, 1, f) == 1 && fwrite(p, sz, 1, f) == 1;
    return (fclose(f) || !ok) ? 1 : 0;
}
static int load_blob(const char *path, const char *magic, void *p, uint32_t sz) {
    FILE *f = fopen(path, "rb"); if (!f) return 1;
    char m[8]; uint32_t s = 0;
    int ok = fread(m, 1, 8, f) == 8 && !memcmp(m, magic, 8) && fread(&s, 4, 1, f) == 1 && s == sz && fread(p, sz, 1, f) == 1;
    fclose(f); return ok ? 0 : 2;
}
int tape_assets_save(const char *path, const TapeAssets *a) { return save_blob(path, TMAGIC, a, sizeof *a); }
int tape_assets_load(const char *path, TapeAssets *a) { return load_blob(path, TMAGIC, a, sizeof *a); }
/* the game itself: every part's bytes, in order (not the start state: its zero page and stack hold what the boot's
 * interrupts happened to leave, and the loader holds the recording's pulse threshold) */
uint32_t tape_assets_fingerprint(const TapeAssets *a) {
    uint32_t h = 2166136261u;
    for (int f = 0; f < TAPE_PARTS; f++)
        for (uint32_t i = 0; i < a->part[f].n; i++) {
            if (a->part[f].addr[i] < 0x200) continue;
            h ^= a->part[f].addr[i]; h *= 16777619u; h ^= a->part[f].val[i]; h *= 16777619u;
        }
    return h;
}
