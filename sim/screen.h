// The picture that the rules ask for, to compare with the VGA output
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "player.h"

struct Screen {
    static constexpr int W = 800, H = 600, SW = 19, SH = 27, SCALE = 4;
    std::vector<unsigned> sprite, palette;

    static std::vector<unsigned> read_hex(const char* name) {
        std::vector<unsigned> values;
        FILE* file = fopen(name, "r");
        if (!file) { fprintf(stderr, "cannot open %s\n", name); exit(1); }
        char word[256];
        while (fscanf(file, "%255s", word) == 1) {
            if (word[0] == '/') { if (!fgets(word, sizeof word, file)) break; continue; }
            values.push_back(strtoul(word, nullptr, 16));
        }
        fclose(file);
        return values;
    }
    Screen() : sprite(read_hex("main_character.mem")), palette(read_hex("main_character_palette.mem")) {}

    unsigned expected(const GameModel& g, int step, int px, int py) const {
        int dx = px - g.CHAR_X, dy = py - g.y;
        if (dx >= 0 && dy >= 0 && dx < SW * SCALE && dy < SH * SCALE) {
            unsigned index = sprite[step * SW * SH + dy / SCALE * SW + dx / SCALE];
            if (index != 0xFF) return palette[index];
        }
        for (const Block& b : *g.blocks)
            if (px + g.x >= b.left && px + g.x <= b.right && py >= H - b.height) return 0x505050;
        return 0x00FFFF;
    }
    // Wrong pixels against the best of the three walking pictures
    int wrong_pixels(const GameModel& g, const std::vector<uint8_t>& picture) const {
        if (picture.size() != W * H * 3) return W * H;
        int best = W * H;
        for (int step = 0; step < 3; step++) {
            int wrong = 0;
            for (int y = 0; y < H; y++)
                for (int x = 0; x < W; x++) {
                    const uint8_t* p = &picture[(y * W + x) * 3];
                    wrong += (unsigned(p[0]) << 16 | p[1] << 8 | p[2]) != expected(g, step, x, y);
                }
            best = std::min(best, wrong);
        }
        return best;
    }
};
