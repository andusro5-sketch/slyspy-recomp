/* tape_check side_a.tap side_b.tap
 * Plays your own cassette on the cycle-exact core (as the first start does), checks that the game it loads is the
 * known one (fingerprint), that the title runs, and that fire on the title gets the next part from the native loader
 * (the agent code screen). Needs your own cassette images. */
#include "assets/tape.h"
#include "game/game.h"
#include "game/hostio.h"
#include "c64/machine.h"
#include "c64/vic.h"
#include <stdio.h>
#include <string.h>

#define SLYSPY_REFERENCE_FINGERPRINT 0x49510fb8u   /* the game on the reference images (README, "Supported game images") */
static TapeAssets A;
static int fails;
static long frame;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL: %s\n", msg); fails++; } else printf("ok:   %s\n", msg); } while (0)
static u8 joy(u16 pc) { (void)pc; return (frame >= 800 && frame < 810) ? 0xEF : 0xFF; }   /* fire on the title */
static u8 keys(u8 col, u16 pc) { (void)col; (void)pc; return 0xFF; }
int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: %s side_a.tap side_b.tap\n", argv[0]); return 1; }
    char err[256] = "";
    CHECK(tape_is_slyspy(argv[1]) && tape_is_slyspy(argv[2]), "boot header recognised on both sides");
    CHECK(tape_extract(argv[2], argv[1], &A, NULL, err, sizeof err) == 0, "all 12 parts read (sides given the other way round)");
    if (err[0]) printf("      %s\n", err);
    uint32_t fp = tape_assets_fingerprint(&A);
    printf("      fingerprint %08x\n", fp);
    CHECK(fp == SLYSPY_REFERENCE_FINGERPRINT, "the game loaded is the reference game");
    game_boot_tape(&A);
    H.read_joy2 = joy; H.read_keys = keys;
    vic_reset();
    H.end_of_line = vic_end_of_line;
    int in_code_loop = 0;
    for (frame = 0; frame < 1200; frame++) {
        if (machine_run_frame() < 0) { printf("trap at $%04X\n", M.pc); fails++; break; }
        if (frame == 700) CHECK(game_parts_loaded == 1 && game_last_part == 0 && M.pc >= 0x5000 && M.pc < 0x6000, "the title (part 0) is running");
        if (frame >= 1100 && M.pc >= 0x0971 && M.pc < 0x0992) in_code_loop++;   /* the agent code's joystick loop */
    }
    CHECK(game_parts_loaded == 2 && game_last_part == 1, "fire on the title loads part 1");
    printf("      %d of the last 100 frames ended in the agent code loop\n", in_code_loop);
    CHECK(in_code_loop > 50, "the agent code screen is up (waiting for the joystick at $0971)");
    printf("%d failures\n", fails);
    return fails != 0;
}
