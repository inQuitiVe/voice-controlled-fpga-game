// Simulation model: the clocks come from the C++ side, see Clocks in board.h
module Altpll (
    input  clk_clk,
    input  reset_reset_n,
    output altpll_0_c0_clk,
    output altpll_0_c1_clk,
    output altpll_0_c2_clk
);
    assign altpll_0_c0_clk = tb_board.clk_12m;
    assign altpll_0_c1_clk = tb_board.clk_100k;
    assign altpll_0_c2_clk = tb_board.clk_pix;
endmodule
