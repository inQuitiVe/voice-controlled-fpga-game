module tb_pitch (
    input               clk, rst_n, valid,
    input signed [15:0] sample,
    output              done,
    output [6:0]        bin,
    // read by the test bench
    output              fft_done,
    input  [7:0]        address,
    output signed [17:0] re, im
);
    pitch dut (.i_clk(clk), .i_rst_n(rst_n), .i_valid(valid), .i_data(sample), .o_valid(done), .o_bin(bin));
    assign fft_done = dut.state == 3;
    assign {re, im} = dut.memory[address];
endmodule
