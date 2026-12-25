// A player who sees the game but can only change the sound.
#pragma once
#include <algorithm>
#include <cmath>
#include <map>
#include <tuple>
#include <vector>

struct Block { int left, right, height; };

// The rules of rtl/sprite_position.sv and rtl/main_game.sv, one step per frame
struct GameModel {
    static constexpr int CHAR_X = 150, W = 19 * 4, H = 27 * 4, GOAL = 5350;
    enum Y { GROUND, JUMP, FALL };
    const std::vector<Block>* blocks;
    int x = 0, y = -10, count_jump = 0, count_fall = 0, height = 0, blk = 0;
    bool odd = false, fail = false, clear = false;
    Y state = FALL;

    int target() const {
        const Block& b = (*blocks)[blk];
        return 600 - (b.left < CHAR_X + 16 * 4 + x ? b.height : 0) - H;
    }
    void frame(bool run, int speed, bool jump, int jump_height) {
        const Block& b = (*blocks)[blk];
        const int old_y = y, floor = target();
        if (odd) {
            if (state == GROUND) {
                count_jump = 1; count_fall = 0; height = jump_height;
                if (jump) state = JUMP;
                else if (y < floor) state = FALL;
            } else if (state == JUMP && count_jump != height && y > 0) {
                y += count_jump - height; count_fall = height - count_jump; count_jump++;
            } else if (y + count_fall >= floor) {
                y = floor; state = GROUND;
            } else {
                y += count_fall; count_fall++; state = FALL;
            }
        }
        odd = !odd;
        if (run)
            x = (old_y <= 600 - b.height - H || CHAR_X + W + x + speed <= b.left)
                    ? x + speed : b.left - CHAR_X - W;
        while (blk + 1 < (int)blocks->size() && (*blocks)[blk].right < CHAR_X + 5 * 4 + x) blk++;
        fail = y == 600 - H;
        clear = CHAR_X + x >= GOAL;
    }
};

// A sound that the player can make, and the commands that it gives
struct Loudness { int volume; double amplitude; bool run; int speed; bool jump; int height; double tone = 400; int pitch = 0; };

// Beam search over the next windows of 64 ms, the time the design averages over
struct Player {
    std::vector<Loudness> choices;
    double frames_per_window;

    static void play(GameModel& g, const Loudness& l, int frames) {
        for (int i = 0; i < frames && !g.fail && !g.clear; i++) g.frame(l.run, l.speed, l.jump, l.height);
    }

    int choose(const GameModel& now, const Loudness& current, double phase) const {
        struct Node { GameModel g; int first; double score; };
        auto frames = [&](int w) { return int(phase + (w + 1) * frames_per_window) - int(phase + w * frames_per_window); };
        std::vector<Node> beam{{now, -1, 0}};
        play(beam[0].g, current, frames(0));
        for (int w = 1; w <= 45; w++) {
            std::map<std::tuple<int, int, int, int, int>, Node> next;
            for (const Node& n : beam)
                for (int c = 0; c < (int)choices.size(); c++) {
                    Node m = n;
                    if (!m.g.clear) play(m.g, choices[c], frames(w));
                    if (m.g.fail) continue;
                    if (m.first < 0) m.first = c;
                    m.score = m.g.x - (choices[c].jump ? 4 : 0) + n.score - n.g.x;
                    auto key = std::make_tuple(m.g.x / 4, m.g.y / 8, (int)m.g.state, m.g.count_fall / 2, m.g.height);
                    auto it = next.find(key);
                    if (it == next.end() || it->second.score < m.score) next.insert_or_assign(key, m);
                }
            if (next.empty()) break;
            beam.clear();
            for (auto& [k, n] : next) beam.push_back(n);
            std::sort(beam.begin(), beam.end(), [](const Node& a, const Node& b) { return a.score > b.score; });
            if (beam.size() > 150) beam.resize(150);
            if (beam[0].g.clear) break;
        }
        return std::max(beam[0].first, 0);
    }
};
