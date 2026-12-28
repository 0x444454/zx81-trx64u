// SPDX-License-Identifier: GPL-3.0-or-later
// Automated ROM-assisted LOAD/RUN. Not a cassette waveform generator.
// ZX81 uses the original virtual keyboard. ZX80 with a 4 KiB ROM instead
// returns the result of a single editor keyboard read from a temporary
// opcode overlay, avoiding the keyboard debounce/display loop.
// Neither path modifies the stored ROM or bypasses the BASIC command parser.
// The menu has already reset the guest and staged the image/sidecars.
module zx81_autoload #(
    parameter integer GAP_TICKS = 5200000,       // 100 ms at 52 MHz
    parameter integer TIMEOUT_TICKS = 624000000  // 12 s of unpaused guest time
)(
    input clk, reset, halt, zx81, tape_ready,
    input request_toggle, request_run,
    input nM1, input [15:0] addr,
    input loading, input load_complete,
    output active, output reg [63:0] key_mask,
    output reg [7:0] result=0,
    output zx80_patch, output reg [7:0] zx80_patch_data
);
    // Result: 0 idle, 01 completed, 02 timeout, 03 cancelled/failed.
    // Bit 7 is set while a request is active; 81 waiting for editor,
    // 82 entering LOAD, 83 waiting/loading, 84 entering RUN.
    // On ZX80, 85/86 indicate the two NEW LINE steps. Timeouts retain
    // the failing stage as 11..16 (bit 7 clear). ZX81 keeps result 02.
    localparam IDLE=3'd0, PROMPT=3'd1, PRESS=3'd2, GAP=3'd3,
               WAIT_LOAD=3'd4, LOADING=3'd5;
    reg [2:0] state=IDLE;
    (* ASYNC_REG="TRUE" *) reg [2:0] req_sync=0;
    (* ASYNC_REG="TRUE" *) reg [1:0] run_sync=0;
    reg req_seen=0, old_m1=1;
    reg run_after=0, run_phase=0, next_prompt=0;
    reg zx80_editor_call=0;
    reg [2:0] key_step=0;
    reg [31:0] timer=0, gap_timer=0;
    wire fetch=old_m1 && !nM1;
    // From the standard Sinclair ROM editor entry and decoded-key paths.
    // The ZX80 read/ack phases are level-qualified by M1. This also
    // tolerates the address settling after M1 first goes low; advancing
    // state consumes the event only once.
    wire prompt=zx81 ? (fetch && addr==16'h04c1) :
                      (!nM1 && addr==16'h031d);
    // ZX80's $0320 CALL $013F returns at $0323 with a stable keyboard
    // result in BC. Match that return only after the editor call is seen.
    wire accepted=zx81 ? (fetch && addr==16'h04df) :
                        (!nM1 && zx80_editor_call && addr==16'h0323);
    // Emulate the documented result of the original key scan: C is the
    // active-low row, B is the shifted active-low column plus Shift bit.
    // W = FBFB, R = EFFB, NEW LINE = FDBF. DE=0, HL=$4022, A=0
    // match the successful scan return (the decoder uses D=0).
    wire [15:0] zx80_bc=key_step==1 ? 16'hfdbf :
                          run_phase ? 16'heffb : 16'hfbfb;
    assign zx80_patch = !zx81 && !reset && state==PRESS && zx80_editor_call &&
                         addr>=16'h013f && addr<=16'h0149;
    always @* begin
        case(addr)
            16'h013f: zx80_patch_data=8'h01; // LD BC,nn
            16'h0140: zx80_patch_data=zx80_bc[7:0];
            16'h0141: zx80_patch_data=zx80_bc[15:8];
            16'h0142: zx80_patch_data=8'h11; // LD DE,0
            16'h0143,16'h0144: zx80_patch_data=8'h00;
            16'h0145: zx80_patch_data=8'h21; // LD HL,$4022
            16'h0146: zx80_patch_data=8'h22;
            16'h0147: zx80_patch_data=8'h40;
            16'h0148: zx80_patch_data=8'haf; // XOR A (successful scan)
            16'h0149: zx80_patch_data=8'hc9; // RET to original editor decoder
            default: zx80_patch_data=8'hff;
        endcase
    end
    wire [2:0] last_step=(run_phase || !zx81) ? 3'd1 : 3'd3;
    assign active=state!=IDLE;
    always @* begin
        key_mask=64'd0;
        if(state==PRESS && zx81) begin
            if(key_step==last_step) key_mask[1]=1'b1;  // NEW LINE
            else if(run_phase) key_mask[17]=1'b1;    // R: RUN
            else if(key_step==0) key_mask[34]=1'b1;  // J: LOAD (ZX81)
            else begin
                key_mask[15]=1'b1;                   // SHIFT + P: quote
                key_mask[41]=1'b1;
            end
        end
    end
    always @(posedge clk) begin
        req_sync<={req_sync[1:0],request_toggle};
        run_sync<={run_sync[0],request_run};
        old_m1<=nM1;
        if(reset) begin
            if(active) result<=8'h03;
            state<=IDLE;
            req_seen<=req_sync[2];
            timer<=0;zx80_editor_call<=0;
        end else if(req_sync[2]!=req_seen) begin
            req_seen<=req_sync[2];
            if(!active && tape_ready) begin
                run_after<=run_sync[1];
                run_phase<=0;key_step<=0;timer<=0;zx80_editor_call<=0;
                state<=PROMPT;result<=8'h81;
            end else if(!active) result<=8'h03;
        end else if(active && !halt) begin
            timer<=timer+1;
            if(timer>=TIMEOUT_TICKS-1) begin
                state<=IDLE;
                result<=zx81 ? 8'h02 : (8'h10 | (result & 8'h0f));
                zx80_editor_call<=0;
            end else if(!run_phase && loading && state!=LOADING) begin
                // A ROM can take LOAD before the editor acknowledgement;
                // observe the actual transfer rather than waiting on a key PC.
                state<=LOADING;result<=8'h83;zx80_editor_call<=0;
            end else case(state)
                PROMPT: if(prompt) begin
                    state<=PRESS;
                    zx80_editor_call<=0;
                    result<=zx81 ? (run_phase?8'h84:8'h82) :
                                   (key_step==1 ? (run_phase?8'h86:8'h85) :
                                                  (run_phase?8'h84:8'h82));
                end
                PRESS: begin
                    if(!zx81 && !nM1 && addr==16'h0320) zx80_editor_call<=1;
                    // LOAD may enter the patched loader before a gap.
                    if(!run_phase && key_step==last_step && loading) begin
                        state<=LOADING;result<=8'h83;
                    end else if(accepted) begin
                        zx80_editor_call<=0;
                        if(key_step==last_step) begin
                            if(run_phase) begin state<=IDLE;result<=8'h01;end
                            else begin state<=WAIT_LOAD;result<=8'h83;end
                        end else begin
                            key_step<=key_step+1'b1;
                            gap_timer<=0;next_prompt<=0;
                            // ZX80 supplies a separate completed scan on
                            // the next editor call, so no key-release gap.
                            state<=zx81?GAP:PROMPT;
                            if(!zx81) result<=run_phase?8'h86:8'h85;
                        end
                    end
                end
                GAP: begin
                    if(prompt) next_prompt<=1;
                    if(gap_timer<GAP_TICKS) gap_timer<=gap_timer+1;
                    if(gap_timer>=GAP_TICKS-1 && (next_prompt || prompt)) state<=PRESS;
                end
                WAIT_LOAD: if(loading) state<=LOADING;
                LOADING: if(!loading) begin
                    if(!load_complete) begin state<=IDLE;result<=8'h03;end
                    else if(run_after) begin
                        run_phase<=1;key_step<=0;state<=PROMPT;result<=8'h84;
                    end else begin state<=IDLE;result<=8'h01;end
                end
                default: begin state<=IDLE;result<=8'h03;end
            endcase
        end
    end
endmodule
