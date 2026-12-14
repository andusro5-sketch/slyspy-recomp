# How the port works

## Runtime
The game runs on a cycle-exact C64 core (`src/c64/machine.c`, shared with the Flimbo's Quest, Creatures and Klax
ports). Every CPU bus access takes one cycle, including the 6510's dummy accesses. Devices are clocked every cycle,
interrupts are sampled as on the real chip, and the CIA timers follow the pipeline measured by Wolfgang Lorenz's test
programs. The VIC-II halts the CPU during badlines and sprite fetches. The 6510 I/O port and a cassette deck are
modelled too. A line-based renderer draws the screen, each character cell with the VIC registers as they were when
it was fetched.

## No Commodore ROMs
The boot banks the KERNAL out with its first instructions (`$01 = $05`), and the game runs with every ROM banked out
(`$01 = $35`) and its own interrupt vectors at `$FFFA-$FFFF`, so it needs no ROM at all. The core's own KERNAL area
(`src/assets/kernal.c`) covers the moment before that. Executing anything else in the KERNAL area is a trap ("KERNAL
routine not provided"). One case would reach one: the boot jumps to the KERNAL's reset (`$FCE2`) when a block's
checksum is wrong, so a damaged tape makes reading it fail with an error.

## The cassette
Both sides start with the same standard KERNAL file, `$05 $93 "SECRET AGENT"` (white, clear screen), loaded to
`$02A7-$0333`. Its last bytes land on the BASIC and KERNAL vectors from `$0300`, so when the KERNAL's `LOAD` returns
to BASIC, the main-loop vector (`$0302`) takes BASIC to `$02A7`. That code banks the ROMs out, sets CIA 1's timer A
(the threshold between short and long pulses: `$047C` on one known recording, `$0368` on the other), points the IRQ
vector at the pulse reader (`$0351`, carried in the header block, in the cassette buffer) and an NMI from CIA 2 at
`$03E7`, which waits for the first turbo block and jumps to `$0407`.

`$0407` is the **resident loader**, in memory for the whole game. It loads *parts* by number (`$04AA`). The table at
`$047A` gives, for each of the 12 parts, its first block number, its number of blocks and where it starts:

| Part | Side | Blocks | Starts at | What it is |
|---|---|---|---|---|
| 0 | A | 0-1 | `$5000` | the title, the credits, the high score |
| 1 | A | 2-4 | `$0829` | the agent code, the briefing, the skydive |
| 2 | A | 5-12 | `$0880` | the first street level |
| 3-5 | A | 13-25 | `$0829`, `$0880` | later levels |
| 6-10 | B | 26-56 | `$0880`, `$0829` | later levels |
| 11 | B | 57-58 | `$6400` | probably the ending (not seen yet) |

The loader (`$040A`) reads blocks under interrupt (`$057D`) until it finds the part's first block number (showing
"SEARCHING" over a wrong block, `$04DD`, and "LOADING" over a right one), so a part can be read from anywhere before
it on its side. When the part is in it returns to `$0431`, puts "STOP THE CASSETTE, AND THEN PRESS FIRE" on the
screen, waits for fire (`$0444`) and jumps to the part. Before part 6 it asks for the other side ("REWIND TAPE 2");
its entry at `$045F` reloads part 0 instead ("REWIND TAPE 1"), as happens after a game over.

### Reading the tapes once
`tape_extract` (`src/assets/tape.c`) sets up the machine as the KERNAL's load of the boot file leaves it, and plays
side A on the cycle-exact core until the loader first starts reading (part 0 asked for, about frame 360). Side B
starts with the same boot file but not the rest of the boot, so a side that does not get there within a minute is
taken for side B and the other file is tried as side A: the two files can be given either way round.

That machine is kept. Then, for each part, extraction starts from it, sets the part number, puts the part's side in
the deck (each side continuing from where the part before it on that side ended) and runs the original loader until
it returns to `$0431`, recording every byte it writes (not the stack page: what the loader's interrupts leave there),
the processor port, and the changes it makes to the CIAs, VIC, SID and colour RAM. Side B is read with the pulse
threshold from its own boot file, so a side A of one recording goes with a side B of another.

All parts take about 140,000 emulated frames (some 45 minutes of real cassette) and about 40 seconds on a PC. The
result is saved as `slyspy_tape.bin`.

### Playing from it
`src/game/boot_tape.c` starts every game from the kept machine and puts two native hooks on the resident loader:
- at `$040A`, the reading itself: it applies what the original loader wrote for part `$04AA` and goes on at `$0431`
  with the registers the original had there (an infinitely fast tape). The free-running CIA timers and clocks are
  left as they are.
- at `$0444`, the "press fire" wait: with no cassette to stop, the port goes straight on to the part.

Both only act when the loader's code is really there. Everything else is the original program, including the code
that chooses the part and the jump to it.

The fingerprint is a hash of every part's bytes. The kept machine is left out: its zero page holds what the boot's
interrupts happened to leave, and the loader holds the recording's pulse threshold.

## Input
The game reads only joystick port 2 (`$DC00`): the title's fire (from the part-0 code), the agent code screen (left
and right move along the digits 0-9, fire takes one; three digits go to `$24-$26`, `$0980-$0A16`) and play. The port
answers port 2 from the controller or keyboard (`src/game/hostio.c`) and no keys.

## Recompiled code (static recompiler)
**Not in the public repository.** `src/game/recomp_gen.c` is the game's own code, translated, so it is generated
locally from your own copy (commands below) and ignored by git. Without it the build uses `recomp_none.c` and the
game runs on the cycle-exact 6502 core with identical results, far faster than real time. Release builds do not
need it.

`tools/recomp.py` translates the game's 6502 code into C: every known instruction becomes a labelled C block that
performs exactly the bus cycles the 6502 performs (fetches, dummy accesses, reads, writes, the double write of
read-modify-write), through the same machine functions the core uses.

Safety rules:
- Each instruction checks its opcode byte (for self-modified code).
- Operands are read from memory when executed.
- Branch, JSR and JMP targets must match. If the game rewrote one, the instruction is executed with the operand
  found in memory.
- JSR keeps the real return address on the C64 stack, and stack tricks hand control back to the emulator.
- Code at `$E000-$FFFF` hands over to the emulator while the KERNAL area is banked in.
- Unknown code is emulated.
- `-verify` replays every native chunk on the emulator and compares the whole machine.

**Not set up for Sly Spy yet.** `tools/identity_check.sh` still lists Klax's situations; it needs Sly Spy's (the
title, the agent code, each level from `-part`, long random games through game over) before `recomp_gen.c` can be
generated and checked. Until then, builds use `recomp_none.c` and run everything on the 6502 core.

Testing options in `slyspy-headless` (none of them change the game):
- `-i script`: scripted controls, `-r seed`: random play after the script (mostly right, shooting, jumping now and then).
- `-watch ADDR`: print every write to ADDR with the instruction after it (exact with `-noport`).
- `-press FRAME`: fire for 10 frames from FRAME, over scripted or random play.
- `-part N`: when the game asks for part 1, give it part N (3-10) and every part before it.

## Sound
SID register writes are recorded with their exact CPU cycle and replayed into reSID once per frame.
