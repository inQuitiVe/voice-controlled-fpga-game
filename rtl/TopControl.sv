module TopControl (
    input       i_rst_n,
    input       i_pitch_mode, // 0: loudness makes the character jump, 1: pitch does
	input       i_clk,
    
	 // I2C
	input  i_clk_100k,
	output o_I2C_SCLK,
	inout  io_I2C_SDAT,

    input  i_AUD_ADCDAT,
	inout  i_AUD_ADCLRCK,
	inout  i_AUD_BCLK,
	inout  i_AUD_DACLRCK,

    output      [4:0] o_state,
    output      [7:0] o_avg_vol,
    output      [6:0] o_pitch,  // in steps of 15.625 Hz, 0 without a pitch
	 output       o_jump,
    output       [15:0] o_jump_height, // sync wuth jump
    output       o_run,
    output       [15:0] o_run_speed,
	 output 		 i2c_finish
    );
	parameter S_IDLE       = 3'd0;
    parameter S_I2C        = 3'd1;
    parameter S_I2C_FIN    = 3'd2;
    parameter S_RECD       = 3'd3;


    logic [2:0]  state_r   , state_w ;
    logic [7:0]  avg_volumn_r , avg_volumn_w , avg_volumn;
    logic signed [15:0] rec_data;
    logic d_valid , av_valid;
    logic [7:0] volumn_hold;
    logic [6:0] pitch_bin, pitch_r, pitch_w;
    logic pitch_valid;
    logic pitch_mode, av_new, pitch_new;
    logic i2c_oen, i2c_sdat, i2c_finished;
    logic i2c_start_w		, i2c_start_r;
    logic recorder_start_w	, recorder_start_r;
    logic recorder_stop_w	, recorder_stop_r;
    assign io_I2C_SDAT = (i2c_oen) ? i2c_sdat : 1'bz;
    assign o_state = state_r;
    assign o_avg_vol = avg_volumn_r;
	 assign o_run = (avg_volumn_r >= 8'd30) ? 1'b1 : 1'b0;
	 assign o_run_speed = (avg_volumn_r >= 8'd60) ? 16'd4 :
								 (avg_volumn_r >= 8'd45) ? 16'd3 : 16'd2;
	assign i2c_finish = i2c_finished;

	// 2026: the rule for jumping was not in the files of 2022. A loud sound
	// makes the character jump, a louder one makes it jump higher.
	//
	// In the pitch mode a high voice makes the character jump, and the pitch
	// sets the speed at which it leaves the ground: 20 at 312 Hz, one more
	// for every 62.5 Hz, up to 26 at 687 Hz.
	localparam JUMP_PITCH = 7'd20;
	wire [6:0] pitch_steps = (pitch_r - JUMP_PITCH) >> 2;
	assign o_pitch = pitch_r;
	assign o_jump = pitch_mode ? (o_run && pitch_r >= JUMP_PITCH) : (avg_volumn_r >= 8'd70);
	assign o_jump_height = pitch_mode ? ((pitch_r < JUMP_PITCH) ? 16'd20 :
	                                       (pitch_steps >= 7'd6)  ? 16'd26 : 16'd20 + pitch_steps) :
	                       (avg_volumn_r >= 8'd90) ? 16'd26 :
	                       (avg_volumn_r >= 8'd80) ? 16'd23 : 16'd20;

    I2cInitializer init0(
	.i_rst_n(i_rst_n),
	.i_clk(i_clk_100k),
	.i_start(i2c_start_r),
	.o_finished(i2c_finished),
	.o_sclk(o_I2C_SCLK),             // 1'b
	.o_sdat(i2c_sdat),           
	.o_oen(i2c_oen)
    );
    AudRecorder u_AudRecorder(
    .i_rst_n ( i_rst_n ),
    .i_clk   ( i_AUD_BCLK   ),
    .i_lrc   ( i_AUD_ADCLRCK ),
    .i_start ( recorder_start_r ),
    .i_stop  ( recorder_stop_r  ),
    .i_data  ( i_AUD_ADCDAT ),
    .o_data  ( rec_data  ),
    .o_valid  ( d_valid  )
    );
    average2048 u_average2048(
    .i_clk    ( i_AUD_BCLK    ),
    .i_rst_n  ( i_rst_n  ),
    .in_valid ( d_valid ),
    .in_data  ( rec_data  ),
    .o_valid  ( av_valid  ),
    .avg_volumn  ( avg_volumn  )
    );
    pitch u_pitch(
    .i_clk    ( i_AUD_BCLK    ),
    .i_rst_n  ( i_rst_n  ),
    .i_valid  ( d_valid ),
    .i_data   ( rec_data  ),
    .o_valid  ( pitch_valid  ),
    .o_bin    ( pitch_bin  )
    );
    // The pitch is ready 1 ms after the loudness of the same samples. In the
    // pitch mode the loudness waits for it, so both change together.
    always_ff @(posedge i_AUD_BCLK or negedge i_rst_n)
        if (!i_rst_n) volumn_hold <= 8'd0;
        else if (av_valid) volumn_hold <= avg_volumn;

    // From the clock of the codec to i_clk. A flag that changes its value for
    // each result cannot be missed or seen twice. The results stay for 64 ms.
    logic av_flag, pitch_flag;
    always_ff @(posedge i_AUD_BCLK or negedge i_rst_n)
        if (!i_rst_n) {av_flag, pitch_flag} <= 2'b00;
        else          {av_flag, pitch_flag} <= {av_flag ^ av_valid, pitch_flag ^ pitch_valid};
    logic [2:0] av_sync, pitch_sync;
    logic       mode_sync;
    always_ff @(posedge i_clk or negedge i_rst_n)
        if (!i_rst_n) {av_sync, pitch_sync, mode_sync, pitch_mode} <= 8'd0;
        else begin
            av_sync    <= {av_sync[1:0], av_flag};
            pitch_sync <= {pitch_sync[1:0], pitch_flag};
            {pitch_mode, mode_sync} <= {mode_sync, i_pitch_mode};
        end
    assign av_new    = av_sync[2] ^ av_sync[1];
    assign pitch_new = pitch_sync[2] ^ pitch_sync[1];

    always_comb begin
        state_w          = state_r;
        i2c_start_w      = i2c_start_r;    
        recorder_start_w = recorder_start_r;
        recorder_stop_w  = recorder_stop_r;
        avg_volumn_w        = avg_volumn_r;
        pitch_w             = pitch_r;
        case (state_r)
            S_IDLE: begin
                i2c_start_w = 1'b1;
                state_w = S_I2C;
            end
            S_I2C: begin
                if (i2c_finished == 1'b1) begin
                    state_w = S_I2C_FIN;
                    i2c_start_w = 1'b0;
                end
            end
            S_I2C_FIN: begin
                state_w = S_RECD;
                recorder_start_w = 1'b1;
                recorder_stop_w = 1'b0;
            end
            S_RECD: begin
                if (av_new && !pitch_mode) avg_volumn_w = volumn_hold ;
                if (pitch_new) begin
                    pitch_w = pitch_bin;
                    if (pitch_mode) avg_volumn_w = volumn_hold;
                end
            end
        endcase
    end
	always_ff @(posedge i_clk or negedge i_rst_n) begin
	if (!i_rst_n) begin
		state_r <= S_IDLE;
		i2c_start_r <= 1'b0;	//must be 0
		recorder_start_r <= 1'b0;
		recorder_stop_r <= 1'b0;
        avg_volumn_r    <= 8'd0;
        pitch_r         <= 7'd0;
	end
	else begin
		state_r <= state_w;
		i2c_start_r <= i2c_start_w;
		recorder_start_r <= recorder_start_w;
		recorder_stop_r <= recorder_stop_w;
        avg_volumn_r    <= avg_volumn_w;
        pitch_r         <= pitch_w;
	end
end
endmodule
