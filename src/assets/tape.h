/* Extraction from the ORIGINAL Ocean cassette (two .tap files: side A and side B).
 *
 * The cassette is played on the cycle-exact core. The KERNAL loads a short boot file, "SECRET AGENT", over the BASIC
 * vectors ($02A7-$0333); BASIC's main loop vector then starts it. It sets up a turbo loader under interrupt (the
 * pulse reader at $0351, in the cassette buffer) and an NMI that starts the resident multi-load loader at $0407.
 *
 * That loader stays in memory for the whole game. It loads "parts" by number ($04AA): each part is a run of numbered
 * blocks ($047A: first block, block count, start address), found by block number, so a part can be read starting
 * anywhere before it on the tape. Parts 0-5 are on side A, 6-11 on side B (both sides begin with the same boot):
 *   0 the title ($5000)   1 the agent code, the briefing and the skydive ($0829)   2 the first street level ($0880)
 *   3-10 the later levels (motorbike, interiors, underwater, sewers...; started at $0829 or $0880)
 *   11 probably the ending ($6400; not seen yet)
 * After a part has loaded the game asks the player to stop the tape and press fire ($0444), then jumps to it.
 *
 * Result: the machine as the loader first starts reading (part 0 asked for), and, for each part, exactly what the
 * original loader writes while reading it. */
#ifndef SLYSPY_TAPE_H
#define SLYSPY_TAPE_H
#include "../c64/machine.h"

#define TAPE_PARTS 12
#define TAPE_PARTS_SIDE_A 6             /* parts 0-5 on side A, 6-11 on side B */
#define TAPE_MAX_PATCH 60000
#define TAPE_LOADER_READ  0x040A        /* the loader, after its set-up ($0646): reads part $04AA */
#define TAPE_LOADER_DONE  0x0431        /* where it goes on once the part is in (INC $04AA, then the fire prompt) */
#define TAPE_FIRE_WAIT    0x0444        /* LDA $DC00 / AND #$10 / BNE: "stop the cassette, and then press fire" */
#define TAPE_FIRE_DONE    0x044B        /* JMP to the part */
#define TAPE_PART_NUMBER  0x04AA
typedef struct {
    uint32_t n;                         /* bytes written while the part loaded (not the stack page) */
    int32_t tape_pos;                   /* pulse index on its side where this part's load started */
    uint16_t addr[TAPE_MAX_PATCH];
    uint8_t  val[TAPE_MAX_PATCH];
    u8 a, x, y, p;                      /* registers / flags at TAPE_LOADER_DONE */
    u8 port_dir, port_val;              /* processor port ($00/$01) afterwards */
    u8 colram[1024];                    /* colour RAM afterwards */
    Cia cia1_before, cia1_after, cia2_before, cia2_after;
    u8 vic_before[64], vic_after[64];
    u8 sid_before[32], sid_after[32];
    u8 colram_before[1024];
} TapeFile;

typedef struct {
    Machine start;                      /* state at the first entry to TAPE_LOADER_READ (part 0 asked for) */
    TapeFile part[TAPE_PARTS];
} TapeAssets;

typedef void (*TapeProgress)(const char *what, int percent);
int tape_is_slyspy(const char *path);   /* quick check (reads only the boot header); true for either side */
/* the two sides may be given either way round: the one that holds part 0 is side A */
int tape_extract(const char *side_a, const char *side_b, TapeAssets *out, TapeProgress cb, char *err, int errlen);
int tape_assets_save(const char *path, const TapeAssets *a);
int tape_assets_load(const char *path, TapeAssets *a);
uint32_t tape_assets_fingerprint(const TapeAssets *a);
/* native replacement for the cassette loader: apply part `part` to the running machine (PC = TAPE_LOADER_DONE) */
void tape_part_apply(const TapeAssets *a, int part);

/* research hooks (optional) */
extern void (*tape_frame_hook)(long frame, int side);
#endif
