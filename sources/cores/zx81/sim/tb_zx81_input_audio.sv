`timescale 1ns/1ps
module tb_zx81_input_audio;
 reg clk=0; always #5 clk=~clk;
 reg [63:0] keys=0;
 reg zx81=1,native_keys=0;
 reg [15:0] addr=16'hffff;
 wire [4:0] data;
 zx81_keys kbd(.clk(clk),.keys(keys),.zx81(zx81),.native_keys(native_keys),.addr(addr),.key_data(data));
 function [63:0] k(input integer bitno); k=64'd1<<bitno; endfunction
 // Expected set of pressed Sinclair (row*5+column) keys; all other keys must be released.
 function [39:0] z(input integer row,col); z=40'd1<<(row*5+col); endfunction
 task check(input [63:0] mask,input [39:0] expected);
 integer row;
 begin
   keys=mask;repeat(4)@(negedge clk);
   for(row=0;row<8;row=row+1) begin
     addr=16'hffff ^ (16'h0100<<row);#1;
     if(data!==~expected[row*5+:5])
       $fatal(1,"ZX%0d native=%b mask=%h row=%d got=%b expected=%b",zx81?81:80,native_keys,mask,row,data,~expected[row*5+:5]);
   end
   addr=16'hffff;#1;if(data!==5'h1f)$fatal;
 end
 endtask
 localparam [39:0] SHIFT=40'd1;
 reg [9:0] l=0,r=0;reg [1:0] mix=0;wire [9:0] lo,ro;
 zx81_stereo stereo(.left(l),.right(r),.mix(mix),.out_l(lo),.out_r(ro));
 task audio(input [9:0] a,b,input [1:0] mode,input [9:0] a2,b2);
 begin l=a;r=b;mix=mode;#1;if(lo!==a2||ro!==b2)$fatal(1,"mix %d %d,%d != %d,%d",mode,lo,ro,a2,b2);end
 endtask
 reg [4:0] p1=0,p2=0,u1=0,u2=0;reg swap=0;wire [4:0] phys,usb;
 zx81_joystick joystick(.port1(p1),.port2(p2),.pad1(u1),.pad2(u2),.swapped(swap),.physical(phys),.usb(usb));
 initial begin
   check(0,0);
   check(k(10),z(1,0)); // A
   check(k(15)|k(10),z(1,0)); // uppercase A, no shifted BASIC token
   check(k(56),z(3,0));check(k(59),z(3,1));
   check(k(15),0);check(k(61),SHIFT);check(k(61)|k(59),SHIFT|z(3,1)); // native AND
   check(k(15)|k(59),SHIFT|z(5,0)); // quote on ZX81
   check(k(52)|k(59),SHIFT|z(5,0)); // both shifts
   check(k(15)|k(11),SHIFT|z(5,3)); // $
   check(k(15)|k(27),SHIFT|z(5,2));check(k(15)|k(32),SHIFT|z(5,1)); // parentheses
   check(k(40),SHIFT|z(6,2));check(k(43),SHIFT|z(6,3)); // + and -
   check(k(49),SHIFT|z(7,4));check(k(53),SHIFT|z(6,1)); // * and =
   check(k(55),SHIFT|z(0,4));check(k(15)|k(55),SHIFT|z(0,3)); // / and ?
   check(k(50),SHIFT|z(0,2));check(k(45),SHIFT|z(0,1)); // ; and :
   check(k(47),SHIFT|z(7,1));check(k(44),z(7,1));
   check(k(15)|k(47),SHIFT|z(7,3));check(k(15)|k(44),SHIFT|z(7,2));
   check(k(48),SHIFT|z(7,0)); // pound
   check(k(15)|k(56),0);check(k(15)|k(8),0);check(k(46),0); // unsupported ! # @
   check(k(0),SHIFT|z(4,0));check(k(63),SHIFT|z(7,0));
   check(k(2),SHIFT|z(4,2));check(k(15)|k(2),SHIFT|z(3,4));
   check(k(7),SHIFT|z(4,4));check(k(15)|k(7),SHIFT|z(4,3));
   check(k(61)|k(41),SHIFT|z(5,0)); // native quote
   native_keys=1;check(k(15)|k(41),SHIFT|z(5,0)); // autoload quote
   check(k(34),z(6,3));check(k(1),z(6,0));check(k(17),z(2,3)); // LOAD/ENTER/RUN
   native_keys=0;zx81=0;
   check(k(15)|k(59),SHIFT|z(5,4)); // ZX80 quote on Y
   check(k(49),SHIFT|z(5,0)); // ZX80 * on P
   check(k(61)|k(41),SHIFT|z(5,0));
   check(k(47),SHIFT|z(7,1));check(k(15)|k(11),SHIFT|z(5,3));
   check(k(15)|k(27),SHIFT|z(5,2));check(k(15)|k(32),SHIFT|z(5,1));
   native_keys=1;check(k(9),z(2,1));check(k(1),z(6,0));check(k(17),z(2,3)); // ZX80 auto
   p1=5'b00001;p2=5'b10010;u1=5'b00100;u2=5'b01000;#1;
   if(phys!==5'b10100||usb!==5'b00011)$fatal(1,"normal or USB joystick");
   swap=1;#1;if(phys!==5'b01000||usb!==5'b00011)$fatal(1,"swapped joystick");
   audio(800,0,0,800,0);audio(800,0,1,700,100);audio(800,0,2,600,200);audio(800,0,3,400,400);
   audio(0,800,1,100,700);audio(0,800,2,200,600);audio(1023,1023,3,1023,1023);
   audio(1023,1023,1,1023,1023);audio(1023,1023,2,1023,1023);audio(1,0,3,0,0);
   $display("PASS ZX80/81 symbolic/native keyboard, autoload chords, physical/USB joystick routing, stereo mix");$finish;
 end
 initial begin #100000;$fatal(1,"timeout");end
endmodule
