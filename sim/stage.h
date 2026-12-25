// The map and the sound levels, read from the same files as the hardware
#pragma once
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include "player.h"

static std::vector<Block> read_stage(const char* name) {
    std::vector<Block> blocks;
    FILE* file = fopen(name, "r");
    if (!file) { fprintf(stderr, "cannot open %s\n", name); exit(1); }
    unsigned left, right, height, status;
    while (fscanf(file, "%4x%4x%4x%1x", &left, &right, &height, &status) == 4)
        blocks.push_back({(int)left, (int)right, (int)height});
    fclose(file);
    return blocks;
}

// rtl/average2048.sv for one period of a sine wave with this amplitude
static int volume_of(double amplitude, double tone = 400) {
    long sum = 0;
    for (int i = 0; i < 2048; i++) {
        double sample = amplitude * std::sin(2 * M_PI * tone * i / 32000);
        int value = std::abs((int)std::lround(std::max(-32768.0, std::min(32767.0, sample))));
        if (value == 32768) sum += 100;
        else for (int bit = 14; bit >= 5; bit--)
            if (value >> bit & 1) { sum += (bit - 4) * 10; break; }
    }
    return sum >> 11;
}

// The commands for a loudness, as in the table in the README
static Loudness commands_of(int v, double amplitude = 0) {
    return {v, amplitude, v >= 30, v >= 60 ? 4 : v >= 45 ? 3 : 2, v >= 70, v >= 90 ? 26 : v >= 80 ? 23 : 20};
}

static Loudness loudness_of(double amplitude) { return commands_of(volume_of(amplitude), amplitude); }

static std::vector<Loudness> loudness_levels() {
    std::vector<Loudness> levels;
    for (int wanted : {0, 37, 52, 65, 75, 85, 94}) {
        double a = 0;
        while (volume_of(a) < wanted) a = a * 1.05 + 1;
        levels.push_back(loudness_of(a));
    }
    return levels;
}

// The same in the pitch mode. The pitch has steps of 15.625 Hz.
static Loudness commands_of_pitch(int v, int pitch, double amplitude = 0) {
    Loudness l = commands_of(v, amplitude);
    l.jump = l.run && pitch >= 20;
    l.height = pitch < 20 ? 20 : std::min(26, 20 + (pitch - 20) / 4);
    l.pitch = pitch;
    if (pitch) l.tone = pitch * 15.625;
    return l;
}

// Silence, and three walking speeds with a low voice or one of seven high ones
static std::vector<Loudness> pitch_sounds() {
    std::vector<Loudness> sounds{commands_of_pitch(0, 0)};
    for (int wanted : {37, 52, 65})
        for (int pitch : {12, 21, 25, 29, 33, 37, 41, 46}) {
            double a = 1;
            while (volume_of(a, pitch * 15.625) < wanted) a = a * 1.05 + 1;
            sounds.push_back(commands_of_pitch(volume_of(a, pitch * 15.625), pitch, a));
        }
    return sounds;
}

// 2048 samples at 32 kHz, in frames of 1056 x 628 pixels at 40 MHz
static constexpr double WINDOW_FRAMES = 2048 / 32000.0 * 40e6 / (1056 * 628);
