# Design notes

## Clocks

| Clock | Source | Used by |
|---|---|---|
| 40 MHz | PLL | `TopStage`: display, menu, game |
| 12 MHz | PLL | `TopControl` state machine, clock of the audio codec |
| 12 MHz (`AUD_BCLK`) | Audio codec | `AudRecorder`, `average2048`, `pitch` |
| 100 kHz | PLL | `I2cInitializer` |

The loudness, the pitch and the mode switch are synchronized to the 12 MHz clock. The run and jump commands go from there to the pixel clock without synchronizers, as in 2022.

## Sound input

`I2cInitializer` writes 11 registers of the WM8731 at address `0x34`. The codec is the master of the audio interface, in I2S format with 16 bits, and samples at 32 kHz. `AudRecorder` takes the right channel.

`average2048` gives each sample a value from the highest 1 bit of its absolute value: 10 for bit 5, 20 for bit 6, up to 100 for bits 14 and 15. Samples below 32 give 0. The loudness is the average of 2,048 values, which takes 64 ms.

## Pitch

`pitch` works on the same 2,048 samples as `average2048`.

1. **Filter and reduce.** A sum of eight samples, applied five times (a CIC filter), keeps one value for eight samples. This gives 256 values of 17 bits at 4 kHz, stored in the order that the FFT needs. A tone above 2 kHz still appears at a lower frequency after this step. The filter weakens the tones that would appear below 687 Hz by a factor of more than 3,000, so step 4 rejects them. Tones that appear higher give the highest jump, as their pitch would.
2. **FFT.** 256 points, radix 2, in one memory of 256 × 36 bits. Each of the 1,024 butterflies takes 9 clocks: two reads, four multiplications and two writes. Each stage divides by two with rounding, so the result is the transform divided by 256.
3. **Window.** A Hann window reduces the leakage of a tone into other bins. It is applied to the spectrum as `(2 x[k] - x[k-1] - x[k+1]) / 2`, which needs only additions.
4. **Search.** The first pass over bins 6 to 127 finds the highest power and the total. The second pass takes the first peak with at least 1/64 of the highest power. A peak is higher than its neighbors, so the lowest possible result is about 94 Hz and the highest is bin 126, 1,969 Hz. The result is 0 if no two neighboring bins have 1/4 of the total power, or if the strongest bin belongs to an amplitude below 32.

One bin is 15.625 Hz. The result is ready about 11,000 clocks (0.9 ms) after the last sample. In the pitch mode the loudness waits for it, so that both change together.

The jump strength `h` (see Movement) is 20 at bin 20 (312.5 Hz) and rises by one every four bins, up to 26 at bin 44 (687.5 Hz).

| Memory | Size |
|---|---|
| Samples | 256 × 17 bits |
| FFT | 256 × 36 bits |
| Constants, `data/twiddle.mem`, written by `sim/make_twiddle.py` | 128 × 36 bits |

## Map format

`data/stage.mem` has one line per block with 13 hexadecimal digits.

| Digits | Field |
|---|---|
| 4 | Left edge, in pixels from the start of the map |
| 4 | Right edge |
| 4 | Height above the bottom of the screen |
| 1 | Status, bit 0 set for a block that hangs from the top. Not used in this map |

When the game starts, `main_game` loads blocks into the 10-entry buffer until one lies outside the screen. During the game it loads the next block when the newest one reaches the right edge of the screen, and stops after the last one.

## Movement

The character stays at 150 pixels from the left edge and the map moves.

- **Walking.** The map moves by the speed (2, 3 or 4 pixels) in each frame. If the character is below the top of the next block, it stops at the side of that block.
- **Jumping.** The vertical position changes in every second frame. The jump signal gives a strength `h` of 20, 23 or 26. The first step of the jump is `h - 1` pixels and each step is one pixel shorter than the last, so the jump rises `h(h - 1) / 2` pixels. It ends early when the character reaches the top of the screen, which it can pass by a few pixels. The fall is the same in reverse.
- **Losing and winning.** The game ends when the character reaches the bottom of the screen, or when it reaches position 5,350. Both lead back to the menu.

## Drawing

`display_signal` counts through 1,056 × 628 pixel clocks per frame, of which 800 × 600 are visible, and gives the position of the current pixel. `main_game` compares this position with the 10 blocks. `sprite` reads one line of the character at a time and repeats each pixel and each line four times. The sprite ROM holds 8-bit color numbers, which a second small ROM turns into 24-bit colors.

## Changes to the files of 2022

The background is cyan as in the photo of 2022 (the file gave magenta), the map has 17 blocks instead of the 8 in the parameter list, the seven-segment displays show the loudness and the state, and the PLL is no longer reset by a signal that nothing drives.

These parts were not in the repository and were written again:

| Missing part | How it was rebuilt |
|---|---|
| Map | Copied from the report, which prints all 17 blocks |
| `TopStage` (menu, game and display together) | Written from the block diagram in the report |
| Jump control | The top-level file in the repository took the jump from a pitch module, `FFTTop`, which is lost. In the block diagram of the report it comes from `TopControl`, which measures loudness, so we connected that. Its thresholds are not recorded, and 70, 80 and 90 are our choice of 2026 |
| Clock generator | Written for the PLL of the Cyclone IV. Not compiled with Quartus |

These errors were repaired:

| Error | Effect |
|---|---|
| A jump could start with the counters of the previous one | When the jump signal is held, as in a long shout, the character fell through the floor |
| After its last block, the map was loaded again from the start | With the map in the report, the floor disappeared before the goal |
| The sprite started one clock before its data arrived | Black pixels to the left of the character |
| The lowest sample value, -32768, counted as silence | A shout that overdrives the microphone could measure too quiet for a jump |
| Wrong constants in the FFT | The wrong frequency, see below |
| Overflow in the FFT, not repaired because the new FFT replaces it | Wrong results for all but quiet sounds |

### The FFT of 2022

The first idea was to jump when the voice is high. The report says that this signal was not stable enough to control the character. In 2026 we simulated the 512-point FFT from the repository and found two errors that the report does not mention.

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

## Simulation

| File | Content |
|---|---|
| `sim/codec_model.sv` | WM8731: receives the I2C settings and sends I2S samples |
| `sim/board.h` | Clocks, microphone signal and picture capture |
| `sim/player.h` | The rules of the game in C++, written after the RTL, and the automatic player, which searches ahead in this model |
| `sim/stage.h` | The map, the sounds that the player can make, and the thresholds of both modes |
| `sim/screen.h` | The picture that the rules ask for |
| `sim/Altpll_sim.sv` | Replaces the PLL |
