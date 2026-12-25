# Voice-Controlled FPGA Game

[![CI](https://github.com/inQuitiVe/voice-controlled-fpga-game/actions/workflows/ci.yml/badge.svg)](https://github.com/inQuitiVe/voice-controlled-fpga-game/actions/workflows/ci.yml)

![A complete run of the game, recorded from the simulated VGA output](docs/play.gif)

*A complete run, recorded from the VGA pins in simulation. The bar shows the loudness that the design measures. The player is a program that can only choose how loud to be.*

**Why it is needed.** A game must listen to the player and draw the screen at the same time. At 800×600 and 60 Hz a new pixel is due every 25 ns. The usual frame buffer, a memory that holds the whole screen, takes 11.5 Mbit with 24-bit colors. That is almost three times the on-chip memory of our FPGA, and even with 8-bit colors it would fill 96% of it.

**What we built.** A side-scrolling game in SystemVerilog for the DE2-115 board. Talk to walk, talk louder to walk faster, shout to jump. It has no processor and no frame buffer. The circuit computes each pixel at the moment the screen needs it.

| | 24-bit frame buffer | Our design, 2022 build |
|---|---|---|
| On-chip memory | 11,520,000 bits, does not fit on the chip | **24,624 bits** (0.6% of the chip) |
| Logic elements | | **2,565** (2% of the chip) |
| Multipliers | | **0** |

These numbers are from the Quartus report of January 2022. Part of that source was lost, so the code here is a version repaired in 2026. It plays the complete game in simulation, from the microphone signal to the VGA pins, and has not been built with Quartus. [What we did](#what-we-did) lists the changes.

## At a glance

| Property | Value |
|---|---|
| Board | Terasic DE2-115, Cyclone IV E EP4CE115F29C7 |
| Sound input | WM8731 audio codec, 32 kHz, 16 bits, set up over I2C |
| Control | Average loudness of 2,048 samples, a new value every 64 ms |
| Video output | VGA, 800×600 at 60 Hz, 40 MHz pixel clock |
| Map | 17 blocks, 5,200 pixels from start to goal |
| Verification | Complete game from microphone to VGA, 2,000 random games against a second implementation of the rules |

## Block diagram

```mermaid
flowchart TB
    MIC["Microphone, WM8731 codec"] -->|"I2S samples"| REC
    subgraph TC["TopControl: sound to commands"]
        REC["AudRecorder"] --> AVG["average2048<br/>loudness 0 to 100"] --> CMD["Thresholds<br/>walk, speed, jump, height"]
        I2C["I2cInitializer<br/>codec settings"]
    end
    I2C -->|"I2C"| MIC
    CMD --> GAME
    subgraph TS["TopStage: commands to picture"]
        DISP["display_signal<br/>current pixel"] --> GAME["main_game<br/>block buffer, position, collisions"]
        DISP --> MENU["menu"]
        GAME --> MUX["Picture choice"]
        MENU --> MUX
    end
    MUX --> VGA["VGA output"]
```

## What we did

The game was the final project of a digital circuit lab course and ran on the board in January 2022. The repository did not contain the complete source, and its files did not compile. It was repaired in December 2026.

| Stage | Work | Where |
|---|---|---|
| Design (2022) | Sound input, loudness, menu, game, sprite drawing | `rtl/` |
| Board build (2022) | Quartus build and test on the DE2-115 | [docs/report-2022.pdf](docs/report-2022.pdf) |
| Rebuild (2026) | The missing parts, listed below | `rtl/TopStage.sv`, `rtl/Altpll.v`, `rtl/TopControl.sv`, `data/stage.mem` |
| Debug (2026) | Five errors in the game and the FFT, see [Verification](#verification) | `rtl/` |
| Verification (2026) | Codec model, second implementation of the rules, automatic player, CI | `sim/` |

| Missing part | How it was rebuilt |
|---|---|
| Map | Copied from the report, which prints all 17 blocks |
| `TopStage` (menu, game and display together) | Written from the block diagram in the report |
| Jump control | The top-level file in the repository took the jump from a pitch module, `FFTTop`, which is lost. In the block diagram of the report it comes from `TopControl`, which measures loudness, so we connected that. Its thresholds are not recorded, and 70, 80 and 90 are our choice of 2026 |
| Clock generator | Written for the PLL of the Cyclone IV. Not compiled with Quartus |

## Design exploration

**Pitch or loudness.** The first idea was to jump when the voice is high. The report says that this signal was not stable enough to control the character. In 2026 we simulated the 512-point FFT from the repository and found two errors that the report does not mention.

| Tone (amplitude 60) | Strongest frequency, FFT of 2022 | After the repair |
|---|---|---|
| 200 Hz | 438 Hz | 188 Hz |
| 440 Hz | 688 Hz | 438 Hz |
| 1,000 Hz | 1,000 Hz | 1,000 Hz |
| 3,000 Hz | 7,000 Hz | 3,000 Hz |
| 6,000 Hz | 6,000 Hz | 6,000 Hz |

- *Wrong factors.* Between the first and the last stage, the FFT multiplied by the wrong constants, so three of the five test tones showed up at a wrong frequency. After the repair every tone is found as closely as the 62.5 Hz spacing of the FFT allows.
- *Overflow, not repaired.* The FFT adds up 512 samples in 16-bit numbers and overflows at an amplitude of about 128. The sample range goes up to 32,767.

The FFT is also too large for the chip. It works on all points at once, which takes 9,216 multiplications in parallel, and the chip has 266 multipliers. Loudness needs none, because the design reads it from the position of the highest 1 bit in a sample.

**Where to keep the map.** To find the color of a pixel, the circuit compares its position with the edges of the blocks. Doing this for the whole map would take comparators for every block. The game keeps only 10 blocks in a buffer and loads the next one before it appears on the screen, so a longer map needs more ROM but no more comparators.

## Architecture

The sound side produces walk, speed, jump and jump height. The picture side needs only these four signals, so each side can be tested without the other.

| Loudness | Command |
|---|---|
| below 30 | Stand |
| 30, 45, 60 | Walk 2, 3 or 4 pixels per frame |
| 70, 80, 90 | Jump 190, 253 or 325 pixels high, less if the character reaches the top of the screen |

The loudness scale is logarithmic. Each doubling of the sample value adds 10, up to 100.

[docs/design.md](docs/design.md) has the clocks, the sound input, the map format and the movement rules.

## Design key modules

| Module | What it does |
|---|---|
| `average2048` | Gives each sample a value from 0 to 100 by its highest 1 bit, then averages 2,048 of them with an adder and a shift |
| `main_game` | Holds the 10-block buffer, checks every pixel against it, finds the block under the player |
| `sprite_position` | Walking, jumping with constant gravity, landing, and stopping at the side of a block |
| `moving_sprite`, `sprite` | Reads the 19×27 character from ROM and draws it four times larger |
| `I2cInitializer` | Sends 11 settings to the audio codec after reset |

## Verification

| What | How | Result | Command |
|---|---|---|---|
| Game rules | Position compared in every frame with a second implementation in C++, 2,000 games with random loudness and one complete game | 993,896 random frames, no difference | `make game` |
| Sound to commands | Constant samples on both sides of every threshold, through the codec model | 17 of 17 cases correct | `make sound` |
| Whole board, first 4 seconds | Codec model at the input, picture check at the output | All checks pass | `make board` |
| Whole board, complete game | The same until the goal | Goal reached after 21.6 s: 1,305 frames and 359 loudness values correct, no wrong pixel in 130 pictures | `make play` |
| FFT (not in the game) | Five tones compared with an exact transform | Largest error 0.6% of the peak | `make fft` |

The board test checks the 11 codec settings, the VGA timing, each loudness value (within 1), the commands and the position in every frame, and all 480,000 pixels of every tenth picture. CI runs every test except the complete game.

**Errors found in the 2022 files.**

| Error | Effect |
|---|---|
| A jump could start with the counters of the previous one | When the jump signal is held, as in a long shout, the character fell through the floor |
| After its last block, the map was loaded again from the start | With the map in the report, the floor disappeared before the goal |
| The sprite started one clock before its data arrived | Black pixels to the left of the character |
| The lowest sample value, -32768, counted as silence | A shout that overdrives the microphone could measure too quiet for a jump |
| Wrong constants in the FFT | The wrong frequency, see above |

**Not covered.** The repaired version has not been compiled with Quartus or run on a board, and the report of 2022 gives no maximum clock frequency. The commands pass from the 12 MHz clock to the 40 MHz pixel clock without synchronizers, which this simulation cannot test. The microphone signal is a tone, not a recorded voice. The random games end before the goal, so only the automatic player tests the end of the map.

## Results

| Resource (Quartus II 15.0, January 2022) | Used | Of the chip |
|---|---|---|
| Logic elements | 2,565 of 114,480 | 2% |
| Registers | 780 | under 1% |
| Memory | 24,624 of 3,981,312 bits | 0.6% |
| 9-bit multipliers | 0 of 532 | 0% |

- **The memory holds only the character.** The 24,624 bits are exactly two copies of its three 19×27 pictures with 8-bit colors, one for the menu and one for the game. The rest of the screen is computed from the positions of the blocks.
- **One control value is enough to play.** The automatic player finishes the map in 21.6 seconds, although it controls only the loudness and only every 64 ms, about once in four frames. It sees the exact state of the game, which a person does not.
- **Loudness fits the chip and pitch does not.** Loudness needs no multiplier, while this FFT needs 9,216 at once.

## Run it

The tests need [Verilator](https://verilator.org) 5.020 or later and a C++17 compiler.

```bash
make game    # the rules, a few seconds
make sound   # loudness and commands, under a minute
make board   # 4 seconds of the whole board, about 2 minutes
make fft     # about 1 minute, most of it compiling
make play    # the complete game, about 5 minutes, writes build/play
python3 sim/make_gif.py build/play docs/play.gif    # needs Pillow
```

For the board, create a Quartus project for the EP4CE115F29C7 with the top level `DE2_115`. Import the pins from `quartus/DE2_115.qsf`, add `quartus/DE2_115.sdc`, `rtl/*.sv` and `rtl/Altpll.v`, and add `data/` to the search path. `KEY[3]` is reset and `KEY[0]` starts the game.

```
rtl/        the design, rtl/fft/ is the pitch detection that was not used
data/       map and character
sim/        models, tests and automatic player
quartus/    pin assignment and clock constraints
docs/       report of 2022, design notes, pictures
```

## Credits

Final project of a digital circuit lab course, January 2022. The sprite and ROM modules and the display timing are based on [Project F](https://projectf.io) by Will Green, MIT license ([text](LICENSES/ProjectF-MIT.txt)).

![The game on the board in 2022](docs/board-2022.png)
