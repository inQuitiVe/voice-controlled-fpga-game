// Display timing, menu, game and the choice between their pictures.
// Written in 2026 from the block diagram in docs/report-2022.pdf, because the
// 2022 file is lost.
module TopStage (
    input               i_clk_pix,
    input               i_rst_n,

    input  [2:0]        i_key,
    input  [17:0]       i_sw,
    input               i_jump,
    input  [15:0]       i_jump_height,
    input               i_run,
    input  [15:0]       i_run_speed,

    output logic [4:0]  o_block,
    output logic        vga_hsync,
    output logic        vga_vsync,
    output logic        vga_blank_n,
    output logic        vga_sync_n,
    output logic [7:0]  vga_r,
    output logic [7:0]  vga_g,
    output logic [7:0]  vga_b
);

    // VESA 800x600 at 60 Hz, 40 MHz pixel clock
    localparam CORDW = 16;
    logic signed [CORDW-1:0] sx, sy;
    logic hsync, vsync, de, frame, line;
    display_signal #(
        .CORDW(CORDW), .H_RES(800), .V_RES(600),
        .H_FP(40), .H_SYNC(128), .H_BP(88),
        .V_FP(1),  .V_SYNC(4),   .V_BP(23),
        .H_POL(1), .V_POL(1)
    ) display (
        .clk_pix(i_clk_pix), .rst_n(i_rst_n),
        .hsync, .vsync, .de, .frame, .line, .sx, .sy
    );

    logic start, ready, fail, clear;
    logic in_menu;
    logic [7:0] menu_r, menu_g, menu_b, game_r, game_g, game_b;

    menu u_menu (
        .i_clk_pix, .i_rst_n,
        .i_frame(frame), .i_line(line), .i_sx(sx), .i_sy(sy),
        .i_key, .i_sw, .i_run, .i_run_speed,
        .i_main_ready(ready),
        .i_return_menu(fail || clear),
        .o_main_start(start),
        .o_drawing(),
        .o_processing(in_menu),
        .o_red(menu_r), .o_green(menu_g), .o_blue(menu_b)
    );

    main_game u_game (
        .i_clk_pix, .i_rst_n,
        .i_frame(frame), .i_line(line), .i_sx(sx), .i_sy(sy),
        .i_start(start),
        .i_key, .i_sw,
        .i_jump, .i_jump_height, .i_run, .i_run_speed,
        .i_menu_processing(in_menu),
        .o_ready(ready),
        .o_processing(),
        .o_clear(clear),
        .o_fail(fail),
        .o_check_addr(o_block),
        .o_drawing(),
        .o_red(game_r), .o_green(game_g), .o_blue(game_b)
    );

    always_ff @(posedge i_clk_pix) begin
        vga_hsync   <= hsync;
        vga_vsync   <= vsync;
        vga_blank_n <= de;
        vga_sync_n  <= 1'b1;
        {vga_r, vga_g, vga_b} <= !de     ? 24'h0 :
                                 in_menu ? {menu_r, menu_g, menu_b} :
                                           {game_r, game_g, game_b};
    end

endmodule
