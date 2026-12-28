// SPDX-License-Identifier: GPL-3.0-or-later
// TRX64 C64 matrix -> Sinclair 8x5 matrix. C64 SHIFT selects the
// C64 key's symbol; Commodore is the native Sinclair SHIFT modifier.
// The automatic ROM editor supplies native positional keys instead.
module zx81_keys(input clk, input [63:0] keys, input zx81, input native_keys,
 input [15:0] addr, output reg [4:0] key_data);
 (* ASYNC_REG="TRUE" *) reg [64:0] ka=0,ks=0;
 always @(posedge clk) begin ka<={native_keys,keys}; ks<=ka; end
 wire [63:0] k=ks[63:0];
 wire native=ks[64];
 wire shift=k[15]|k[52];
 wire sin_shift=native ? shift : k[61];
 wire symbolic_shift=!native && !k[61] && shift;
 wire curs_h=k[2],curs_v=k[7],del=k[0],stop=k[63];
 reg [63:0] m;
 reg ch_shift;
 always @* begin
   m=k;
   ch_shift=0;
   if(!native) begin
     // Only the Sinclair matrix's base keys are read below. Strip C64
     // shifted digits/period before translating symbols into chords.
     if(symbolic_shift) begin
       m[56]=0; m[59]=0; m[8]=0; m[11]=0; m[16]=0;
       m[19]=0; m[24]=0; m[27]=0; m[32]=0; m[44]=0;
     end
     // Letters remain uppercase on either Sinclair. Symbols not present
     // on the original ROM keyboard are ignored, not interpreted as BASIC tokens.
     if(symbolic_shift && k[59]) begin // C64 SHIFT+2: "
       if(zx81) m[41]=1; else m[25]=1;
       ch_shift=1;
     end
     if(symbolic_shift && k[11]) begin m[30]=1; ch_shift=1; end // $
     if(symbolic_shift && k[27]) begin m[33]=1; ch_shift=1; end // (
     if(symbolic_shift && k[32]) begin m[38]=1; ch_shift=1; end // )
     if(symbolic_shift && k[47]) begin m[39]=1; ch_shift=1; end // <
     if(symbolic_shift && k[44]) begin m[36]=1; ch_shift=1; end // >
     if(symbolic_shift && k[55]) begin m[20]=1; ch_shift=1; end // ?
     if(!symbolic_shift) begin
       if(k[40]) begin m[37]=1; ch_shift=1; end // +
       if(k[43]) begin m[34]=1; ch_shift=1; end // -
       if(k[49]) begin m[zx81 ? 28 : 41]=1; ch_shift=1; end // *
       if(k[53]) begin m[42]=1; ch_shift=1; end // =
       if(k[55]) begin m[31]=1; ch_shift=1; end // /
       if(k[50]) begin m[23]=1; ch_shift=1; end // ;
       if(k[45]) begin m[12]=1; ch_shift=1; end // :
       if(k[47]) begin m[44]=1; ch_shift=1; end // ,
       if(k[48]) begin m[60]=1; ch_shift=1; end // pound
     end
   end
 end
 wire [4:0] row[0:7];
 assign row[0]={m[31],m[20],m[23],m[12],sin_shift|ch_shift|curs_h|curs_v|del|stop};
 assign row[1]={m[26],m[18],m[21],m[13],m[10]};
 assign row[2]={m[22],m[17],m[14],m[9],m[62]};
 assign row[3]={m[16]|(curs_h & shift),m[11],m[8],m[59],m[56]};
 assign row[4]={m[19]|(curs_v & !shift),m[24]|(curs_v & shift),m[27]|(curs_h & !shift),m[32],m[35]|del};
 assign row[5]={m[25],m[30],m[33],m[38],m[41]};
 assign row[6]={m[29],m[34],m[37],m[42],m[1]};
 assign row[7]={m[28],m[39],m[36],m[44],m[60]|stop};
 integer i;
 always @* begin
   key_data=5'b11111;
   for(i=0;i<8;i=i+1) if(!addr[8+i]) key_data=key_data & ~row[i];
 end
endmodule
