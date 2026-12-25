// The whole FPGA design with a model of the audio codec. Inputs: clocks,
// buttons and the microphone. Outputs: the VGA signals.
module tb_board (
    input               clk_12m /*verilator public_flat_rd*/,
    input               clk_100k /*verilator public_flat_rd*/,
    input               clk_pix /*verilator public_flat_rd*/,
    input  [3:0]        key,
    input               pitch_mode,
    input signed [15:0] mic,
    output              next_sample,
    output              hsync, vsync, blank_n,
    output [7:0]        r, g, b,

    // read by the test bench, not driven
    output [10:0]       i2c_written,
    output              i2c_bad,
    output [8:0]        i2c_regs [0:15],
    output [7:0]        volume,
    output              volume_ready,
    output [6:0]        pitch,
    output              pitch_ready,
    output              run, jump,
    output [15:0]       run_speed, jump_height,
    output              in_menu, fail, clear, frame,
    output [15:0]       map_x,
    output signed [15:0] sprite_y
);
    wire scl, dat, bclk, lrck;
    tri1 sda;
    wire dac_lrck;
    codec_model codec (
        .mclk(clk_12m), .scl, .sda, .bclk, .lrck, .dat,
        .sample(mic), .next_sample,
        .written(i2c_written), .regs(i2c_regs), .bad_address(i2c_bad)
    );

    /* verilator lint_off PINMISSING */
    DE2_115 dut (
        .CLOCK_50(1'b0), .KEY(key), .SW({pitch_mode, 17'b0}),
        .I2C_SCLK(scl), .I2C_SDAT(sda),
        .AUD_BCLK(bclk), .AUD_ADCLRCK(lrck), .AUD_DACLRCK(dac_lrck), .AUD_ADCDAT(dat),
        .VGA_HS(hsync), .VGA_VS(vsync), .VGA_BLANK_N(blank_n),
        .VGA_R(r), .VGA_G(g), .VGA_B(b)
    );
    /* verilator lint_on PINMISSING */

    assign volume    = dut.o_avg_vol;
    assign volume_ready = dut.u_TopControl.av_new;
    assign pitch     = dut.o_pitch;
    assign pitch_ready = dut.u_TopControl.pitch_new;
    assign run       = dut.run;
    assign run_speed = dut.run_speed;
    assign jump      = dut.jump;
    assign jump_height = dut.jump_height;
    assign in_menu   = dut.u_TopStage.in_menu;
    assign fail      = dut.u_TopStage.fail && !in_menu;
    assign clear     = dut.u_TopStage.clear && !in_menu;
    assign frame     = dut.u_TopStage.frame;
    assign map_x     = 16'(dut.u_TopStage.u_game.map_x);
    assign sprite_y  = dut.u_TopStage.u_game.main_spry;
endmodule
