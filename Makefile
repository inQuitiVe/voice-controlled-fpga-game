VERILATOR ?= verilator
SIM_RTL   := $(filter-out rtl/DE2_115.sv,$(wildcard rtl/*.sv))
GAME_RTL  := $(addprefix rtl/,main_game.sv moving_sprite.sv sprite.sv sprite_position.sv rom_async.sv rom_sync.sv)
BOARD     := sim/tb_board.sv sim/codec_model.sv sim/Altpll_sim.sv rtl/DE2_115.sv $(SIM_RTL)
HEADERS   := $(wildcard sim/*.h)
FLAGS     := --cc --exe --build -j 2 -O3 --x-assign fast --x-initial fast --noassert \
             -CFLAGS "-O3 -std=c++17" -Wall sim/lint.vlt

.PHONY: all test game sound pitch board play fft clean
all: test

# The game rules, thousands of games without the screen
game: build/game/Vtb_game
	cd data && ../$<

build/game/Vtb_game: sim/tb_game.sv sim/test_game.cpp $(GAME_RTL) $(HEADERS) sim/lint.vlt
	@mkdir -p $(@D)
	$(VERILATOR) $(FLAGS) --Mdir $(@D) --top-module tb_game $(abspath $(filter-out %.vlt %.h,$^))

# From the microphone to the commands, without the screen
SOUND := sim/tb_sound.sv sim/codec_model.sv $(addprefix rtl/,TopControl.sv I2cInitializer.sv AudRecorder.sv average2048.sv pitch.sv)
sound: build/sound/Vtb_sound
	cd data && ../$<

build/sound/Vtb_sound: $(SOUND) sim/test_sound.cpp $(HEADERS) sim/lint.vlt
	@mkdir -p $(@D)
	$(VERILATOR) $(FLAGS) --Mdir $(@D) --top-module tb_sound $(abspath $(filter-out %.vlt %.h,$^))

# The pitch detector
pitch: build/pitch/Vtb_pitch
	cd data && ../$<

build/pitch/Vtb_pitch: sim/tb_pitch.sv rtl/pitch.sv sim/test_pitch.cpp sim/lint.vlt
	@mkdir -p $(@D)
	$(VERILATOR) $(FLAGS) --Mdir $(@D) --top-module tb_pitch $(abspath $(filter-out %.vlt %.h,$^))

# The whole design, from the microphone to the VGA pins
SECONDS ?= 4
MODE    ?= loudness
board: build/board/Vtb_board
	cd data && ../$< $(MODE) $(SECONDS)

# The same until the goal, with video, sound and a trace in build/play-loudness or
# build/play-pitch
play: build/board/Vtb_board
	@mkdir -p build/play-$(MODE)
	cd data && ../$< $(MODE) 1e9 ../build/play-$(MODE)

build/board/Vtb_board: $(BOARD) sim/play.cpp $(HEADERS) sim/lint.vlt
	@mkdir -p $(@D)
	$(VERILATOR) $(FLAGS) --Mdir $(@D) --top-module tb_board $(abspath $(filter-out %.vlt %.h,$^))

# The FFT of 2022, which is not part of the game
fft: build/fft/Vtb_fft
	cd rtl/fft && ../../$<

build/fft/Vtb_fft: sim/tb_fft.sv rtl/fft/fft.sv rtl/fft/butterfly.v sim/test_fft.cpp
	@mkdir -p $(@D)
	$(VERILATOR) --cc --exe --build -j 2 -O1 --output-split 20000 -CFLAGS "-O0" -Wno-lint -Wno-style -Wno-fatal \
		--Mdir $(@D) --top-module tb_fft $(abspath $^)

test: game sound pitch board fft
	$(MAKE) board MODE=pitch

clean:
	rm -r build
