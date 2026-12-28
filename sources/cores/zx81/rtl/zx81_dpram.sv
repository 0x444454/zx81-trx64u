// SPDX-License-Identifier: GPL-3.0-or-later
// Same-clock true dual-port BRAM, synchronous read, write-first per port.
// No Sinclair ROM or other protected firmware is initialized in this source.
module zx81_dpram #(parameter DATAWIDTH=8, ADDRWIDTH=8, NUMWORDS=1<<ADDRWIDTH)(
 input clock,
 input [ADDRWIDTH-1:0] address_a,address_b,
 input [DATAWIDTH-1:0] data_a,data_b,
 input wren_a,wren_b,
 output reg [DATAWIDTH-1:0] q_a,q_b
);
 (* ram_style="block" *) reg [DATAWIDTH-1:0] mem[0:NUMWORDS-1];
 integer k;
 initial begin for(k=0;k<NUMWORDS;k=k+1) mem[k]=0; end
 always @(posedge clock) begin
   if(wren_a) begin mem[address_a]<=data_a; q_a<=data_a; end
   else q_a<=mem[address_a];
 end
 always @(posedge clock) begin
   if(wren_b) begin mem[address_b]<=data_b; q_b<=data_b; end
   else q_b<=mem[address_b];
 end
endmodule
