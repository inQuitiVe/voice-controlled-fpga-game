module sprite_position #(
    parameter SPR_WIDTH    = 19,   // width in pixels
    parameter SPR_HEIGHT   = 27,   // number of lines

    parameter POS_DIGIT    = 4 * 4,
    parameter MAP_W = 20,

    parameter CORDW        = 16,

    parameter H_RES        = 800,
    parameter V_RES        = 600
    ) (
        input  i_clk_pix,
        input  i_rst_n,
        input  [5:0] i_ctrl,
        input  i_frame,
        input  i_line,

        input  [4:0] i_scale_x,
        input  [4:0] i_scale_y,
        input  signed [POS_DIGIT-1:0] i_floor,
        input  signed [POS_DIGIT-1:0] i_ceil,
        input  [POS_DIGIT-1:0] i_blk_height,
        input  [POS_DIGIT-1:0] i_blk_left,
        input  [POS_DIGIT-1:0] i_blk_right,

        input  [POS_DIGIT-1:0] i_char_pos,
        input                       i_jump,
        input  [15:0]               i_jump_height, // sync wuth jump
        input                       i_run,
        input  [15:0]               i_run_speed,

        output logic o_face_left,
        output logic o_walking,
        output logic o_jumping,

        output logic        [MAP_W-1:0] o_map_x,
        output logic signed [CORDW-1:0] o_sprx,
        output logic signed [CORDW-1:0] o_spry
    );
    
    logic [CORDW-1:0] SPR_TRUE_WIDTH, SPR_TRUE_HEIGHT;
    assign SPR_TRUE_WIDTH = SPR_WIDTH * i_scale_x;
    assign SPR_TRUE_HEIGHT = SPR_HEIGHT * i_scale_y;

    // ANCHOR divide frame rate
    logic cnt_frame;
    always_ff @(posedge i_clk_pix) begin
        if (i_frame) begin
            cnt_frame <= cnt_frame + 1;
        end

        if (!i_rst_n) begin
            cnt_frame <= 0;
        end
    end


    // ANCHOR draw sprite at position
    logic signed [CORDW-1:0] sprx, spry;
    logic spr_face;

    assign o_sprx = sprx;
    assign o_spry = spry;
    assign o_face_left = spr_face;
    // ANCHOR sprite x movement FSM
    enum {
        IDLE_movement_x,       
        LEFT_movement_x,
        RIGHT_movement_x
    } state_movement_x, state_movement_x_next;

    always_ff @(posedge i_clk_pix) begin
        state_movement_x <= state_movement_x_next;
        if (i_frame) begin
            case (state_movement_x)
                LEFT_movement_x: begin
                    spr_face <= 1;
                end
                RIGHT_movement_x: begin
                    spr_face <= 0;
                end
            endcase
        end

        if (!i_rst_n) begin
            state_movement_x <= IDLE_movement_x;
            sprx <= i_char_pos;
            spr_face <= 0;
        end
    end

    logic move_ctrl_x;
    assign move_ctrl_x = i_run;
    always_comb begin
        casez (move_ctrl_x) // up before down, right before left
            1'b1: state_movement_x_next = RIGHT_movement_x;
            default: state_movement_x_next = IDLE_movement_x;
        endcase
    end

    always_ff @(posedge i_clk_pix) begin
        if (i_frame) begin
            o_map_x <=    (move_ctrl_x) ? ( ((spry <= $signed(V_RES-i_blk_height-SPR_TRUE_HEIGHT))||
                                    (i_char_pos + SPR_TRUE_WIDTH + o_map_x + i_run_speed <= i_blk_left)) ? o_map_x + i_run_speed :
                                    i_blk_left - i_char_pos - SPR_TRUE_WIDTH):
                        o_map_x;
        end

        if (!i_rst_n) begin
            o_map_x <= 0;
        end
    end

    // ANCHOR sprite y movement FSM
    // 2026: one decision per tick (every second frame). The 2022 version changed
    // state at every pixel clock, so a jump could start with the counters of
    // the previous one and take the character through the floor.
    enum {
        IDLE_movement_y,
        JUMP_movement_y,
        FALL_movement_y
    } state_movement_y;

    logic [15:0] cnt_jump, cnt_fall;
    logic [15:0] jump_height;
    logic signed [CORDW-1:0] spry_floor;
    assign spry_floor = V_RES - i_floor - SPR_TRUE_HEIGHT;

    logic rising;  // still on the way up in this tick
    assign rising = (state_movement_y == JUMP_movement_y) && (cnt_jump != jump_height) && (spry > i_ceil);

    always_ff @(posedge i_clk_pix) begin
        if (i_frame && cnt_frame) begin
            if (state_movement_y == IDLE_movement_y) begin
                cnt_jump    <= 1;
                cnt_fall    <= 0;
                jump_height <= i_jump_height;
                if (i_jump)                 state_movement_y <= JUMP_movement_y;
                else if (spry < spry_floor) state_movement_y <= FALL_movement_y;
            end else if (rising) begin
                spry     <= spry + (cnt_jump - jump_height);
                cnt_fall <= jump_height - cnt_jump;
                cnt_jump <= cnt_jump + 1;
            end else if ($signed(spry + cnt_fall) >= spry_floor) begin
                spry             <= spry_floor;
                state_movement_y <= IDLE_movement_y;
            end else begin
                spry             <= spry + cnt_fall;
                cnt_fall         <= cnt_fall + 1;
                state_movement_y <= FALL_movement_y;
            end
        end

        if (!i_rst_n) begin
            cnt_jump         <= 0;
            cnt_fall         <= 0;
            state_movement_y <= FALL_movement_y;
            spry             <= -10;
            jump_height      <= 0;
        end
    end

    assign o_walking = (state_movement_x != IDLE_movement_x);
    assign o_jumping = (state_movement_y != IDLE_movement_y);
    
endmodule
