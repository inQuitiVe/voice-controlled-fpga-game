# Design notes

## Clocks

| Clock | Source | Used by |
|---|---|---|
| 40 MHz | PLL | `TopStage`: display, menu, game |
| 12 MHz | PLL | `TopControl` state machine, clock of the audio codec |
| 12 MHz (`AUD_BCLK`) | Audio codec | `AudRecorder`, `average2048` |
| 100 kHz | PLL | `I2cInitializer` |

The run and jump commands go from the 12 MHz domain to the pixel clock without synchronizers, as in 2022.

## Sound input

`I2cInitializer` writes 11 registers of the WM8731 at address `0x34`. The codec is the master of the audio interface, in I2S format with 16 bits, and samples at 32 kHz. `AudRecorder` takes the right channel.

`average2048` gives each sample a value from the highest 1 bit of its absolute value: 10 for bit 5, 20 for bit 6, up to 100 for bits 14 and 15. Samples below 32 give 0. The loudness is the average of 2,048 values, which takes 64 ms.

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

Besides the repairs in the README: the background is cyan as in the photo of 2022 (the file gave magenta), the map has 17 blocks instead of the 8 in the parameter list, the seven-segment displays show the loudness and the state, and the PLL is no longer reset by a signal that nothing drives.

## Simulation

| File | Content |
|---|---|
| `sim/codec_model.sv` | WM8731: receives the I2C settings and sends I2S samples |
| `sim/board.h` | Clocks, microphone signal and picture capture |
| `sim/player.h` | The rules of the game in C++, written after the RTL, and the automatic player, which searches ahead in this model |
| `sim/screen.h` | The picture that the rules ask for |
| `sim/Altpll_sim.sv` | Replaces the PLL |
