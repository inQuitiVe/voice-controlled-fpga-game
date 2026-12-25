// Clocks, microphone and screen for the Verilated board
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <vector>
#include "Vtb_board.h"
#include "verilated.h"

// The microphone signal has 16 bits. Louder sounds are cut off.
static int clipped(double value) { return std::lround(std::max(-32768.0, std::min(32767.0, value))); }

struct Board {
    static constexpr int WIDTH = 800, HEIGHT = 600;
    Vtb_board top;
    uint64_t step = 0;            // 1 step = 1/240 us
    uint64_t pixel_clocks = 0;
    double amplitude = 0;         // of the sound at the microphone, clipped above 32767
    double tone = 400;            // Hz
    double phase = 0;
    std::vector<int16_t> recording;
    std::vector<uint8_t> picture; // the pixels since the last frame signal
    std::function<void()> on_pixel_clock = [] {};

    Board() { top.key = 0xF; }    // the buttons are active low

    double seconds() const { return step / 240e6; }

    void tick() {                 // to the next edge of any clock
        // 40 MHz, 12 MHz and 100 kHz: edges every 3, 10 and 1200 steps
        uint64_t next = std::min(step / 3 * 3 + 3, step / 10 * 10 + 10);
        step = next;
        bool pixel_edge = step % 3 == 0 && step / 3 % 2 == 1;
        if (step % 3 == 0) top.clk_pix = step / 3 % 2;
        if (step % 10 == 0) top.clk_12m = step / 10 % 2;
        if (step % 1200 == 0) top.clk_100k = step / 1200 % 2;
        top.eval();
        if (top.next_sample && !taken) {
            top.mic = clipped(amplitude * std::sin(phase));
            phase = std::fmod(phase + 2 * M_PI * tone / 32000, 2 * M_PI);
            recording.push_back(top.mic);
        }
        taken = top.next_sample;
        if (pixel_edge) {
            pixel_clocks++;
            if (keep_picture && top.blank_n) {
                picture.push_back(top.r);
                picture.push_back(top.g);
                picture.push_back(top.b);
            }
            on_pixel_clock();
        }
    }

    void run_for(double time) { for (double end = seconds() + time; seconds() < end;) tick(); }

    void reset() {                // KEY[3]
        run_for(1e-6);
        top.key &= ~8; run_for(25e-6);
        top.key |= 8;
    }

    void press_start(double time = 2e-6) { top.key &= ~1; run_for(time); top.key |= 1; }

    bool keep_picture = false;

private:
    bool taken = false;
};
