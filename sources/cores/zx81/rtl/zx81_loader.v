// SPDX-License-Identifier: GPL-3.0-or-later
// Byte-wide TRX64 app mailbox. Stable payload until guest acknowledges the toggle.
// 100/101 address; 102 MiSTer index; 104 data (read-back for ROM); 105 download;
// 108/109/10A original status bytes; 10B ROM ready; 10C flags; 10D revision;
// 10E fault; 10F/110 last Z80 bus address; 111 automatic load request/status.
module zx81_loader(input clk, input gclk, input we,re, input [16:0] addr,
 input [7:0] wdata, output reg [7:0] rdata=0, output reg ack=0,
 output reg [23:0] cfg=24'h00000c, output reg ready=0, input locked,
 output reg [4:0] pad1=0, output reg [4:0] pad2=0,
 input guest_reset, input tape_loaded, input halted, input [15:0] pc_bus,
 output reg ioctl_wr=0, output reg [24:0] ioctl_addr=0,
 output reg [7:0] ioctl_dout=0, output reg [7:0] ioctl_index=0,
 output reg ioctl_download=0, input [7:0] rom_read,
 output reg rom8k=0, output reg auto_toggle=0, output reg auto_run=0, input [7:0] auto_status);
 reg [15:0] pos=0;
 reg [7:0] kind=0;
 reg dl=0, pending=0, fault=0, req=0;
 reg [1:0] cmd=0; // 0: read ROM, 1: byte write, 2: start/end download
 reg [15:0] a=0;
 reg [7:0] b=0, k=0;
 reg download_req=0;
 reg [23:0] timeout_count=0;
 reg done=0;
 reg [7:0] reply=0;
 (* ASYNC_REG="TRUE" *) reg [1:0] ds=0;
 (* ASYNC_REG="TRUE" *) reg [3:0] flags_a=0,flags_b=0;
 reg [15:0] pc_a=0,pc_b=0,pc_q=0;
 (* ASYNC_REG="TRUE" *) reg [7:0] auto_a=0,auto_b=0;
 always @(posedge clk) begin
   ds<={ds[0],done};
   flags_a<={halted,tape_loaded,guest_reset,locked}; flags_b<=flags_a;
   auto_a<=auto_status;auto_b<=auto_a;
   pc_a<=pc_bus; pc_b<=pc_a; if(pc_b==pc_a) pc_q<=pc_b;
   ack<=0;
   if(pending) begin
     if(ds[1]==req) begin
       rdata<=reply; ack<=1; pending<=0;
       if(cmd!=2) pos<=pos+1;
     end else if(&timeout_count) begin
       fault<=1; ready<=0; pending<=0; ack<=1; rdata<=8'hff;
     end else timeout_count<=timeout_count+1;
   end else if(we||re) begin
     ack<=1; rdata<=0;
     case(addr[7:0])
       8'h00: begin rdata<=pos[7:0]; if(we) pos[7:0]<=wdata; end
       8'h01: begin rdata<=pos[15:8]; if(we) pos[15:8]<=wdata; end
       8'h02: begin rdata<=kind; if(we) kind<=wdata; end
       8'h04,8'h05: begin
         if(addr[0] && re) rdata<={7'd0,dl};
         else if(fault || (!flags_b[0])) rdata<=8'hff;
         else begin
           a<=pos; b<=wdata; k<=kind;
           cmd<=addr[0]?2:we?1:0;
           download_req<=addr[0]?wdata[0]:dl;
           if(addr[0]) dl<=wdata[0];
           req<=~req; pending<=1; ack<=0; timeout_count<=0;
         end
       end
       8'h08: begin rdata<=cfg[7:0]; if(we) cfg[7:0]<=wdata; end
       8'h09: begin rdata<=cfg[15:8]; if(we) cfg[15:8]<=wdata; end
       8'h0a: begin rdata<=cfg[23:16]; if(we) cfg[23:16]<=wdata; end
       8'h0b: begin rdata<={7'd0,ready}; if(we) ready<=wdata[0] && !fault; end
       8'h0c: rdata<={4'd0,flags_b};
       8'h0d: rdata<=8'h85;
       8'h0e: rdata<={7'd0,fault};
       8'h0f: rdata<=pc_q[7:0];
       8'h10: rdata<=pc_q[15:8];
       8'h11: begin
         rdata<=auto_b;
         if(we && !auto_b[7] && (wdata==1 || wdata==2)) begin
           auto_run<=wdata==2;auto_toggle<=~auto_toggle;
         end
       end
       8'h12: begin rdata<={3'd0,pad1}; if(we) pad1<=wdata[4:0]; end
       8'h13: rdata<=0;
       8'h14: begin rdata<={3'd0,pad2}; if(we) pad2<=wdata[4:0]; end
       8'h15: rdata<=0;
       8'h16: begin rdata<={7'd0,rom8k}; if(we) rom8k<=wdata[0]; end
       default: ;
     endcase
   end
 end
 (* ASYNC_REG="TRUE" *) reg [2:0] rs=0;
 reg [1:0] phase=0;
 always @(posedge gclk) begin
   rs<={rs[1:0],req};
   ioctl_wr<=0;
   case(phase)
     0: if(rs[2]!=done) begin
       ioctl_addr<={9'd0,a}; ioctl_dout<=b; ioctl_index<=k;
       if(cmd==2) ioctl_download<=download_req;
       if(cmd==1) ioctl_wr<=1;
       phase<=1;
     end
     1: phase<=2; // RAM sees address and write strobe here
     2: begin reply<=rom_read; done<=rs[2]; phase<=0; end
     default: phase<=0;
   endcase
 end
endmodule
