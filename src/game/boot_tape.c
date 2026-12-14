/* Runtime for the original cassette. Starts from the machine state the original reaches when its resident loader
 * first starts reading (part 0, the title, asked for) and replaces only the reading itself ($040A-$0430: find the
 * part's blocks on the tape and load them) with a native routine that applies exactly what the original loader
 * writes for that part (captured by tape_extract). Everything else, including the code that picks the part and the
 * jump to it, is the original program.
 *
 * After each load the original asks the player to stop the cassette and press fire ($0444). With no cassette that
 * wait has no purpose, so the port goes straight on to the part. */
#include "game.h"
#include "../c64/machine.h"
#include "../assets/kernal.h"
#include <string.h>

static const TapeAssets *tape_assets;
int game_parts_loaded, game_last_part = -1, game_start_part = -1;

static int loader_here(void) {   /* JSR $0646 / LDA $04AA: the resident loader is in memory */
    return M.ram[0x0407] == 0x20 && M.ram[0x0408] == 0x46 && M.ram[0x0409] == 0x06 &&
           M.ram[0x040A] == 0xAD && M.ram[0x040B] == 0xAA && M.ram[0x040C] == 0x04;
}
static int step_aside(void) { machine_hooks_off = 1; cpu_step(); machine_hooks_off = 0; return 0; }

static int native_part_load(void) {
    if (!loader_here()) return step_aside();
    int part = M.ram[TAPE_PART_NUMBER];
    if (part == 1 && game_start_part > 1 && game_start_part < TAPE_PARTS) {   /* testing: start further on (once) */
        part = game_start_part; game_start_part = -1;
        /* what playing through would have left in memory: every part before it, in order */
        for (int f = 0; f < part; f++) tape_part_apply(tape_assets, f);
        M.ram[TAPE_PART_NUMBER] = (u8)part;
    }
    if (part >= TAPE_PARTS) part = TAPE_PARTS - 1;
    tape_part_apply(tape_assets, part);
    game_parts_loaded++; game_last_part = part;
    return 6;
}

static int skip_fire_wait(void) {   /* LDA $DC00 / AND #$10 / BNE $0444 */
    if (!(loader_here() && M.ram[0x0444] == 0xAD && M.ram[0x0445] == 0x00 && M.ram[0x0446] == 0xDC &&
          M.ram[0x0447] == 0x29 && M.ram[0x0448] == 0x10 && M.ram[0x0449] == 0xD0)) return step_aside();
    M.pc = TAPE_FIRE_DONE;
    return 4;
}

void game_boot_tape(const TapeAssets *A) {
    tape_assets = A;
    M = A->start;
    M.take_irq = M.take_nmi = 0;
    machine_tape_insert(NULL, 0, 0);
    memset(machine_hooks, 0, sizeof machine_hooks);
    kernal_install();                       /* only active while the KERNAL is banked in (the game never banks it in) */
    machine_set_hook(TAPE_LOADER_READ, native_part_load);
    machine_set_hook(TAPE_FIRE_WAIT, skip_fire_wait);
    game_parts_loaded = 0; game_last_part = -1; game_start_part = -1;
}
