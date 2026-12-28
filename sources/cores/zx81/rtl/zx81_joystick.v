// SPDX-License-Identifier: GPL-3.0-or-later
// A single Sinclair joystick, driven by the selected physical port and
// either USB pad. Host up/down/left/right/fire -> MiSTer right/left/down/up/fire.
module zx81_joystick(input [4:0] port1,port2,pad1,pad2,input swapped,
 output [4:0] physical,usb);
 wire [4:0] p=swapped ? port1 : port2;
 wire [4:0] u=pad1 | pad2;
 assign physical={p[4],p[0],p[1],p[2],p[3]};
 assign usb={u[4],u[0],u[1],u[2],u[3]};
endmodule
