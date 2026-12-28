// SPDX-License-Identifier: GPL-3.0-or-later
// Host 100 MHz -> 52 MHz, matching MiSTer's PLL. Z80 enables divide by 16.
(* KEEP_HIERARCHY="yes" *) module zx81_clock(input cpu_clk, input rst, output root_clk, output locked);
 wire fb,fb_buf,raw;
 MMCME2_BASE #(.CLKIN1_PERIOD(10.0),.DIVCLK_DIVIDE(2),
  .CLKFBOUT_MULT_F(13.0),.CLKOUT0_DIVIDE_F(12.5)) pll(
  .CLKIN1(cpu_clk),.CLKFBIN(fb_buf),.CLKFBOUT(fb),.CLKOUT0(raw),
  .RST(rst),.PWRDWN(1'b0),.LOCKED(locked),
  .CLKFBOUTB(),.CLKOUT0B(),.CLKOUT1(),.CLKOUT1B(),.CLKOUT2(),.CLKOUT2B(),
  .CLKOUT3(),.CLKOUT3B(),.CLKOUT4(),.CLKOUT5(),.CLKOUT6());
 BUFG feedback(.I(fb),.O(fb_buf));
 BUFG root(.I(raw),.O(root_clk));
endmodule
