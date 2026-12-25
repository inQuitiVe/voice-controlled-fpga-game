// Plays the game with the sound levels as input and compares the position of
// the character with the rules in player.h, frame by frame.
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>
#include "Vtb_game.h"
#include "player.h"
#include "stage.h"
#include "verilated.h"

static Vtb_game* top;
static int failed = 0;

static void clocks(int n = 1) {
    while (n--) { top->clk = 0; top->eval(); top->clk = 1; top->eval(); }
}

static void set(const Loudness& l) {
    top->run = l.run; top->run_speed = l.speed; top->jump = l.jump; top->jump_height = l.height;
}

static GameModel reset(const std::vector<Block>& blocks) {
    set({0, 0, false, 2, false, 20});
    top->rst_n = 0; clocks(4); top->rst_n = 1;
    while (!top->ready) clocks();
    clocks(40);
    GameModel g; g.blocks = &blocks;
    return g;
}

// One frame in both. The number of clocks between frames is random, since the
// result must not depend on it.
static bool frame(GameModel& g, const Loudness& l, std::mt19937& rng) {
    set(l); clocks(3);
    top->frame = 1; clocks(); top->frame = 0; clocks(30 + rng() % 7);
    g.frame(l.run, l.speed, l.jump, l.height);
    return (int)top->map_x == g.x && (int16_t)top->sprite_y == g.y && top->fail == g.fail && top->clear == g.clear;
}

static void report(const char* name, bool ok, const char* format = "", int a = 0, int b = 0) {
    printf("%s  %s", ok ? "pass" : "FAIL", name); printf(format, a, b); printf("\n");
    failed += !ok;
}

int main(int argc, char** argv) {
    top = new Vtb_game;
    auto blocks = read_stage("stage.mem");
    Player player{loudness_levels(), WINDOW_FRAMES};
    std::mt19937 rng(1);
    const Loudness quiet = player.choices[0], walk = player.choices[1], shout = player.choices.back();

    {   // a jump rises h-1, h-2, ... pixels until it stops or passes the top of the screen
        bool ok = true; std::string tested;
        for (const Loudness& l : player.choices) if (l.jump) {
            GameModel g = reset(blocks);
            for (int i = 0; i < 80; i++) ok &= frame(g, quiet, rng);
            int ground = (int16_t)top->sprite_y, top_y = ground;
            for (int i = 0; i < 4; i++) ok &= frame(g, {0, 0, false, 2, true, l.height}, rng);
            for (int i = 0; i < 130; i++) { ok &= frame(g, quiet, rng); top_y = std::min(top_y, (int)(int16_t)top->sprite_y); }
            int highest = 292;
            for (int step = l.height - 1; step > 0 && highest > 0; step--) highest -= step;
            ok &= ground == 292 && top_y == highest && (int16_t)top->sprite_y == 292;
            tested += " " + std::to_string(ground - top_y);
        }
        report(("jump heights:" + tested).c_str(), ok && tested == " 190 253 297");
    }
    {   // shouting without a pause must not push the character through the floor
        GameModel g = reset(blocks);
        bool ok = true; int lowest = 0;
        for (int i = 0; i < 600; i++) { ok &= frame(g, {0, 0, false, 2, true, 20}, rng); lowest = std::max(lowest, (int)(int16_t)top->sprite_y); }
        report("a held shout keeps jumping", ok && lowest == 292 && !top->fail, ", lowest position %d", lowest);
    }
    {   // walking without a jump ends in the first gap
        GameModel g = reset(blocks);
        bool ok = true; int i = 0;
        for (; i < 400 && !top->fail; i++) ok &= frame(g, walk, rng);
        report("walking into a gap loses", ok && top->fail, ", at x = %d", top->map_x);
    }
    for (bool pitch_mode : {false, true}) {   // the player can finish in both modes
        const Player player{pitch_mode ? pitch_sounds() : loudness_levels(), WINDOW_FRAMES};
        GameModel g = reset(blocks);
        bool ok = true; int now = 0, frames = 0; double phase = 0;
        while (!g.fail && !g.clear && ok && frames < 6000) {
            int next = player.choose(g, player.choices[now], phase);
            for (phase += player.frames_per_window; phase >= 1 && ok && !g.fail && !g.clear; phase -= 1, frames++) ok &= frame(g, player.choices[now], rng);
            now = next;
        }
        report(pitch_mode ? "the player reaches the goal in the pitch mode" : "the player reaches the goal", ok && top->clear, ", %d frames, x = %d", frames, top->map_x);
    }
    // Random sounds of both modes, so with every jump height
    std::vector<Loudness> sounds = player.choices;
    for (const Loudness& l : pitch_sounds()) sounds.push_back(l);
    int games = argc > 1 ? atoi(argv[1]) : 2000, wrong = 0; long frames = 0;
    for (int n = 0; n < games; n++) {   // random sound levels
        GameModel g = reset(blocks);
        bool ok = true;
        for (int w = 0; w < 400 && ok && !g.fail && !g.clear; w++) {
            const Loudness& l = sounds[rng() % sounds.size()];
            for (int i = 0; i < 4 && ok && !g.fail && !g.clear; i++, frames++) ok &= frame(g, l, rng);
        }
        if (!ok && !wrong++) printf("      first difference: game %d, x %d/%d, y %d/%d\n", n, top->map_x, g.x, (int16_t)top->sprite_y, g.y);
    }
    printf("%s  random games: %d of %d agree with the rules, %ld frames\n", wrong ? "FAIL" : "pass", games - wrong, games, frames);
    failed += wrong > 0;
    return failed > 0;
}
