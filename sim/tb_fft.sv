module tb_fft (
    input clk, rst_n, start,
    input  signed [15:0] x  [511:0],
    output signed [15:0] re [511:0],
    output signed [15:0] im [511:0],
    output done
);
    fft1024 dut (.clk, .rst(rst_n), .en(start), .TimeCoord(x), .valid(done), .FreqCoord(re), .IM(im));
endmodule
