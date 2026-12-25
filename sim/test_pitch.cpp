// Tests the pitch detector alone. With a file name as argument it prints the
// pitch of a recording (raw, 16 bits, 32 kHz, one channel) every 64 ms.
#include <cmath>
#include <complex>
#include <cstdio>
#include <functional>
#include <random>
#include <utility>
#include <vector>
#include "Vtb_pitch.h"
#include "verilated.h"

static constexpr double PI = 3.14159265358979, BIN = 15.625;
static Vtb_pitch top;
static int failed = 0;
static long longest = 0;

static void clocks(int n = 1) { while (n--) { top.clk = 0; top.eval(); top.clk = 1; top.eval(); } }
static int clipped(double v) { return std::lround(std::max(-32768.0, std::min(32767.0, v))); }

// One window of 2048 samples. Returns the bin, and the spectrum if asked.
static int window(const std::function<double(int)>& signal, std::vector<std::complex<double>>* spectrum = nullptr) {
    for (int i = 0; i < 2048; i++) {
        top.sample = clipped(signal(i));
        top.valid = 1; clocks(); top.valid = 0; clocks(3);
    }
    long n = 0;
    bool read = false;
    while (!top.done && n < 100000) {
        clocks(); n++;
        if (top.fft_done && !read && spectrum) {
            read = true;
            for (int k = 0; k < 256; k++) { top.address = k; top.eval(); spectrum->push_back({(double)(int32_t(top.re << 14) >> 14), (double)(int32_t(top.im << 14) >> 14)}); }
        }
    }
    longest = std::max(longest, n);
    return top.bin;
}

static void report(const char* name, int right, int all) {
    printf("%s  %s: %d of %d\n", right == all ? "pass" : "FAIL", name, right, all);
    failed += right != all;
}

// A voice: all harmonics of the pitch, weaker at high frequencies and shaped by
// the resonances of a vowel
static std::vector<double> vowel(double f0, const double (&formants)[3], double peak) {
    std::vector<double> x(2048, 0);
    double highest = 0;
    for (int h = 1; h * f0 < 15000; h++) {
        std::complex<double> z = std::polar(1.0, -2 * PI * h * f0 / 32000), gain = 1.0 / (1.0 - 0.98 * z);
        for (double f : formants) {
            std::complex<double> pole = std::polar(std::exp(-PI * 100 / 32000), 2 * PI * f / 32000);
            gain /= (1.0 - pole * z) * (1.0 - std::conj(pole) * z);
        }
        for (int n = 0; n < 2048; n++) x[n] += (gain * std::polar(1.0, 2 * PI * h * f0 * n / 32000)).real();
    }
    for (double v : x) highest = std::max(highest, std::abs(v));
    for (double& v : x) v *= peak / highest;
    return x;
}

int main(int argc, char** argv) {
    top.rst_n = 1; clocks(); top.rst_n = 0; clocks(2); top.rst_n = 1; clocks(2);
    if (argc > 1) {
        FILE* f = fopen(argv[1], "rb");
        std::vector<int16_t> x(2048);
        while (f && fread(x.data(), 2, 2048, f) == 2048) {
            double sum = 0; for (int v : x) sum += v * v;
            int bin = window([&](int i) { return x[i]; });
            printf("%6.0f rms  %5.0f Hz\n", std::sqrt(sum / 2048), bin * BIN);
        }
        return 0;
    }
    std::mt19937 rng(1);
    {   // the FFT against an exact transform
        std::vector<double> x(2048);
        double worst = 0;
        for (auto [kind, level] : {std::pair<int, double>{0, 200.0}, {0, 5000.0}, {0, 32767.0}, {1, 0}, {2, 0}}) {
            for (int i = 0; i < 2048; i++)
                x[i] = kind == 0 ? clipped(level * (2.0 * rng() / rng.max() - 1)) : kind == 1 ? -32768 : i / 32 % 2 ? 32767 : -32768;
            std::vector<std::complex<double>> got;
            window([&](int i) { return x[i]; });
            window([&](int i) { return x[i]; }, &got);
            // the filter: eight ones, convolved with itself five times
            std::vector<double> h{1};
            for (int pass = 0; pass < 5; pass++) {
                std::vector<double> next(h.size() + 7, 0);
                for (size_t a = 0; a < h.size(); a++) for (int b = 0; b < 8; b++) next[a + b] += h[a];
                h = next;
            }
            for (int k = 0; k < 256; k++) {
                std::complex<double> exact = 0;
                for (int n = 0; n < 256; n++) {
                    double sum = 0;     // the window before had the same samples
                    for (size_t j = 0; j < h.size(); j++) sum += h[j] * x[(8 * n + 7 - (int)j + 2048) % 2048];
                    exact += std::floor(sum / 16384) * std::polar(1.0 / 256, -2 * PI * k * n / 256);
                }
                worst = std::max(worst, std::abs(exact - got[k]));
            }
        }
        printf("%s  FFT against an exact transform: largest error %.1f of 65536\n", worst < 4 ? "pass" : "FAIL", worst);
        failed += worst >= 4;
    }
    int right = 0, all = 0;
    for (double level : {250.0, 1000.0, 10000.0, 32767.0, 200000.0})   // the last one is clipped
        for (double f = 100; f < 1000; f += 7.3, all++)
        {
            double found = window([&](int i) { return level * std::sin(2 * PI * f * i / 32000 + f); }) * BIN;
            if (std::abs(found - f) <= 0.55 * BIN) right++;
            else printf("      %.1f Hz at amplitude %.0f: found %.1f Hz\n", f, level, found);
        }
    report("tones from 100 to 1000 Hz, nearest step", right, all);

    const double a[3] = {730, 1090, 2440}, i[3] = {270, 2290, 3010}, u[3] = {300, 870, 2240}, e[3] = {530, 1840, 2480};
    int name = 0;
    for (auto* formants : {&a, &e, &i, &u}) {
        right = all = 0;
        for (double level : {300.0, 3000.0, 30000.0})
            for (double f0 = 100; f0 < 700; f0 += 11, all++) {
                auto x = vowel(f0, *formants, level);
                double found = window([&](int n) { return x[n]; }) * BIN;
                if (std::abs(found - f0) <= BIN) right++;
                else printf("      %.0f Hz at amplitude %.0f: found %.0f Hz\n", f0, level, found);
            }
        char text[80];
        snprintf(text, sizeof text, "vowel \"%c\" from 100 to 700 Hz, within one step", "aeiu"[name++]);
        report(text, right, all);
    }
    right = all = 0;
    for (double level : {100.0, 3000.0, 30000.0})
        for (int n = 0; n < 1000; n++, all++) right += window([&](int) { return level * (2.0 * rng() / rng.max() - 1); }) == 0;
    printf("%s  noise has no pitch: %d of %d, at least 99.5%% expected\n", right >= 0.995 * all ? "pass" : "FAIL", right, all);
    failed += right < 0.995 * all;
    // A higher tone that the reduction to 4 kHz folds down must not look like a
    // pitch that gives less than the highest jump (bin 44)
    right = all = 0;
    for (double level : {1000.0, 10000.0, 32767.0})
        for (double f = 2000; f < 16000; f += 23, all++) {
            auto tone = [&](int i) { return level * std::sin(2 * PI * f * i / 32000); };
            window(tone);
            int bin = window(tone);
            if (bin == 0 || bin >= 44) right++;
            else printf("      %.0f Hz at amplitude %.0f: found %.0f Hz\n", f, level, bin * BIN);
        }
    report("tones from 2 to 16 kHz give no pitch below 687 Hz", right, all);
    right = all = 0;
    for (double hum : {50.0, 60.0})
        for (double level : {100.0, 300.0, 1000.0})
            for (double f = 130; f < 1000; f += 17, all++)
                right += std::abs(window([&](int i) { return 1000 * std::sin(2 * PI * f * i / 32000) + level * std::sin(2 * PI * hum * i / 32000 + f); }) * BIN - f) <= BIN;
    report("tones with hum of the power line, within one step", right, all);
    // The lowest peak counts from 1/64 of the power of the strongest
    auto two = [&](double weak) { return window([&](int i) { return 5000 * std::sin(2 * PI * 750 * i / 32000) + weak * 5000 * std::sin(2 * PI * 250 * i / 32000); }) * BIN; };
    report("a weak pitch below a strong overtone", (two(0.12) == 250) + (two(0.09) == 750), 2);
    report("silence has no pitch", window([](int) { return 0; }) == 0, 1);
    report("a constant has no pitch", window([](int) { return 9000; }) == 0, 1);
    printf("%s  time for one result: %ld clocks\n", longest < 12500 ? "pass" : "FAIL", longest);
    return failed > 0;
}
