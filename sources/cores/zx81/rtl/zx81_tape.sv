// SPDX-License-Identifier: GPL-3.0-or-later
// Byte loader and sequential tape directory. Endpoint metadata is uploaded
// before data; 0x81 index: byte 0 block count, then LE16 exclusive endpoints.
module zx81_tape(input clk,reset,halt,basic81,ce_cpu_p,nM1,
 input [15:0] addr, input ioctl_wr,ioctl_download,
 input [24:0] ioctl_addr,input [7:0] ioctl_index,ioctl_dout,
 output wire tape_ready,output reg loading=0,output reg load_complete=0,
 output reg write_en=0,output wire [13:0] write_offset,
 output reg [7:0] write_data,output reg [7:0] patch_data);
 (* ram_style="block" *) reg [7:0] tape_ram[0:16383];
 reg [13:0] endpoints[0:31];
 reg [5:0] block_count=0;
 reg [4:0] block_index=0;
 reg [13:0] tape_total=0,tape_addr=0,tape_start=0;
 reg tape_type=0,old_download=0,old_m1=1,done_bit=0;
 reg [7:0] tape_in_byte;
 wire [13:0] end_addr=endpoints[block_index];
 wire tape_data_index=|ioctl_index[4:0] && !ioctl_index[7] && !ioctl_index[5];
 wire meta_index=ioctl_index==8'h81;
 assign tape_ready=(tape_total!=0 && block_count!=0 && end_addr>tape_start && end_addr<=tape_total);
 wire [13:0] relative=tape_addr-tape_start;
 assign write_offset=tape_type?relative+14'd8:relative-14'd1;
 wire [15:0] entry=basic81?16'h0347:16'h0207;
 wire outside=basic81?(addr>=16'h03c3||addr<16'h0347):(addr>=16'h024d||addr<16'h0207);
 always @* begin
   case(addr-entry)
     0: patch_data=8'haf;
     1: patch_data=done_bit?8'h37:8'h00;
     2: patch_data=8'h30;
     3: patch_data=8'hfd;
     4: patch_data=8'hc3;
     5: patch_data=basic81?8'h07:8'h03;
     6: patch_data=8'h02;
     default: patch_data=8'hff;
   endcase
 end
 always @(posedge clk) begin
   old_m1<=nM1;
   write_en<=0;
   tape_in_byte<=tape_ram[tape_addr];
   if(tape_data_index) begin
     if(ioctl_wr && !ioctl_addr[24:14]) tape_ram[ioctl_addr[13:0]]<=ioctl_dout;
     old_download<=ioctl_download;
     if(old_download && !ioctl_download) begin
       tape_total<=ioctl_addr[13:0];
       tape_type<=ioctl_index[6];
       block_index<=0;tape_start<=0;tape_addr<=0;load_complete<=0;
     end
   end
   if(ioctl_wr && meta_index && ioctl_addr<=64) begin
     if(ioctl_addr==0) block_count<=(ioctl_dout<=32)?ioctl_dout[5:0]:6'd0;
     else if(ioctl_addr[0]) endpoints[(ioctl_addr-1)>>1][7:0]<=ioctl_dout;
     else endpoints[(ioctl_addr-1)>>1][13:8]<=ioctl_dout[5:0];
   end
   if(!reset&&!halt && !nM1 && old_m1 && tape_ready) begin
     if(addr==entry) begin
       tape_addr<=tape_start;loading<=1;done_bit<=0;load_complete<=0;
     end else if(loading&&outside) begin
       loading<=0;load_complete<=tape_addr==end_addr;
       if(tape_addr==end_addr && {1'b0,block_index}+6'd1<block_count) begin
         tape_start<=end_addr;block_index<=block_index+1'b1;
       end
     end
   end
   if(loading&&ce_cpu_p&&!reset&&!halt) begin
     if(tape_addr<end_addr) begin
       tape_addr<=tape_addr+1'b1;write_data<=tape_in_byte;write_en<=1;
     end else done_bit<=1;
   end
   if(reset) begin
     tape_total<=0;block_count<=0;loading<=0;load_complete<=0;
     tape_addr<=0;tape_start<=0;block_index<=0;write_en<=0;done_bit<=0;
   end
 end
endmodule
