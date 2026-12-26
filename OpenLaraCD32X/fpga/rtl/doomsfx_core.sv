// doomsfx_core.sv - DOOM CD32X's sound-effects core (fpga/doomsfx): six voices from the second PSRAM, a one-pole
// low-pass each, left / right volume, a reverb line in block RAM; 16-bit stereo, a sample per `tick` (44,100 Hz).
// The definition is model/doomsfx.c: every sample the same, word for word (sim/). Commands are console READS of
// cart 0x3FFC00 + 2b (the byte b); 0x3FFE00 + 2k reads status word k (doomsfx.h).
//
// Kit 5: the music as a stream of any length through the cart's SRAM chip (doomsfx.h "the stream").
//
// MIT licence. DOOM CD32X, 2026.

module doomsfx_core(
    input             clk,
    input             rst,
    input             tick,          // one clock a sample (krikzz's dac_controller next_sample)
    // the console's bus
    input      [23:0] addr,
    input             ce_lo_n,
    input             oe_n,
    output            area_rd,       // the console reads the status words: answer with q
    output reg [15:0] q,
    // the second PSRAM (byte address in the chip; cart 0x800000 = 0)
    output reg [22:0] r_addr,
    output reg        r_oe,
    input      [15:0] rom1_do,
    // the SRAM chip (kit 5: the music's stream; word address) and "the MCU has it" (its copy of the next piece)
    output reg [17:0] s_addr,
    output reg        s_oe,
    input      [15:0] sram_do,
    input             s_busy,
    // the sound
    output reg signed [15:0] snd_l,
    output reg signed [15:0] snd_r
);
    localparam [15:0] KIT = 16'h0007;     // kit 3: the music voice; kit 4: stereo files, and from the chip's start; kit 5: the stream;
                                          // kit 6: a 44,100 Hz file (a frame every sample), status word 9;
                                          // kit 7: 8-bit codes (word 1 bit 2), the queue 256 words, 4 a sample
    localparam NV = 6;

//************************************************************************************* the console's reads
    wire win     = !ce_lo_n & addr[21:10] == 12'hFFF;       // 0x3FFC00-0x3FFFFF
    wire win_rd  = win & !oe_n;
    assign area_rd = win_rd & addr[9];
    reg [3:0] cst;
    wire cmd_edge = cst[2:0] == 3'b011;
    always @(posedge clk) cst <= {cst[2:0], win_rd & !addr[9]};

//************************************************************************************* the status
    reg  [15:0] n_cmds, n_bad, n_ticks, count;
    reg  [7:0]  lastop;
    reg  [NV-1:0] v_on, v_look;
    always @(posedge clk)
        case (addr[4:1])
        4'd0: q <= 16'h5346;
        4'd1: q <= KIT;
        4'd2: q <= {7'd0, m_on | m_start | m_sact, 2'd0, v_on | v_look};
        4'd3: q <= n_cmds;
        4'd4: q <= n_bad;
        4'd5: q <= n_ticks;
        4'd6: q <= {8'd0, lastop};
        4'd7: q <= count;
        4'd8: q <= m_rp[17:2];          // kit 5: the stream's place in the ring
        4'd9: q <= m_held;              // kit 6: the samples held for an empty queue, this track
        default: q <= 16'hA55A;
        endcase

//************************************************************************************* the parser -> a 4-deep queue
    reg [7:0]  p_op;
    reg [2:0]  p_need, p_got;
    reg [6:0]  p_a [0:6];
    reg [62:0] fifo [0:3];              // op (8) + 7 x 7 bits = 57; kept 63
    reg [1:0]  f_wr, f_rd;
    reg [2:0]  f_n;
    wire [7:0] b = addr[8:1];
    function [2:0] nargs(input [7:0] op);
        case (op[7:4])
        4'h8: nargs = 3'd7;
        4'h9: nargs = 3'd6;
        4'hB: nargs = 3'd2;
        4'hD: nargs = 3'd2;
        4'hF: nargs = 3'd1;
        default: nargs = 3'd0;
        endcase
    endfunction
    wire op_ok = b[7:4] >= 4'h8;          // 8-F: all commands (kit 3: D music, E music off, F music volume)
    reg        push;
    reg [62:0] push_w;
    wire       pop;
    reg n_bad_inc;                      // (from the sequencer: a voice number of 6-15 in a command)
    always @(posedge clk)
    if (rst) begin
        p_need <= 0; p_got <= 0; n_bad <= 0; push <= 0;
    end else begin : parse
        reg [1:0] inc;
        inc = {1'b0, n_bad_inc};
        push <= 1'b0;
        if (cmd_edge) begin
            if (b[7]) begin
                if (p_need != 0) inc = inc + 1'd1;
                p_need <= 0;
                if (!op_ok) inc = inc + 1'd1;
                else begin
                    p_op <= b; p_got <= 0;
                    if (nargs(b) == 0) begin push <= 1'b1; push_w <= {b, 55'd0}; end
                    else p_need <= nargs(b);
                end
            end else if (p_need == 0) inc = inc + 1'd1;
            else begin
                p_a[p_got] <= b[6:0];
                p_got <= p_got + 1'd1;
                if (p_got + 1'd1 == p_need) begin
                    p_need <= 0; push <= 1'b1;
                    push_w <= {p_op,
                               p_got == 3'd0 ? b[6:0] : p_a[0],
                               p_got == 3'd1 ? b[6:0] : p_a[1],
                               p_got == 3'd2 ? b[6:0] : p_a[2],
                               p_got == 3'd3 ? b[6:0] : p_a[3],
                               p_got == 3'd4 ? b[6:0] : p_a[4],
                               p_got == 3'd5 ? b[6:0] : p_a[5],
                               p_got == 3'd6 ? b[6:0] : p_a[6], 6'd0};
                end
            end
        end
        n_bad <= n_bad + inc;
    end
    always @(posedge clk)
    if (rst) begin f_wr <= 0; f_rd <= 0; f_n <= 0; end
    else begin
        if (push && f_n != 3'd4) begin fifo[f_wr] <= push_w; f_wr <= f_wr + 1'd1; end
        if (pop) f_rd <= f_rd + 1'd1;
        f_n <= f_n + (push && f_n != 3'd4) - pop;
    end

//************************************************************************************* the voices
    reg [6:0]  v_id [0:NV-1], v_vl [0:NV-1], v_vr [0:NV-1], v_mu [0:NV-1], v_se [0:NV-1];
    reg [13:0] v_pi [0:NV-1];
    reg [31:0] v_start [0:NV-1], v_len [0:NV-1], v_pos [0:NV-1];
    reg signed [17:0] v_y [0:NV-1];
    reg [6:0]  room, mix;
    reg [13:0] dl1, dl2;
    // the music (kit 3, doomsfx.c music())
    reg        m_on, m_start, m_loop, m_phase;
    reg [6:0]  m_vol;
    reg [6:0]  m_idx;
    reg signed [16:0] m_pred, m_prev2;
    reg [31:0] m_pos, m_len;
    reg signed [16:0] m_out;
    reg [3:0]  m_nib;
    reg [14:0] m_stp;
    // kit 4: a stereo file (its header's word 1 bit 0) - the right side's own decoder; m_low: the file at the chip's start
    reg        m_st, m_low, m_hi;       // (m_hi, kit 6: the header's word 1 bit 1 - 44,100 Hz, a frame every sample)
    reg [6:0]  m_idxr;
    reg signed [16:0] m_predr, m_prev2r, m_outr;
    reg [3:0]  m_nibr;
    reg [14:0] m_stpr;
    wire [31:0] m_base = m_low ? 32'h000000 : 32'h100000;
    // kit 5: the stream (doomsfx.h) - the ring's words through a queue in block RAM
    reg        m_stream, m_sact;
    reg [2:0]  m_hc;
    reg [15:0] m_cw, m_magic, m_lenhi;
    reg [17:0] m_rp;
    reg [15:0] m_held;
    // (registers: the chip's block RAM is the reverb line's and krikzz's.  Kit 7: 256 words as two halves of 128, each
    // read into a register and the half chosen a clock later - mf_q is the word at mf_r two clocks after mf_r or the
    // word changed; the sequencer reads it later than that)
    (* ramstyle = "logic" *) reg [15:0] mfifo_a [0:127];
    (* ramstyle = "logic" *) reg [15:0] mfifo_b [0:127];
    reg [7:0]  mf_r, mf_w;
    reg [8:0]  mf_n;
    reg [15:0] mf_q, mf_qa, mf_qb, mf_d;
    reg        mf_we, mf_sel;
    always @(posedge clk) begin
        if (mf_we & !mf_w[7]) mfifo_a[mf_w[6:0]] <= mf_d;
        if (mf_we &  mf_w[7]) mfifo_b[mf_w[6:0]] <= mf_d;
        mf_qa <= mfifo_a[mf_r[6:0]];
        mf_qb <= mfifo_b[mf_r[6:0]];
        mf_sel <= mf_r[7];
        mf_q <= mf_sel ? mf_qb : mf_qa;
    end
    reg [2:0]  pfc;                     // kit 7: the ring's words fetched in this sample (4 at most)
    // kit 7: 8-bit codes (doomsfx.h SFX_MUSIC_8BIT)
    reg        m_w8;
    reg [7:0]  m_c8, m_c8r;
    reg [14:0] m_mul, m_mulr;           // 2 val + 1
    reg [29:0] e8p, e8pr;
    function [14:0] a8_mul(input [6:0] m);
        reg [13:0] val;
        begin
            if (!m[6]) val = {8'd0, m[5:0]};
            else val = {10'd0, 1'b1, m[2:0]} << ({1'b0, m[5:3]} + 4'd3);
            a8_mul = {val, 1'b1};
        end
    endfunction
    // {the new index, the new predictor}
    function [23:0] a8_apply(input sgn, input [2:0] bk, input [29:0] prod, input signed [16:0] pred, input [6:0] idx);
        reg [25:0] qq;
        reg signed [19:0] dlt, np;
        reg signed [8:0] ni;
        begin
            qq = prod[29:4];
            if (qq > 26'd65535) qq = 26'd65535;
            dlt = $signed({4'd0, qq[15:0]});
            np = sgn ? $signed({{3{pred[16]}}, pred}) - dlt : $signed({{3{pred[16]}}, pred}) + dlt;
            if (np > 32767) np = 32767;
            if (np < -32768) np = -32768;
            case (bk)
            3'd0: ni = $signed({2'b0, idx}) - 1; 3'd1: ni = $signed({2'b0, idx});
            3'd2: ni = $signed({2'b0, idx}) + 1; 3'd3: ni = $signed({2'b0, idx}) + 3;
            3'd4: ni = $signed({2'b0, idx}) + 6; 3'd5: ni = $signed({2'b0, idx}) + 9;
            3'd6: ni = $signed({2'b0, idx}) + 11; default: ni = $signed({2'b0, idx}) + 12;
            endcase
            if (ni < 0) ni = 0;
            if (ni > 88) ni = 88;
            a8_apply = {ni[6:0], np[16:0]};
        end
    endfunction
    reg [1:0]  bsy;                     // s_busy into this clock
    always @(posedge clk) bsy <= {bsy[0], s_busy};
    reg        pbad;
    reg [2:0]  pcnt;
    wire       m_needw = m_w8 ? (m_st | !m_pos[0]) : (m_st ? !m_pos[0] : m_pos[1:0] == 2'd0);
    // one IMA nibble: {the new index, the new predictor}
    function [23:0] ima_dec(input [3:0] nib, input [14:0] stp, input signed [16:0] pred, input [6:0] idx);
        reg signed [17:0] dlt, np;
        reg signed [7:0] ni;
        begin
            dlt = stp >> 3;
            if (nib[2]) dlt = dlt + stp;
            if (nib[1]) dlt = dlt + (stp >> 1);
            if (nib[0]) dlt = dlt + (stp >> 2);
            np = nib[3] ? pred - dlt : pred + dlt;
            if (np > 32767) np = 32767;
            if (np < -32768) np = -32768;
            case (nib[2:0])
            3'd4: ni = $signed({1'b0, idx}) + 2; 3'd5: ni = $signed({1'b0, idx}) + 4;
            3'd6: ni = $signed({1'b0, idx}) + 6; 3'd7: ni = $signed({1'b0, idx}) + 8;
            default: ni = $signed({1'b0, idx}) - 1;
            endcase
            if (ni < 0) ni = 0;
            if (ni > 88) ni = 88;
            ima_dec = {ni[6:0], np[16:0]};
        end
    endfunction
    function [14:0] ima_step(input [6:0] i);
        case (i)
        0: ima_step = 7; 1: ima_step = 8; 2: ima_step = 9; 3: ima_step = 10; 4: ima_step = 11; 5: ima_step = 12;
        6: ima_step = 13; 7: ima_step = 14; 8: ima_step = 16; 9: ima_step = 17; 10: ima_step = 19; 11: ima_step = 21;
        12: ima_step = 23; 13: ima_step = 25; 14: ima_step = 28; 15: ima_step = 31; 16: ima_step = 34; 17: ima_step = 37;
        18: ima_step = 41; 19: ima_step = 45; 20: ima_step = 50; 21: ima_step = 55; 22: ima_step = 60; 23: ima_step = 66;
        24: ima_step = 73; 25: ima_step = 80; 26: ima_step = 88; 27: ima_step = 97; 28: ima_step = 107; 29: ima_step = 118;
        30: ima_step = 130; 31: ima_step = 143; 32: ima_step = 157; 33: ima_step = 173; 34: ima_step = 190;
        35: ima_step = 209; 36: ima_step = 230; 37: ima_step = 253; 38: ima_step = 279; 39: ima_step = 307;
        40: ima_step = 337; 41: ima_step = 371; 42: ima_step = 408; 43: ima_step = 449; 44: ima_step = 494;
        45: ima_step = 544; 46: ima_step = 598; 47: ima_step = 658; 48: ima_step = 724; 49: ima_step = 796;
        50: ima_step = 876; 51: ima_step = 963; 52: ima_step = 1060; 53: ima_step = 1166; 54: ima_step = 1282;
        55: ima_step = 1411; 56: ima_step = 1552; 57: ima_step = 1707; 58: ima_step = 1878; 59: ima_step = 2066;
        60: ima_step = 2272; 61: ima_step = 2499; 62: ima_step = 2749; 63: ima_step = 3024; 64: ima_step = 3327;
        65: ima_step = 3660; 66: ima_step = 4026; 67: ima_step = 4428; 68: ima_step = 4871; 69: ima_step = 5358;
        70: ima_step = 5894; 71: ima_step = 6484; 72: ima_step = 7132; 73: ima_step = 7845; 74: ima_step = 8630;
        75: ima_step = 9493; 76: ima_step = 10442; 77: ima_step = 11487; 78: ima_step = 12635; 79: ima_step = 13899;
        80: ima_step = 15289; 81: ima_step = 16818; 82: ima_step = 18500; 83: ima_step = 20350; 84: ima_step = 22385;
        85: ima_step = 24623; 86: ima_step = 27086; 87: ima_step = 29794; default: ima_step = 32767;
        endcase
    endfunction                // the reverb's taps (2048 + 56 room, and 3/4 of it), set with ROOM

//************************************************************************************* the reverb line (block RAM)
    reg  [15:0] line [0:16383];
    reg  [13:0] l_a;
    reg  [15:0] l_q, l_d;
    reg         l_we;
    always @(posedge clk) begin
        if (l_we) line[l_a] <= l_d;
        l_q <= line[l_a];
    end
    reg [13:0] w;

//************************************************************************************* the sequencer
// Kit 2's first build (21 Dec 2026, the owner's Quartus): setup slack -7.2 ns at 50 MHz - two multiplies in a row,
// the voices' arrays read through vi, 32-bit adds into the PSRAM's address. Now: the voice copied into registers
// first, one multiply a state, every address made a state before it is used. The samples stay the model's.
    localparam S_IDLE = 0, S_CMD = 1, S_V = 2, S_LOOK = 3, S_S0 = 4, S_S1 = 5, S_M1 = 6, S_M2 = 7, S_M3 = 8,
               S_M4 = 9, S_M5 = 10, S_M6 = 11, S_M7 = 12, S_M8 = 13, S_NEXT = 14, S_TL = 15, S_TR = 16,
               S_TR2 = 17, S_O1 = 18, S_O2 = 19, S_O3 = 20, S_RD = 21, S_VA = 22, S_LA = 23, S_ROOM = 24, S_PA = 25,
               S_MU = 26, S_MH = 27, S_MD = 28, S_MD2 = 29, S_MV = 30, S_MV2 = 31, S_ME = 32, S_ME2 = 33, S_MV3 = 34,
               S_PF = 35, S_PF2 = 36, S_PF3 = 37, S_SQ = 38, S_SH = 39, S_SH2 = 40,
               S_E8A = 41, S_E8B = 42, S_E8C = 43, S_E8D = 44, S_PFW = 45;
    reg [5:0]  st, ret;
    reg [2:0]  vi;
    reg [2:0]  lk;
    reg [2:0]  rcnt;
    reg [15:0] rq;
    reg        pend_tick;
    reg signed [31:0] accl, accr, send;
    reg signed [16:0] s0, s1;
    reg signed [17:0] dd, x, y;
    reg signed [18:0] e;
    reg signed [27:0] pr;
    reg signed [29:0] pk;
    reg signed [26:0] pl, prr, ps;
    reg signed [31:0] ol, orr, ln, fb;
    reg signed [15:0] tl, tr;
    reg [15:0] magic;
    reg [31:0] tmp;
    reg [62:0] cw;
    reg signed [31:0] pk2, pk3;
    // the voice being mixed, copied from the arrays
    reg [31:0] c_start, c_len, c_pos, c_idx, c_a;
    reg [13:0] c_pi;
    reg [6:0]  c_vl, c_vr, c_mu, c_se, c_id;
    reg signed [17:0] c_y;
    reg [8:0]  c_k;
    reg [7:0]  c_fr;
    reg        c_last;
    reg [31:0] ea;                      // the bank entry's first word
    assign pop = st == S_IDLE && f_n != 0 && !pend_tick;

    function signed [15:0] clamp16(input signed [31:0] v);
        clamp16 = v > 32767 ? 16'sd32767 : v < -32768 ? -16'sd32768 : v[15:0];
    endfunction

    task automatic psram(input [31:0] word, input [5:0] back);
        r_addr <= {word[21:0], 1'b0}; r_oe <= 1'b1; rcnt <= 0; ret <= back; st <= S_RD;
    endtask

    always @(posedge clk)
    if (rst) begin
        st <= S_IDLE; r_oe <= 0; l_we <= 0; pend_tick <= 0; v_on <= 0; v_look <= 0; room <= 0; mix <= 0; w <= 0;
        dl1 <= 14'd2048; dl2 <= 14'd1536;
        m_on <= 0; m_start <= 0; m_vol <= 0; m_loop <= 0; m_phase <= 0; m_st <= 0; m_low <= 0; m_hi <= 0; m_w8 <= 0; pfc <= 0;
        m_stream <= 0; m_sact <= 0; m_hc <= 0; mf_r <= 0; mf_w <= 0; mf_n <= 0; m_rp <= 0; mf_we <= 0; s_oe <= 0; m_held <= 0;
        n_cmds <= 0; n_ticks <= 0; count <= 0; lastop <= 0; snd_l <= 0; snd_r <= 0; n_bad_inc <= 0;
    end else begin
        l_we <= 1'b0; n_bad_inc <= 1'b0;
        if (tick) pend_tick <= 1'b1;
        case (st)
        S_IDLE:
            if (f_n != 0 && !pend_tick) begin cw <= fifo[f_rd]; st <= S_CMD; end
            else if (pend_tick) begin
                pend_tick <= tick; n_ticks <= n_ticks + 1'd1;
                accl <= 0; accr <= 0; send <= 0; vi <= 0; pfc <= 0; st <= S_PF;
            end
        S_CMD: begin                    // a command (doomsfx.c run)
            n_cmds <= n_cmds + 1'd1; lastop <= cw[62:55]; st <= S_IDLE;
            case (cw[62:59])
            4'h8: if (cw[58:55] < NV) begin
                      v_on[cw[57:55]] <= 0; v_look[cw[57:55]] <= 1;
                      v_id[cw[57:55]] <= cw[54:48]; v_vl[cw[57:55]] <= cw[47:41]; v_vr[cw[57:55]] <= cw[40:34];
                      v_pi[cw[57:55]] <= {cw[33:27], cw[26:20]}; v_mu[cw[57:55]] <= cw[19:13]; v_se[cw[57:55]] <= cw[12:6];
                      v_pos[cw[57:55]] <= 0; v_y[cw[57:55]] <= 0;
                  end else n_bad_inc <= 1'b1;
            4'h9: if (cw[58:55] < NV) begin
                      v_vl[cw[57:55]] <= cw[54:48]; v_vr[cw[57:55]] <= cw[47:41];
                      v_pi[cw[57:55]] <= {cw[40:34], cw[33:27]}; v_mu[cw[57:55]] <= cw[26:20]; v_se[cw[57:55]] <= cw[19:13];
                  end else n_bad_inc <= 1'b1;
            4'hA: if (cw[58:55] < NV) begin v_on[cw[57:55]] <= 0; v_look[cw[57:55]] <= 0; end else n_bad_inc <= 1'b1;
            4'hB: begin room <= cw[54:48]; mix <= cw[47:41]; st <= S_ROOM; end
            4'hC: begin v_on <= 0; v_look <= 0; end
            4'hD: begin
                      m_vol <= cw[54:48]; m_loop <= cw[41]; m_low <= cw[42]; m_stream <= cw[43]; m_on <= 0;
                      if (cw[43]) begin m_start <= 0; m_sact <= 1; m_hc <= 0; mf_r <= 0; mf_w <= 0; mf_n <= 0; m_rp <= 0; m_held <= 0; end
                      else begin m_start <= 1; m_sact <= 0; end
                  end
            4'hE: begin m_on <= 0; m_start <= 0; m_sact <= 0; end
            4'hF: m_vol <= cw[54:48];
            default: ;
            endcase
        end
        S_ROOM: begin                   // the taps: 2048 + 56 room, and (that x 3) >> 2
            tmp <= 32'd2048 + 32'd56 * room;
            st <= S_LA;
        end
        S_LA: begin dl1 <= tmp[13:0]; dl2 <= ((tmp * 3) >> 2); st <= S_IDLE; end
        // ---- the music (doomsfx.c music()), first in the sample: its output into accl / accr
        // ---- the stream's queue: a word of the ring a sample, not while the MCU has the chip
        S_PF:
            if (m_sact && !bsy[1] && mf_n != 9'd256 && pfc != 3'd4) begin
                s_addr <= m_rp; s_oe <= 1'b1; pcnt <= 0; pbad <= 0; st <= S_PF2;
            end else st <= S_PFW;
        S_PFW: st <= S_MU;              // (the queue's read register after the last word written)
        S_PF2: begin
            pcnt <= pcnt + 1'd1;
            if (bsy[1]) pbad <= 1'b1;
            if (pcnt == 3'd6) begin
                s_oe <= 1'b0;
                if (!pbad && !bsy[1]) begin mf_d <= sram_do; mf_we <= 1'b1; st <= S_PF3; end
                else st <= S_PFW;       // (the MCU took the chip meanwhile: this word again at the next sample)
            end
        end
        S_PF3: begin
            mf_we <= 1'b0; mf_w <= mf_w + 1'd1; mf_n <= mf_n + 1'd1; m_rp <= m_rp + 1'd1;
            pfc <= pfc + 1'd1; st <= S_PF;
        end
        S_SH:                           // the stream's header: a word of the queue a sample
            if (mf_n == 0) begin m_out <= 0; m_outr <= 0; st <= S_MV; end
            else st <= S_SH2;
        S_SH2: begin
            mf_r <= mf_r + 1'd1; mf_n <= mf_n - 1'd1; m_hc <= m_hc + 1'd1;
            case (m_hc)
            3'd0: m_magic <= mf_q;
            3'd1: begin m_st <= mf_q[0]; m_hi <= mf_q[1]; m_w8 <= mf_q[2]; end
            3'd2: m_lenhi <= mf_q;
            default: begin
                m_len <= {m_lenhi, mf_q};
                if (m_magic == 16'h4D55 && {m_lenhi, mf_q} != 0) m_on <= 1; else m_sact <= 0;
                m_pos <= 0; m_pred <= 0; m_idx <= 0; m_phase <= 0; m_predr <= 0; m_idxr <= 0;
            end
            endcase
            m_out <= 0; m_outr <= 0; st <= S_MV;
        end
        S_SQ: begin                     // the next word of the stream
            m_cw <= mf_q; rq <= mf_q; mf_r <= mf_r + 1'd1; mf_n <= mf_n - 1'd1;
            m_phase <= !m_hi; st <= S_MD;
        end
        S_MU:
            if (m_sact && !m_on) st <= S_SH;
            else if (m_start) begin lk <= 0; psram(m_base, S_MH); end
            else if (!m_on) begin m_out <= 0; m_outr <= 0; st <= S_MV; end
            else if (m_phase) begin m_phase <= 0; m_out <= m_pred; m_outr <= m_st ? m_predr : m_pred; st <= S_MV; end
            else if (m_stream) begin
                if (!m_needw) begin m_phase <= !m_hi; rq <= m_cw; st <= S_MD; end
                else if (mf_n == 0) begin m_out <= m_pred; m_outr <= m_st ? m_predr : m_pred; st <= S_MV;
                                          if (m_held != 16'hFFFF) m_held <= m_held + 1'd1; end   // held
                else st <= S_SQ;
            end
            else begin m_phase <= !m_hi; psram(m_base + 32'd4 + (m_w8 ? (m_st ? m_pos : (m_pos >> 1)) : (m_st ? (m_pos >> 1) : (m_pos >> 2))), S_MD); end
        S_MH: begin                     // the header: magic, word 1 (bit 0: stereo), the count's high and low words
            case (lk)
            3'd0: begin magic <= rq; lk <= 1; psram(m_base + 32'd1, S_MH); end
            3'd1: begin m_st <= rq[0]; m_hi <= rq[1]; m_w8 <= rq[2]; lk <= 2; psram(m_base + 32'd2, S_MH); end
            3'd2: begin tmp[31:16] <= rq; lk <= 3; psram(m_base + 32'd3, S_MH); end
            default: begin
                m_start <= 0;
                m_len <= {tmp[31:16], rq};
                m_on <= magic == 16'h4D55 && {tmp[31:16], rq} != 0;
                m_pos <= 0; m_pred <= 0; m_idx <= 0; m_phase <= 0; m_predr <= 0; m_idxr <= 0;
                st <= S_MU;             // (and on with this sample, as the model)
            end
            endcase
        end
        S_MD: begin                     // the nibble(s) and the step(s) (one clock: the table)
            if (m_st) begin
                m_nib  <= m_pos[0] ? rq[7:4] : rq[15:12];
                m_nibr <= m_pos[0] ? rq[3:0] : rq[11:8];
            end else
                case (m_pos[1:0])
                2'd0: m_nib <= rq[15:12]; 2'd1: m_nib <= rq[11:8]; 2'd2: m_nib <= rq[7:4]; default: m_nib <= rq[3:0];
                endcase
            m_c8  <= (m_st | !m_pos[0]) ? rq[15:8] : rq[7:0];
            m_c8r <= rq[7:0];
            m_stp <= ima_step(m_idx);
            m_stpr <= ima_step(m_idxr);
            st <= m_w8 ? S_E8A : S_ME;
        end
        // ---- kit 7: an 8-bit code a side (doomsfx.c a8_dec): the size's value, x the step, into the predictor
        S_E8A: begin m_mul <= a8_mul(m_c8[6:0]); m_mulr <= a8_mul(m_c8r[6:0]); st <= S_E8B; end
        S_E8B: begin e8p <= m_mul * m_stp; e8pr <= m_mulr * m_stpr; st <= S_E8C; end
        S_E8C: begin : a8l
            reg [23:0] dq;
            dq = a8_apply(m_c8[7], m_c8[6:4], e8p, m_pred, m_idx);
            m_prev2 <= m_pred;
            m_pred <= dq[16:0];
            m_idx <= dq[23:17];
            m_prev2r <= m_predr;
            if (m_st) st <= S_E8D;
            else begin m_pos <= m_pos + 1; st <= S_MD2; end
        end
        S_E8D: begin : a8r
            reg [23:0] dq;
            dq = a8_apply(m_c8r[7], m_c8r[6:4], e8pr, m_predr, m_idxr);
            m_predr <= dq[16:0];
            m_idxr <= dq[23:17];
            m_pos <= m_pos + 1;
            st <= S_MD2;
        end
        S_ME: begin : mdec              // the (left) nibble decoded
            reg [23:0] dq;
            dq = ima_dec(m_nib, m_stp, m_pred, m_idx);
            m_prev2 <= m_pred;
            m_pred <= dq[16:0];
            m_idx <= dq[23:17];
            m_prev2r <= m_predr;
            if (m_st) st <= S_ME2;
            else begin m_pos <= m_pos + 1; st <= S_MD2; end
        end
        S_ME2: begin : mdecr            // the right one
            reg [23:0] dq;
            dq = ima_dec(m_nibr, m_stpr, m_predr, m_idxr);
            m_predr <= dq[16:0];
            m_idxr <= dq[23:17];
            m_pos <= m_pos + 1;
            st <= S_MD2;
        end
        S_MD2: begin : mend             // the end, the loop; the output halfway from the last sample
            reg signed [16:0] ol2, or2;
            if (m_pos >= m_len) begin
                if (m_loop) begin
                    m_pos <= 0; m_pred <= 0; m_idx <= 0; m_predr <= 0; m_idxr <= 0;
                    ol2 = (m_prev2 + 17'sd0) >>> 1; or2 = (m_prev2r + 17'sd0) >>> 1;
                end else begin
                    m_on <= 0; m_sact <= 0;
                    ol2 = (m_prev2 + m_pred) >>> 1; or2 = (m_prev2r + m_predr) >>> 1;
                end
            end else begin ol2 = (m_prev2 + m_pred) >>> 1; or2 = (m_prev2r + m_predr) >>> 1; end
            if (m_hi) begin ol2 = m_pred; or2 = m_predr; end     // 44,100 Hz: the sample itself
            m_out <= ol2;
            m_outr <= m_st ? or2 : ol2;
            st <= S_MV;
        end
        S_MV: begin : mvol
            reg signed [31:0] mo, mv;
            mo = m_out; mv = {25'd0, m_vol};
            pk2 <= mo * mv;
            st <= S_MV3;
        end
        S_MV3: begin : mvolr
            reg signed [31:0] mo, mv;
            mo = m_outr; mv = {25'd0, m_vol};
            pk3 <= mo * mv;
            st <= S_MV2;
        end
        S_MV2: begin                    // the music into its sides
            accl <= pk2 >>> 7; accr <= pk3 >>> 7;
            st <= S_V;
        end
        S_V:
            if (vi == NV) begin l_a <= w - dl1; st <= S_TL; end
            else begin                  // the voice into registers
                c_start <= v_start[vi]; c_len <= v_len[vi]; c_pos <= v_pos[vi]; c_pi <= v_pi[vi];
                c_vl <= v_vl[vi]; c_vr <= v_vr[vi]; c_mu <= v_mu[vi]; c_se <= v_se[vi]; c_y <= v_y[vi];
                c_id <= v_id[vi];
                if (v_look[vi]) begin lk <= 0; ea <= 32'd2 + {23'd0, v_id[vi], 2'd0}; psram(32'd0, S_LOOK); end
                else if (v_on[vi]) st <= S_VA;
                else vi <= vi + 1'd1;
            end
        S_VA: begin                     // the sample's address, its fraction, the low-pass's factor
            c_idx <= c_pos >> 16; c_fr <= c_pos[15:8]; c_k <= 9'd256 - {1'b0, c_mu, 1'b0};
            c_a <= c_start + (c_pos >> 16);
            st <= S_PA;
        end
        S_PA: begin                     // the first sample's read; is there a second?
            c_last <= c_idx + 1 >= c_len;
            psram(c_a, S_S0);
        end
        S_LOOK: begin                   // the bank's words 0, 1 and the entry's 4
            case (lk)
            3'd0: begin magic <= rq; lk <= 1; psram(32'd1, S_LOOK); end
            3'd1: begin count <= rq; lk <= 2; psram(ea, S_LOOK); end
            3'd2: begin tmp[31:16] <= rq; lk <= 3; psram(ea + 1, S_LOOK); end
            3'd3: begin c_start <= {tmp[31:16], rq}; v_start[vi] <= {tmp[31:16], rq}; lk <= 4; psram(ea + 2, S_LOOK); end
            3'd4: begin tmp[31:16] <= rq; lk <= 5; psram(ea + 3, S_LOOK); end
            default: begin
                v_look[vi] <= 0;
                v_len[vi] <= {tmp[31:16], rq}; c_len <= {tmp[31:16], rq};
                if (magic == 16'h5342 && {9'd0, c_id} < count && {tmp[31:16], rq} != 0) begin
                    v_on[vi] <= 1; st <= S_VA;             // and played at this tick (as the model)
                end else begin
                    v_on[vi] <= 0; vi <= vi + 1'd1; st <= S_V;
                end
            end
            endcase
        end
        S_S0: begin
            s0 <= $signed(rq);
            if (!c_last) psram(c_a + 1, S_S1);
            else begin s1 <= 0; st <= S_M1; end
        end
        S_S1: begin s1 <= $signed(rq); st <= S_M1; end
        S_M1: begin dd <= s1 - s0; st <= S_M2; end
        S_M2: begin pr <= dd * $signed({1'b0, c_fr}); st <= S_M3; end
        S_M3: begin x <= s0 + (pr >>> 8); st <= S_M4; end
        S_M4: begin e <= x - $signed(c_y); st <= S_M5; end
        S_M5: begin pk <= e * $signed({1'b0, c_k}); st <= S_M6; end
        S_M6: begin y <= $signed(c_y) + (pk >>> 8); st <= S_M7; end
        S_M7: begin
            v_y[vi] <= y;
            pl  <= y * $signed({1'b0, c_vl});
            prr <= y * $signed({1'b0, c_vr});
            ps  <= y * $signed({1'b0, c_se});
            c_pos <= c_pos + {14'd0, c_pi, 4'd0};
            st <= S_M8;
        end
        S_M8: begin
            accl <= accl + (pl >>> 7); accr <= accr + (prr >>> 7); send <= send + (ps >>> 7);
            v_pos[vi] <= c_pos;
            st <= S_NEXT;
        end
        S_NEXT: begin
            if ((c_pos >> 16) >= c_len) v_on[vi] <= 0;
            vi <= vi + 1'd1; st <= S_V;
        end
        S_TL: begin l_a <= w - dl2; st <= S_TR; end           // l_q: the left tap next clock
        S_TR: begin tl <= l_q; st <= S_TR2; end
        S_TR2: begin tr <= l_q; st <= S_O1; end
        S_O1: begin
            fb  <= ($signed({{16{tl[15]}}, tl}) + $signed({{16{tr[15]}}, tr})) * 32'sd45;
            ol  <= $signed({{16{tl[15]}}, tl}) * $signed({25'd0, mix});
            orr <= $signed({{16{tr[15]}}, tr}) * $signed({25'd0, mix});
            st <= S_O2;
        end
        S_O2: begin
            ln  <= (send >>> 2) + (fb >>> 7);
            ol  <= accl + (ol >>> 7);
            orr <= accr + (orr >>> 7);
            st <= S_O3;
        end
        S_O3: begin
            l_a <= w; l_d <= clamp16(ln); l_we <= 1'b1;
            w <= w + 1'd1;
            snd_l <= clamp16(ol);
            snd_r <= clamp16(orr);
            st <= S_IDLE;
        end
        S_RD: begin
            rcnt <= rcnt + 1'd1;
            if (rcnt == 3'd6) begin rq <= rom1_do; r_oe <= 1'b0; st <= ret; end
        end
        default: st <= S_IDLE;
        endcase
    end

endmodule
