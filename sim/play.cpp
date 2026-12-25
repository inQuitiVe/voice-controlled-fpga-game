// Plays the game on the whole design: sound goes in at the microphone, the
// picture comes out at the VGA pins.
//
// usage: play loudness|pitch [seconds of play, default: until the goal] [output folder]
#include <cstdio>
#include <cstdlib>
#include <string>
#include "board.h"
#include "player.h"
#include "screen.h"
#include "stage.h"

static int failed = 0;
static void report(const char* name, bool ok, const std::string& text = "") {
    printf("%s  %s%s%s\n", ok ? "pass" : "FAIL", name, text.empty() ? "" : ": ", text.c_str());
    fflush(stdout);
    failed += !ok;
}

static void write_wav(const std::string& name, const std::vector<int16_t>& data) {
    FILE* f = fopen(name.c_str(), "wb");
    auto put = [&](uint32_t v, int n) { fwrite(&v, 1, n, f); };
    uint32_t bytes = data.size() * 2;
    fwrite("RIFF", 1, 4, f); put(36 + bytes, 4); fwrite("WAVEfmt ", 1, 8, f);
    put(16, 4); put(1, 2); put(1, 2); put(32000, 4); put(64000, 4); put(2, 2); put(16, 2);
    fwrite("data", 1, 4, f); put(bytes, 4); fwrite(data.data(), 1, bytes, f);
    fclose(f);
}

int main(int argc, char** argv) {
    const bool pitch_mode = argc > 1 && argv[1] == std::string("pitch");
    if (argc < 2 || (!pitch_mode && argv[1] != std::string("loudness"))) {
        fprintf(stderr, "usage: play loudness|pitch [seconds] [output folder]\n");
        return 2;
    }
    double limit = argc > 2 ? atof(argv[2]) : 1e9;
    std::string folder = argc > 3 ? argv[3] : "";
    Board board;
    auto& top = board.top;
    top.pitch_mode = pitch_mode;
    auto blocks = read_stage("stage.mem");
    Screen screen;
    Player player{pitch_mode ? pitch_sounds() : loudness_levels(), WINDOW_FRAMES};

    // 1. The codec gets its settings over I2C
    board.reset();
    while (top.i2c_written != 0x7FF && board.seconds() < 0.02) board.tick();
    // line in, headphones, microphone path, power, I2S 16 bits master, 32 kHz USB mode, active, reset
    const int settings[16] = {0x97, 0x97, 0x79, 0x79, 0x15, 0, 0, 0x42, 0x19, 1, 0, 0, 0, 0, 0, 0};
    bool right = top.i2c_written == 0x7FF && !top.i2c_bad;
    for (int i = 0; i < 16; i++) right &= top.i2c_regs[i] == settings[i];
    report("audio codec set up over I2C", right,
           std::to_string(board.seconds() * 1e3) + " ms");

    // 2. Timing of the VGA signals over one frame
    {
        long clocks = 0, h_high = 0, v_high = 0, visible = 0, h_pulses = 0;
        bool h_old = top.hsync, started = false, done = false;
        board.on_pixel_clock = [&] {
            if (top.frame) { done = started; started = true; if (!done) { clocks = h_high = v_high = visible = h_pulses = 0; } }
            if (!done) { clocks++; h_high += top.hsync; v_high += top.vsync; visible += top.blank_n; h_pulses += top.hsync && !h_old; }
            h_old = top.hsync;
        };
        while (!done) board.tick();
        report("VGA timing, 800x600 at 60 Hz", clocks == 1056 * 628 && h_pulses == 628 && h_high == 128 * 628 &&
               v_high == 4 * 1056 && visible == 800 * 600, std::to_string(40e6 / clocks) + " frames per second");
    }

    // 3. Play
    GameModel game;
    game.blocks = &blocks;
    int now = 0, next = 0, frames = 0, checked = 0, wrong_pixels = 0, different = 0, volumes = 0, wrong_volumes = 0, wrong_commands = 0, wrong_pitches = 0;
    bool playing = false, compare = false, volume_was_ready = false, result_was_ready = false;
    uint64_t last_frame = 0;
    double start = 0;
    FILE* video = folder.empty() ? nullptr : fopen((folder + "/play.rgb").c_str(), "wb");
    FILE* trace = folder.empty() ? nullptr : fopen((folder + "/play.csv").c_str(), "w");
    if (trace) fprintf(trace, "frame,volume,pitch,run_speed,jump,x,y\n");
    std::vector<uint8_t> small;
    size_t recording_start = 0;

    board.on_pixel_clock = [&] {
        if (compare) {   // one clock after the frame signal
            compare = false;
            different += (int)top.map_x != game.x || (int16_t)top.sprite_y != game.y;
        }
        if (!top.frame) return;
        if (!playing && !top.in_menu) { playing = true; start = board.seconds(); recording_start = board.recording.size(); }
        if (video && playing && frames % 3 == 0 && board.picture.size() == 800 * 600 * 3) {
            small.clear();
            for (int y = 0; y < 600; y += 2) for (int x = 0; x < 800; x += 2)
                small.insert(small.end(), &board.picture[(y * 800 + x) * 3], &board.picture[(y * 800 + x) * 3] + 3);
            fwrite(small.data(), 1, small.size(), video);
        }
        if (playing) {
            if (frames > 1 && frames % 10 == 0) {
                int w = screen.wrong_pixels(game, board.picture);
                if (w && !wrong_pixels) printf("      frame %d: %d wrong pixels\n", frames, w);
                wrong_pixels += w; checked++;
            }
            if (trace) fprintf(trace, "%d,%d,%g,%d,%d,%d,%d\n", frames, top.volume, top.pitch * 15.625, top.run ? top.run_speed : 0, top.jump, game.x, game.y);
            const Loudness c = pitch_mode ? commands_of_pitch(top.volume, top.pitch) : commands_of(top.volume);
            wrong_commands += top.run != c.run || top.run_speed != c.speed || top.jump != c.jump || top.jump_height != c.height;
            game.frame(c.run, c.speed, c.jump, c.height);
            compare = true;
            frames++;
        }
        board.picture.clear();
        last_frame = board.pixel_clocks;
    };

    board.press_start();
    board.picture.clear();
    board.keep_picture = true;
    while (!game.fail && !game.clear && board.seconds() < 5 + limit && (!playing || board.seconds() - start < limit)) {
        board.tick();
        if (volume_was_ready && !top.volume_ready) {   // every 64 ms
            now = next;
            if (playing) next = player.choose(game, player.choices[now], double(board.pixel_clocks - last_frame) / (1056 * 628));
            board.amplitude = player.choices[next].amplitude;
            board.tone = player.choices[next].tone;
        }
        volume_was_ready = top.volume_ready;
        // In the pitch mode the commands change 1 ms later, with the pitch
        bool ready = pitch_mode ? top.pitch_ready : top.volume_ready;
        if (result_was_ready && !ready && volumes++ > 1) {
            wrong_volumes += std::abs(top.volume - player.choices[now].volume) > 1;
            wrong_pitches += std::abs(top.pitch - player.choices[now].pitch) > 1;
        }
        result_was_ready = ready;
    }
    double time = board.seconds() - start;
    char text[200];
    snprintf(text, sizeof text, "%d of %d measurements", volumes - 2 - wrong_volumes, volumes - 2);
    report("volume from the microphone signal", !wrong_volumes && volumes > 3, text);
    if (pitch_mode) {
        snprintf(text, sizeof text, "%d of %d measurements", volumes - 2 - wrong_pitches, volumes - 2);
        report("pitch from the microphone signal", !wrong_pitches && volumes > 3, text);
    }
    snprintf(text, sizeof text, "%d of %d frames", frames - different, frames);
    report("commands for the sound", playing && !wrong_commands);
    report("position of the character", playing && !different, text);
    snprintf(text, sizeof text, "%d wrong pixels in %d pictures", wrong_pixels, checked);
    report("picture on the screen", checked && !wrong_pixels, text);
    snprintf(text, sizeof text, "%.1f s, position %d of %d", time, game.x + game.CHAR_X, game.GOAL);
    report(limit < 1e9 ? "still in the game" : "goal reached", limit < 1e9 ? !game.fail : game.clear, text);
    if (game.fail || game.clear) {   // the game ends in the menu
        board.on_pixel_clock = [] {};
        for (double end = board.seconds() + 0.05; board.seconds() < end && !top.in_menu;) board.tick();
        report("back in the menu", top.in_menu);
    }
    if (!folder.empty()) {
        fclose(video); fclose(trace);
        write_wav(folder + "/play.wav", {board.recording.begin() + recording_start, board.recording.end()});
    }
    return failed > 0;
}
