// The parts of the WM8731 audio codec that the design uses: registers written
// over I2C, then a 32 kHz recording sent over I2S. The codec is the clock
// master, so nothing is sent until the registers ask for it.
module codec_model (
    input               mclk,          // 12 MHz
    input               scl,
    inout               sda,
    output              bclk,
    output logic        lrck,
    output logic        dat,
    input signed [15:0] sample,        // microphone
    output logic        next_sample,   // pulse: the sample was taken
    output logic [10:0] written,       // one bit per register 0 to 9, bit 10 = 15
    output logic [8:0]  regs [0:15],
    output logic        bad_address
);
    // I2C receiver
    logic scl_d, sda_d, ack, acked, active;
    logic [4:0]  count;
    logic [23:0] shift;
    assign sda = ack ? 1'b0 : 1'bz;
    wire sda_in = (sda !== 1'b0);

    initial begin
        {scl_d, sda_d} = 2'b11;
        {ack, acked, active} = 0;
        count = 0;
        shift = 0;
        written = 0;
        bad_address = 0;
        for (int i = 0; i < 16; i++) regs[i] = 0;
    end

    always_ff @(posedge mclk) begin
        scl_d <= scl;
        sda_d <= sda_in;
        if (scl && scl_d && sda_d && !sda_in) begin          // start
            active <= 1; count <= 0; ack <= 0;
        end else if (scl && scl_d && !sda_d && sda_in) begin // stop
            active <= 0;
        end else if (active && scl && !scl_d && !ack && count < 24) begin
            shift <= {shift[22:0], sda_in};
            count <= count + 1;
        end else if (active && !scl && scl_d) begin
            ack <= !ack && (count == 8 || count == 16 || count == 24) && !acked;
            acked <= ack || (acked && count[2:0] == 0);
            // Taken at the last acknowledge. The initializer goes on with a new
            // start, without a stop, whenever the last data bit is 1.
            if (ack && count == 24) begin
                if (shift[23:16] != 8'h34) bad_address <= 1;
                regs[shift[12:9]] <= shift[8:0];
                written[shift[12:9] == 15 ? 10 : shift[12:9]] <= 1;
            end
        end
        if (count[2:0] != 0) acked <= 0;
    end

    // I2S transmitter: 16 bits, most significant bit one clock after LRCK moves
    wire running = regs[7][6] && regs[9][0];
    assign bclk = mclk && running;
    logic [8:0]  slot;
    logic [15:0] out;
    initial begin slot = 0; out = 0; lrck = 0; dat = 0; next_sample = 0; end
    always_ff @(negedge mclk) if (running) begin
        slot <= (slot == 374) ? 0 : slot + 1;                // 12 MHz / 32 kHz
        next_sample <= (slot == 0);
        if (slot == 0)   begin lrck <= 1; out <= sample; end
        if (slot == 187) begin lrck <= 0; out <= sample; end
        if (slot != 0 && slot != 187) begin dat <= out[15]; out <= {out[14:0], 1'b0}; end
    end
endmodule
