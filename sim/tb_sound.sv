// The sound side of the design with the model of the audio codec
module tb_sound (
    input               clk_12m /*verilator public_flat_rd*/,
    input               clk_100k /*verilator public_flat_rd*/,
    input               rst_n, pitch_mode,
    input signed [15:0] mic,
    output              next_sample,
    output [7:0]        volume,
    output              volume_ready,
    output [6:0]        pitch,
    output              pitch_ready,
    output              run, jump,
    output [15:0]       run_speed, jump_height
);
    wire scl, dat, bclk, lrck;
    tri1 sda;
    wire dac_lrck;

    codec_model codec (
        .mclk(clk_12m), .scl, .sda, .bclk, .lrck, .dat,
        .sample(mic), .next_sample, .written(), .regs(), .bad_address()
    );
    TopControl dut (
        .i_rst_n(rst_n), .i_pitch_mode(pitch_mode), .i_clk(clk_12m), .i_clk_100k(clk_100k),
        .o_I2C_SCLK(scl), .io_I2C_SDAT(sda),
        .i_AUD_ADCDAT(dat), .i_AUD_ADCLRCK(lrck), .i_AUD_BCLK(bclk), .i_AUD_DACLRCK(dac_lrck),
        .o_state(), .o_avg_vol(volume), .o_pitch(pitch), .o_jump(jump), .o_jump_height(jump_height),
        .o_run(run), .o_run_speed(run_speed), .i2c_finish()
    );
    assign volume_ready = dut.av_new;
    assign pitch_ready  = dut.pitch_new;
endmodule
