// SPDX-License-Identifier: GPL-3.0-or-later
// MiSTer's active line contains 328 dots. Crop to a 320x240 framebuffer.
// PAL begins 24 source rows later than NTSC to reduce the vertical border.
// A short/missing sync frame is not published; the last complete frame remains.
module zx81_capture(input clk, input rst, input dotst, input hb,vb, input ntsc,
 input [15:0] rgb, output wire [15:0] rgb_o, output wire hb_o,vb_o);
 reg hp=1,vp=1;
 reg [9:0] y=0;
 reg [9:0] x=0;
 reg started=0;
 wire [9:0] top=ntsc?10'd0:10'd24;
 wire first=hp && !hb;
 wire [9:0] row=first ? y : (y==0 ? 0 : y-1);
 wire [9:0] col=first ? 0 : x;
 // The upstream line has 328 active dots: crop four on each side.
 assign hb_o=hb || col<4 || col>=324;
 assign vb_o=vb || !started || row<top;
 assign rgb_o=rgb;
 always @(posedge clk) if(dotst) begin
   hp<=hb; vp<=vb;
   if(vb||rst) begin y<=0; started<=0; end
   else if(first) begin y<=y+1; started<=1; end
   if(hb) x<=0;
   else if(first) x<=1;
   else x<=x+1;
 end
endmodule
