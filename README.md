# Voice-Controlled FPGA Game

[![CI](https://github.com/inQuitiVe/voice-controlled-fpga-game/actions/workflows/ci.yml/badge.svg)](https://github.com/inQuitiVe/voice-controlled-fpga-game/actions/workflows/ci.yml)

**Get louder to run, sing higher to jump.** A side-scrolling game that runs entirely in hardware on an FPGA, written in SystemVerilog, without a processor.

![A complete run in the pitch mode](docs/play-pitch.gif)

*A complete run in the pitch mode, recorded from the VGA pins in simulation. The bars show the loudness and pitch that the design measures, and the white line is the pitch where jumps start. The player is a program that can only choose the sound.*

**Why it is hard.** The game must analyze the voice and draw 60 pictures per second at the same time. In the obvious design, the first needs 35 times the multipliers of the chip and the second needs almost all of its memory.

| | Obvious design | This design |
|---|---|---|
| Find the pitch of a voice | Our first attempt, an FFT that computes all 512 points at once: 9,216 multipliers, the chip has 266 | **1 multiplier**, shared by all steps of a 256-point FFT |
| Draw the screen | A frame buffer: 3.8 Mbit even with 8-bit colors, 96% of the memory of the chip | **24,624 bits**, only the character. The rest of each picture is computed while the screen draws it |

**What we built.** In 2022 we wanted to control the jump by pitch, but the signal was not stable enough, so the game used loudness. In 2026 we wrote a new pitch detector that needs one multiplier. The game now has both modes, selected with a switch on the board:

| | [Pitch mode](#pitch-mode) (FFT) | [Loudness mode](#loudness-mode) |
|---|---|---|
| Walk faster | Louder | Louder |
| Jump | Higher voice | Shout |
| Jump higher | Even higher voice | Shout louder |

In simulation, both modes play the complete game from the microphone signal to the VGA pins, with every position and every checked pixel correct. The version of 2022, controlled by loudness, ran on the board. The code here was repaired and extended in 2026 and has not been built with Quartus or run on a board. [What we did](#what-we-did) lists the changes.

## At a glance

| Property | Value |
|---|---|
| Board | Terasic DE2-115, Cyclone IV E EP4CE115F29C7 |
| Sound input | WM8731 audio codec, 32 kHz, 16 bits, set up over I2C |
| Control | Loudness and pitch of 2,048 samples, new values every 64 ms |
| Pitch | 256-point FFT, 94 to 1,969 Hz in steps of 15.6 Hz, ready 0.9 ms after the last sample |
| Video output | VGA, 800×600 at 60 Hz, 40 MHz pixel clock |
| Map | 17 blocks, 5,200 pixels from start to goal |
| Verification | Complete game from microphone to VGA, 2,000 random games against a second implementation of the rules |

## Block diagram

```mermaid
flowchart TB
    MIC["Microphone, WM8731 codec"] -->|"I2S samples"| REC
    subgraph TC["TopControl: sound to commands"]
        REC["AudRecorder"] --> AVG["average2048<br/>loudness 0 to 100"] --> CMD["Thresholds of the selected mode<br/>walk, speed, jump, height"]
        REC --> PITCH["pitch<br/>FFT with one multiplier"] --> CMD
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

## The two modes

Loudness and pitch are measured from the same 2,048 samples, so the character gets a new command every 64 ms. `SW[17]` selects the mode.

| Command | Pitch mode (`SW[17]` up) | Loudness mode (`SW[17]` down) |
|---|---|---|
| Stand | Loudness below 30 | Loudness below 30 |
| Walk 2, 3 or 4 pixels per frame | Loudness 30, 45, 60 | Loudness 30, 45, 60 |
| Jump | Pitch of 312 Hz or more, with loudness 30 or more | Loudness 70, 80, 90 |
| Height of the jump | 190 to 325 pixels in 7 steps, highest from 687 Hz | 190, 253 or 325 pixels |

Loudness goes from 0 to 100, and each doubling of the sample value adds 10. A jump is lower if the character reaches the top of the screen.

### Pitch mode

**How to play.** Loudness sets the horizontal speed and pitch sets the vertical speed at the start of a jump. Above a loudness of 30 the two are independent, so the character can walk slowly and still jump high. Jumps start at 312 Hz, above the usual pitch of speech, so that normal talking should not cause a jump. This has not been tested with recorded voices.

**How it works.**

1. *Filter.* The pitch of a voice is usually below 1 kHz, so a low-pass filter reduces eight samples to one. This gives finer steps with fewer points. It also weakens the higher sounds that would otherwise appear as a low pitch.
2. *FFT.* A 256-point FFT turns the sound into a spectrum, the power at each frequency. One multiplier does all multiplications one after the other. Each stage divides its result by two, so the FFT cannot overflow.
3. *Search.* A voice at 200 Hz also contains 400 Hz, 600 Hz and so on, and one of these can be the strongest. The design therefore takes the lowest peak that has at least 1/64 of the power of the strongest one.
4. *Noise check.* If the sound is very quiet, or if no two neighboring frequencies have 1/4 of the total power, there is no pitch and no jump.

**What the tests show.** Between 100 and 1,000 Hz, the pitch is within one step of 15.6 Hz for 620 tones, 660 synthetic vowels (up to 700 Hz) and 312 tones with hum of the power line. 22 tones around the thresholds give the right command. In the complete game, all 359 pitch values are within one step of the sound that was played.

### Loudness mode

![A complete run in the loudness mode](docs/play-loudness.gif)

*The same map in the loudness mode. The white line is the loudness where jumps start.*

**How to play.** Talk to walk and shout to jump. One value controls both, so every jump starts at full walking speed.

**How it works.** Each sample gets a value from 0 to 100 by the position of its highest 1 bit, and the loudness is the average of 2,048 values. This takes an adder and a shift, without a multiplier or an FFT.

**What the tests show.** 17 sounds around the thresholds give the right command. In the complete game, all 359 loudness values are within 1 of the expected value.

## What we did

The game was the final project of a digital circuit lab course and ran on the board in January 2022. The repository did not contain the complete source, and its files did not compile. It was repaired in December 2026.

| Stage | Work | Where |
|---|---|---|
| Design (2022) | Sound input, loudness, menu, game, sprite drawing | `rtl/` |
| Board build (2022) | Quartus build and test on the DE2-115 | [docs/report-2022.pdf](docs/report-2022.pdf) |
| Rebuild (2026) | The missing parts, listed below | `rtl/TopStage.sv`, `rtl/Altpll.v`, `rtl/TopControl.sv`, `data/stage.mem` |
| Debug (2026) | Errors in the game, the loudness measurement and the FFT of 2022, see [Verification](#verification) | `rtl/` |
| Pitch mode (2026) | FFT with one multiplier, pitch of a voice, mode switch | `rtl/pitch.sv`, `rtl/TopControl.sv` |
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
- *Overflow.* The FFT adds up 512 samples in 16-bit numbers and overflows at an amplitude of about 128. The sample range goes up to 32,767.

It is also too large for the chip. It works on all points at once, which takes 9,216 multiplications in parallel, and the chip has 266 multipliers. The build of 2022 uses loudness instead, which needs no multiplier.

**A new FFT for the pitch mode.** The sound changes slowly compared with the clock: 2,048 samples take 64 ms, or 768,000 clocks. So the new FFT does its multiplications one after the other.

| | FFT of 2022 | FFT of the pitch mode |
|---|---|---|
| Points | 512 | 256 |
| Multipliers | 9,216 | 1 |
| Time for one result | 27 clocks | 11,000 clocks, 1.4% of the 64 ms |
| Frequency step | 62.5 Hz | 15.6 Hz |
| Loudest sound without overflow | about 128 | any |

**Where to keep the map.** To find the color of a pixel, the circuit compares its position with the edges of the blocks. Doing this for the whole map would take comparators for every block. The game keeps only 10 blocks in a buffer and loads the next one before it appears on the screen, so a longer map needs more ROM but no more comparators.

## Architecture

The sound side produces walk, speed, jump and jump height. The picture side needs only these four signals, so each side can be tested without the other.

[docs/design.md](docs/design.md) has the clocks, the sound input, the map format and the movement rules.

## Design key modules

| Module | What it does |
|---|---|
| `average2048` | Gives each sample a value from 0 to 100 by its highest 1 bit, then averages 2,048 of them with an adder and a shift |
| `pitch` | Filters the sound and reduces it to 4 kHz, runs the FFT in one memory with one multiplier, then finds the pitch in the spectrum |
| `main_game` | Holds the 10-block buffer, checks every pixel against it, finds the block under the player |
| `sprite_position` | Walking, jumping with constant gravity, landing, and stopping at the side of a block |
| `moving_sprite`, `sprite` | Reads the 19×27 character from ROM and draws it four times larger |
| `I2cInitializer` | Sends 11 settings to the audio codec after reset |

## Verification

| What | How | Result | Command |
|---|---|---|---|
| Game rules | Position compared in every frame with a second implementation in C++, 2,000 random games and one complete game in each mode | 929,020 random frames with the sounds of both modes, no difference | `make game` |
| Sound to commands | Sounds on both sides of every threshold of both modes, through the codec model | 39 of 39 cases correct, loudness and pitch change together | `make sound` |
| Pitch detector | 620 tones from 100 to 1,000 Hz, 660 synthetic vowels from 100 to 700 Hz, 312 tones with hum of the power line | All within one step of 15.6 Hz | `make pitch` |
| Wrong pitches | 1,827 tones from 2 to 16 kHz, 3,000 windows of white noise | No jump at a wrong height from a tone, a pitch in 3 windows of noise | `make pitch` |
| FFT of the pitch mode | Compared with an exact transform, also at full scale | Largest error 3.3, on a scale of 65,536 | `make pitch` |
| Whole board, first 4 seconds of each mode | Codec model at the input, picture check at the output | All checks pass | `make board`, `make board MODE=pitch` |
| Whole board, complete game in each mode | The same until the goal | Goal reached after 21.6 s in both modes: position correct in all 1,305 frames, no wrong pixel in 130 pictures | `make play`, `make play MODE=pitch` |
| FFT of 2022 (not in the game) | Five tones compared with an exact transform | Largest error 0.6% of the peak | `make fft` |

The board test checks the 11 codec settings, the VGA timing, each loudness value (within 1), each pitch (within one step), the commands and the position in every frame, and all 480,000 pixels of every tenth picture. CI runs every test except the complete games.

**Errors found in the 2022 files.**

| Error | Effect |
|---|---|
| A jump could start with the counters of the previous one | When the jump signal is held, as in a long shout, the character fell through the floor |
| After its last block, the map was loaded again from the start | With the map in the report, the floor disappeared before the goal |
| The sprite started one clock before its data arrived | Black pixels to the left of the character |
| The lowest sample value, -32768, counted as silence | A shout that overdrives the microphone could measure too quiet for a jump |
| Wrong constants in the FFT | The wrong frequency, see [Design exploration](#design-exploration) |
| Overflow in the FFT, not repaired because the new FFT replaces it | Wrong results for all but quiet sounds |

**Not covered.** The repaired version has not been compiled with Quartus or run on a board, and the report of 2022 gives no maximum clock frequency. The commands pass from the 12 MHz clock to the 40 MHz pixel clock without synchronizers, as in 2022, which this simulation cannot test. The complete games use tones, and the vowels are synthetic. No recorded voice has been tested, so the thresholds may need adjusting to a real player. The red lights of the board show the measured pitch for this. A sound that is cut off at full scale can contain lower tones that count as a pitch. The random games end before the goal, so only the automatic player tests the end of the map.

## Results

| Resource (Quartus II 15.0, January 2022, before the pitch mode) | Used | Of the chip |
|---|---|---|
| Logic elements | 2,565 of 114,480 | 2% |
| Registers | 780 | under 1% |
| Memory | 24,624 of 3,981,312 bits | 0.6% |
| 9-bit multipliers | 0 of 532 | 0% |

The new pitch detector adds one 18-bit multiplier and 18,176 bits of memory, counted with Yosys 0.72. With them the design would use 42,800 bits, 1.1% of the chip.

- **The memory holds only the character.** The 24,624 bits are exactly two copies of its three 19×27 pictures with 8-bit colors, one for the menu and one for the game. The rest of the screen is computed from the positions of the blocks.
- **One change every 64 ms is enough to play.** The automatic player finishes the map in 21.6 seconds in either mode, although it can change the sound only about once in four frames. It sees the exact state of the game, which a person does not.
- **Know the speed of the signal before choosing the hardware.** The parallel FFT gives a result in 27 clocks, but the sound needs one only every 768,000. Using that time replaces 9,216 multipliers with one.

## Run it

The tests need [Verilator](https://verilator.org) 5.020 or later and a C++17 compiler.

```bash
make game    # the rules, a few seconds
make sound   # loudness, pitch and commands, about a minute
make pitch   # the pitch detector, a few seconds
make board   # 4 seconds of the whole board, about 2 minutes, MODE=pitch for the pitch mode
make fft     # about 1 minute, most of it compiling
make play MODE=pitch    # the complete game, about 5 minutes, writes build/play-pitch
python3 sim/make_gif.py build/play-pitch docs/play-pitch.gif    # needs Pillow
```

For the board, create a Quartus project for the EP4CE115F29C7 with the top level `DE2_115`. Import the pins from `quartus/DE2_115.qsf`, add `quartus/DE2_115.sdc`, `rtl/*.sv` and `rtl/Altpll.v`, and add `data/` to the search path. `KEY[3]` is reset, `KEY[0]` starts the game and `SW[17]` selects the pitch mode.

```
rtl/        the design, rtl/fft/ is the pitch detection of 2022 that was not used
data/       map, character and FFT constants
sim/        models, tests and automatic player
quartus/    pin assignment and clock constraints
docs/       report of 2022, design notes, pictures
```

## Credits

Final project of a digital circuit lab course, January 2022. The sprite and ROM modules and the display timing are based on [Project F](https://projectf.io) by Will Green, MIT license ([text](LICENSES/ProjectF-MIT.txt)). The FFT of 2022 in `rtl/fft/` is based on the [Verilog FFT tutorial](https://www.runoob.com/w3cnote/verilog-fft.html) of runoob.com. The FFT of the pitch mode in `rtl/pitch.sv` was written new in 2026.

![The game on the board in 2022](docs/board-2022.png)
