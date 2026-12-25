// Compares the FFT of 2022 with an exact transform for pure tones. The FFT is
// not part of the game, see "The FFT of 2022" in docs/design.md.
#include <cmath>
#include <complex>
#include <cstdio>
#include "Vtb_fft.h"
#include "verilated.h"

int main() {
    Vtb_fft t;
    auto clocks = [&] { t.clk = 0; t.eval(); t.clk = 1; t.eval(); };
    t.rst_n = 1; t.eval(); t.rst_n = 0; clocks(); t.rst_n = 1; clocks();
    int failed = 0;
    for (int amplitude : {60, 1000})
        for (int tone : {200, 440, 1000, 3000, 6000}) {
            for (int i = 0; i < 512; i++) t.x[i] = std::lround(amplitude * std::sin(2 * M_PI * tone * i / 32000));
            t.start = 1; clocks(); t.start = 0;
            for (int n = 0; !t.done && n < 200; n++) clocks();
            int peak = 1; double highest = 0, error = 0;
            for (int k = 0; k < 512; k++) {
                std::complex<double> exact = 0, got((int16_t)t.re[k], (int16_t)t.im[k]);
                for (int i = 0; i < 512; i++) exact += double((int16_t)t.x[i]) * std::polar(1.0, -2 * M_PI * k * i / 512);
                error = std::max(error, std::abs(exact - got));
                if (k > 0 && k < 256 && std::abs(got) > highest) { highest = std::abs(got); peak = k; }
            }
            // Loud tones overflow the 16-bit numbers, which is a known limit
            bool expected = amplitude > 100 || (std::abs(peak * 62.5 - tone) <= 31.25 && error < 0.02 * amplitude * 256);
            printf("%s  %4d Hz, amplitude %4d: found %6.1f Hz, largest error %.1f%% of the peak%s\n", !expected ? "FAIL" :
                   amplitude > 100 ? "info" : "pass", tone, amplitude, peak * 62.5, 100 * error / (amplitude * 256),
                   amplitude > 100 ? " (overflow)" : "");
            failed += !expected;
            clocks(); clocks();
        }
    return failed > 0;
}
