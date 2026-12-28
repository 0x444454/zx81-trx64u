// SPDX-License-Identifier: GPL-3.0-or-later
// MiSTer-style symmetric stereo crossfeed: 0%, 25%, 50%, 100% toward mono.
// Unsigned inputs are the existing A+B/2 and C+B/2 PSG combinations.
module zx81_stereo(input [9:0] left, right, input [1:0] mix,
 output reg [9:0] out_l, out_r);
 wire [10:0] sum={1'b0,left}+{1'b0,right};
 always @* begin
   case(mix)
     2'd0: begin out_l=left; out_r=right; end
     2'd1: begin out_l=left-(left>>3)+(right>>3); out_r=right-(right>>3)+(left>>3); end
     2'd2: begin out_l=left-(left>>2)+(right>>2); out_r=right-(right>>2)+(left>>2); end
     2'd3: begin out_l=sum[10:1]; out_r=sum[10:1]; end
   endcase
 end
endmodule
