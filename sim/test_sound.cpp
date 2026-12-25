// Loudness mode: constant sample values on both sides of every threshold.
// Pitch mode: tones on both sides of every threshold. The expected values are written out here, not computed.
#include <cmath>
#include <cstdio>
#include "Vtb_sound.h"
#include "verilated.h"

int main() {
    Vtb_sound top;
    // Of every ten samples, `high` have the value a and the others the value b
    struct Case { int a, b, high, volume, run, speed, jump, height; };
    const Case cases[] = {
        {0, 0, 10, 0, 0, 2, 0, 20},              {31, -31, 5, 0, 0, 2, 0, 20},
        {32, -63, 5, 10, 0, 2, 0, 20},           {128, 64, 9, 29, 0, 2, 0, 20},
        {128, -255, 5, 30, 1, 2, 0, 20},         {512, 256, 4, 44, 1, 2, 0, 20},
        {512, 256, 6, 46, 1, 3, 0, 20},          {1024, 512, 9, 59, 1, 3, 0, 20},
        {1024, -2047, 5, 60, 1, 4, 0, 20},       {2048, 1024, 9, 69, 1, 4, 0, 20},
        {2048, -4095, 5, 70, 1, 4, 1, 20},       {4096, 2048, 9, 79, 1, 4, 1, 20},
        {4096, -8191, 5, 80, 1, 4, 1, 23},       {8192, 4096, 9, 89, 1, 4, 1, 23},
        {8192, -16383, 5, 90, 1, 4, 1, 26},      {16384, -32767, 5, 100, 1, 4, 1, 26},
        {32767, -32768, 5, 100, 1, 4, 1, 26},
    };
    long half_cycles = 0, samples = 0;
    double tone = 0, amplitude = 0;
    const Case* now = &cases[0];
    bool taken = false;
    auto tick = [&] {
        half_cycles++;
        top.clk_12m = half_cycles & 1;
        if (half_cycles % 120 == 0) top.clk_100k = half_cycles / 120 & 1;
        top.eval();
        if (top.next_sample && !taken) {
            top.mic = top.pitch_mode ? std::lround(amplitude * std::sin(2 * M_PI * tone * samples / 32000))
                                     : samples % 10 < now->high ? now->a : now->b;
            samples++;
        }
        taken = top.next_sample;
    };
    top.rst_n = 1; for (int i = 0; i < 500; i++) tick();
    top.rst_n = 0; for (int i = 0; i < 500; i++) tick();
    top.rst_n = 1;

    int failed = 0;
    for (const Case& c : cases) {
        now = &c;
        bool before = top.volume_ready;
        for (int windows = 0; windows < 2;) {     // the first window still has old samples
            tick();
            windows += before && !top.volume_ready;
            before = top.volume_ready;
        }
        for (int i = 0; i < 10; i++) tick();
        // An average that is not a whole number is rounded down
        bool volume = top.volume == c.volume || top.volume == c.volume - 1;
        if (c.a == -c.b || c.volume % 10 == 0) volume = top.volume == c.volume;
        bool ok = volume && top.run == c.run && top.run_speed == c.speed && top.jump == c.jump && top.jump_height == c.height;
        printf("%s  samples %6d and %6d: loudness %3d, %s", ok ? "pass" : "FAIL", c.a, c.b, top.volume, top.run ? "walk" : "stand");
        if (top.run) printf(" %d", top.run_speed);
        if (top.jump) printf(", jump %d", top.jump_height);
        printf("\n");
        failed += !ok;
    }

    struct Tone { double tone, amplitude; int run, speed, jump, height; };
    const Tone tones[] = {
        {296.875, 1200, 1, 3, 0, 20},  {312.5, 1200, 1, 3, 1, 20},   {359.375, 1200, 1, 3, 1, 20},
        {375, 1200, 1, 3, 1, 21},      {437.5, 1200, 1, 3, 1, 22},   {500, 1200, 1, 3, 1, 23},
        {562.5, 1200, 1, 3, 1, 24},    {625, 1200, 1, 3, 1, 25},     {671.875, 1200, 1, 3, 1, 25},
        {687.5, 1200, 1, 3, 1, 26},    {1500, 1200, 1, 3, 1, 26},
        {421.875, 1200, 1, 3, 1, 21},  {484.375, 1200, 1, 3, 1, 22}, {546.875, 1200, 1, 3, 1, 23},
        {609.375, 1200, 1, 3, 1, 24},
        {500, 290, 0, 2, 0, 23},       {500, 400, 1, 2, 1, 23},      // around loudness 30
        {500, 950, 1, 2, 1, 23},       {500, 1100, 1, 3, 1, 23},     // around 45
        {500, 2600, 1, 3, 1, 23},      {500, 3000, 1, 4, 1, 23},     // around 60
        {156.25, 30000, 1, 4, 0, 20},  // loud and low: fast, no jump
    };
    top.pitch_mode = 1;
    int old_volume = top.volume, since = 1000, early = 0;   // both results must change together
    for (const Tone& c : tones) {
        tone = c.tone; amplitude = c.amplitude;
        bool before = top.pitch_ready;
        for (int windows = 0; windows < 2;) {
            tick();
            windows += before && !top.pitch_ready;
            since = top.pitch_ready ? 0 : since + 1;
            if (top.volume != old_volume) { early += since > 4; old_volume = top.volume; }
            before = top.pitch_ready;
        }
        for (int i = 0; i < 10; i++) tick();
        bool ok = std::abs(top.pitch * 15.625 - c.tone) < 1 && top.run == c.run && top.run_speed == c.speed &&
                  top.jump == c.jump && top.jump_height == c.height;
        printf("%s  tone %6.1f Hz, amplitude %5.0f: pitch %6.1f Hz, loudness %2d, %s", ok ? "pass" : "FAIL", c.tone,
               c.amplitude, top.pitch * 15.625, top.volume, top.run ? "walk" : "stand");
        if (top.run) printf(" %d", top.run_speed);
        if (top.jump) printf(", jump %d", top.jump_height);
        printf("\n");
        failed += !ok;
    }
    printf("%s  loudness and pitch change together\n", early ? "FAIL" : "pass");
    return failed + early > 0;
}
