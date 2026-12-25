// The game without the screen: the bench gives the frame signal itself, so a
// whole game takes a second instead of minutes.
module tb_game (
    input               clk, rst_n, frame, run, jump,
    input  [15:0]       run_speed, jump_height,
    output              ready, fail, clear,
    output [4:0]        block_index,
    output [15:0]       map_x,
    output signed [15:0] sprite_y,
    output [1:0]        y_state
);
    /* verilator lint_off PINMISSING */
    main_game dut (
        .i_clk_pix(clk), .i_rst_n(rst_n), .i_frame(frame), .i_line(1'b0),
        .i_sx(16'd0), .i_sy(16'd0), .i_start(1'b1), .i_key(3'b0), .i_sw(18'b0),
        .i_jump(jump), .i_jump_height(jump_height), .i_run(run), .i_run_speed(run_speed),
        .i_menu_processing(1'b0),
        .o_ready(ready), .o_fail(fail), .o_clear(clear), .o_check_addr(block_index)
    );
    /* verilator lint_on PINMISSING */
    assign map_x    = 16'(dut.map_x);
    assign sprite_y = dut.main_spry;
    assign y_state  = 2'(dut.sprite_position_main.state_movement_y);
endmodule
