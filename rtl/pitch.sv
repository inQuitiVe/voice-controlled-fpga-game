// Pitch of the voice, once per 2048 samples (64 ms), written in 2026.
//
// 1. A low-pass filter keeps one value for eight samples, so the FFT sees 256
//    values at 4 kHz.
// 2. A 256-point FFT runs in place, one butterfly at a time, with one
//    multiplier. Every stage divides by two, so no value can overflow.
// 3. The spectrum is read twice. The first pass finds the strongest bin and
//    the total power, the second the lowest peak that is not much weaker than
//    the strongest. In a voice this is the pitch, and not one of its overtones.
//
// One bin is 4000 Hz / 256 = 15.625 Hz. Bin 0 means that there is no pitch.
module pitch #(
    parameter TWIDDLE_FILE = "twiddle.mem",
    parameter FIRST_BIN    = 6        // 93.75 Hz, below is hum of the power line
) (
    input                    i_clk,
    input                    i_rst_n,
    input                    i_valid,
    input  signed [15:0]     i_data,
    output logic             o_valid,  // pulse: o_bin is new
    output logic [6:0]       o_bin
);

    // One value for eight samples. The filter is the sum of eight samples,
    // applied five times (a CIC filter), so it needs only additions. The
    // numbers wrap around, which cancels out in the differences.
    logic [10:0]        cnt_sample;
    wire  [7:0]         n = cnt_sample[10:3];
    logic signed [30:0] sum1, sum2, sum3, sum4, sum5;
    wire  signed [30:0] sum1_next = sum1 + i_data;
    wire  signed [30:0] sum2_next = sum2 + sum1_next;
    wire  signed [30:0] sum3_next = sum3 + sum2_next;
    wire  signed [30:0] sum4_next = sum4 + sum3_next;
    wire  signed [30:0] sum5_next = sum5 + sum4_next;
    logic signed [30:0] last1, last2, last3, last4, last5;
    wire  signed [30:0] diff1 = sum5_next - last1;
    wire  signed [30:0] diff2 = diff1 - last2;
    wire  signed [30:0] diff3 = diff2 - last3;
    wire  signed [30:0] diff4 = diff3 - last4;
    wire  signed [30:0] diff5 = diff4 - last5;
    logic signed [16:0] samples [0:255];
    logic               start;
    always_ff @(posedge i_clk or negedge i_rst_n) begin
        if (!i_rst_n) begin
            cnt_sample <= 0;
            start      <= 0;
            {sum1, sum2, sum3, sum4, sum5}      <= 0;
            {last1, last2, last3, last4, last5} <= 0;
        end else begin
            start <= i_valid && (&cnt_sample);
            if (i_valid) begin
                cnt_sample <= cnt_sample + 1;
                sum1 <= sum1_next;
                sum2 <= sum2_next;
                sum3 <= sum3_next;
                sum4 <= sum4_next;
                sum5 <= sum5_next;
                if (&cnt_sample[2:0]) begin
                    last1 <= sum5_next;
                    last2 <= diff1;
                    last3 <= diff2;
                    last4 <= diff3;
                    last5 <= diff4;
                end
            end
        end
    end
    always_ff @(posedge i_clk)      // the address is n with its bits reversed
        if (i_valid && (&cnt_sample[2:0]))
            samples[{n[0], n[1], n[2], n[3], n[4], n[5], n[6], n[7]}] <= diff5[30:14];

    // Control
    localparam IDLE = 3'd0, COPY = 3'd1, FFT = 3'd2, FIND_MAX = 3'd3, FIND_PITCH = 3'd4;
    logic [2:0] state;
    logic [3:0] step;
    logic [2:0] stage;
    logic [8:0] index;     // sample, butterfly or bin

    // Working memory, real and imaginary part
    logic [35:0] memory [0:255];
    logic [35:0] read;
    logic [35:0] write;
    logic [7:0]  address;
    logic        write_enable;
    always_ff @(posedge i_clk) begin
        if (write_enable) memory[address] <= write;
        read <= memory[address];
    end
    logic signed [16:0] sample;
    always_ff @(posedge i_clk) sample <= samples[index[7:0]];

    logic [35:0] twiddles [0:127];
    logic [35:0] twiddle;
    initial $readmemh(TWIDDLE_FILE, twiddles);

    // Addresses of butterfly `index` in this stage
    wire [7:0] half = 8'd1 << stage;
    wire [7:0] low  = index[7:0] & (half - 8'd1);
    wire [7:0] p    = ((index[7:0] & ~(half - 8'd1)) << 1) | low;
    wire [7:0] q    = p | half;
    wire [7:0] k    = low << (3'd7 - stage);
    always_ff @(posedge i_clk) twiddle <= twiddles[k[6:0]];

    // The multiplier
    logic signed [17:0] a, b;
    logic signed [36:0] acc;
    wire  signed [35:0] product = a * b;

    // Butterfly: p' = (p + w q) / 2, q' = (p - w q) / 2
    logic signed [17:0] p_re, p_im, q_re, q_im, t_re, t_im;
    wire  signed [17:0] w_re = twiddle[35:18];
    wire  signed [17:0] w_im = twiddle[17:0];
    wire  signed [36:0] acc_round = acc + 37'sd32768;
    wire  signed [18:0] sum_re  = p_re + t_re + 19'sd1, sum_im  = p_im + t_im + 19'sd1;
    wire  signed [18:0] diff_re = p_re - t_re + 19'sd1, diff_im = p_im - t_im + 19'sd1;

    // Hann window, applied to the spectrum: y[k] = (2 x[k] - x[k-1] - x[k+1]) / 2
    logic signed [17:0] x0_re, x0_im, x1_re, x1_im;   // x[k-1], x[k]
    wire  signed [17:0] r_re = read[35:18];           // x[k+1]
    wire  signed [17:0] r_im = read[17:0];
    wire  signed [19:0] h_re = (20'(x1_re) <<< 1) - 20'(x0_re) - 20'(r_re);
    wire  signed [19:0] h_im = (20'(x1_im) <<< 1) - 20'(x0_im) - 20'(r_im);
    logic signed [17:0] y_im;

    logic [36:0] power, previous, highest;
    logic [37:0] highest_pair;
    wire  [37:0] pair = {1'b0, power} + {1'b0, previous};
    logic [43:0] total;
    logic        rising;
    // A peak must have 1/64 of the power of the strongest bin.
    wire peak = rising && power < previous && {previous, 6'b0} >= highest;
    // The strongest two neighbors must have 1/4 of all power, which noise does not
    // reach, and the strongest bin must belong to an amplitude of 32 or more. The filter brings every tone
    // that would appear at a wrong pitch below 687 Hz under this limit.
    wire tonal = {4'b0, highest_pair, 2'b0} >= total && highest[36:10] != 0;

    always_comb begin
        address      = index[7:0];
        write        = {18'(sample), 18'd0};
        write_enable = 0;
        case (state)
            COPY: write_enable = (step == 1);
            FFT: begin
                address = (step == 0 || step == 7) ? p : q;
                write_enable = (step == 7 || step == 8);
                write = (step == 7) ? {sum_re[18:1], sum_im[18:1]} : {diff_re[18:1], diff_im[18:1]};
            end
            default: ;
        endcase
    end

    always_ff @(posedge i_clk or negedge i_rst_n) begin
        if (!i_rst_n) begin
            state   <= IDLE;
            step    <= 0;
            stage   <= 0;
            index   <= 0;
            o_valid <= 0;
            o_bin   <= 0;
        end else begin
            o_valid <= 0;
            case (state)
                IDLE: begin
                    step  <= 0;
                    stage <= 0;
                    index <= 0;
                    if (start) state <= COPY;
                end
                COPY: begin
                    step <= (step == 1) ? 0 : 1;
                    if (step == 1) begin
                        index <= (index == 255) ? 0 : index + 1;
                        if (index == 255) state <= FFT;
                    end
                end
                FFT: begin
                    step <= step + 1;
                    case (step)
                        1: {p_re, p_im} <= read;
                        2: begin
                            {q_re, q_im} <= read;
                            a <= read[35:18]; b <= w_re;
                        end
                        3: begin acc <= product;        a <= q_im; b <= w_im; end
                        4: begin acc <= acc - product;  a <= q_re; b <= w_im; end
                        5: begin t_re <= acc_round[33:16]; acc <= product; a <= q_im; b <= w_re; end
                        6: begin t_im <= 18'((acc_round + product) >>> 16); end
                        8: begin
                            step  <= 0;
                            index <= (index == 127) ? 0 : index + 1;
                            if (index == 127) begin
                                stage <= stage + 1;
                                if (stage == 7) begin
                                    state <= FIND_MAX;
                                    index <= FIRST_BIN - 2;
                                end
                            end
                        end
                        default: ;
                    endcase
                end
                // step 1: `read` is bin `index`, so the power belongs to index - 1
                FIND_MAX, FIND_PITCH: begin
                    step <= step + 1;
                    case (step)
                        1: begin
                            a <= h_re[18:1]; b <= h_re[18:1];
                            y_im <= h_im[18:1];
                            {x0_re, x0_im} <= {x1_re, x1_im};
                            {x1_re, x1_im} <= read;
                        end
                        2: begin acc <= product; a <= y_im; b <= y_im; end
                        3: power <= acc + product;
                        4: begin
                            step  <= 0;
                            index <= index + 1;
                            previous <= power;
                            rising   <= (index > FIRST_BIN) && (power > previous || (rising && power == previous));
                            if (index == FIRST_BIN - 2 && state == FIND_MAX) begin
                                highest <= 0;
                                highest_pair <= 0;
                                total   <= 0;
                            end else if (index > FIRST_BIN) begin
                                if (state == FIND_MAX) begin
                                    total <= total + power;
                                    if (power > highest) highest <= power;
                                    if (pair > highest_pair) highest_pair <= pair;
                                end else if (peak) begin
                                    o_bin   <= tonal ? 7'(index - 2) : 0;
                                    o_valid <= 1;
                                    state   <= IDLE;
                                end
                            end
                            if (index == 128) begin
                                index <= FIRST_BIN - 2;
                                if (state == FIND_MAX) state <= FIND_PITCH;
                                else begin
                                    if (!peak) o_bin <= 0;
                                    o_valid <= 1;
                                    state   <= IDLE;
                                end
                            end
                        end
                        default: ;
                    endcase
                end
                default: state <= IDLE;
            endcase
        end
    end

endmodule
