// Loudness and commands for constant sample values, on both sides of every
// threshold. The expected values are written out here, not computed.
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
    const Case* now = &cases[0];
    bool taken = false;
    auto tick = [&] {
        half_cycles++;
        top.clk_12m = half_cycles & 1;
        if (half_cycles % 120 == 0) top.clk_100k = half_cycles / 120 & 1;
        top.eval();
        if (top.next_sample && !taken) top.mic = samples++ % 10 < now->high ? now->a : now->b;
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
    return failed > 0;
}
