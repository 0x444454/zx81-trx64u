`timescale 1ns/1ps
module tb_zx81_tape;
 reg clk=0;always #5 clk=~clk;
 reg reset=1,halt=1,basic81=1,ce=0,nM1=1;
 reg [15:0] addr=0;
 reg wr=0,dl=0;reg [24:0] ia=0;reg [7:0] idx=0,data=0;
 wire ready,loading,complete,we;wire [13:0] offset;wire [7:0] q,patch;
 zx81_tape dut(.clk(clk),.reset(reset),.halt(halt),.basic81(basic81),.ce_cpu_p(ce),.nM1(nM1),.addr(addr),
   .ioctl_wr(wr),.ioctl_download(dl),.ioctl_addr(ia),.ioctl_index(idx),.ioctl_dout(data),
   .tape_ready(ready),.loading(loading),.load_complete(complete),.write_en(we),.write_offset(offset),.write_data(q),.patch_data(patch));
 task tick;begin @(negedge clk);end endtask
 task put(input [24:0] a,input [7:0] d);begin ia=a;data=d;wr=1;tick;wr=0;tick;end endtask
 task fetch(input [15:0] a);begin addr=a;nM1=0;tick;nM1=1;tick;tick;end endtask
 task byte_out(input [7:0] expected,input [13:0] off);
 begin ce=1;tick;ce=0;if(!we||q!==expected||offset!==off)$fatal(1,"byte %h offset %h expected %h %h",q,offset,expected,off);
 repeat(4)tick;end endtask
 initial begin
 tick;reset=0;tick;
 idx=8'h81;put(0,2);put(1,3);put(2,0);put(3,5);put(4,0);
 idx=8'h41;dl=1;tick;
 put(0,8'h11);put(1,8'h22);put(2,8'h33);put(3,8'h44);put(4,8'h55);
 ia=5;dl=0;tick;tick;if(!ready)$fatal(1,"not ready");
 halt=0;fetch(16'h0347);if(!loading)$fatal;
 byte_out(8'h11,9);byte_out(8'h22,10);byte_out(8'h33,11);
 ce=1;tick;ce=0;addr=16'h0348;#1;if(patch!==8'h37)$fatal(1,"SCF missing");
 fetch(16'h0207);if(loading||!complete||!ready)$fatal(1,"block not completed");
 fetch(16'h0347);byte_out(8'h44,9);byte_out(8'h55,10);
 fetch(16'h0207);if(!complete||!ready)$fatal(1,"second block not completed");
 // Last block stays mounted; interrupted LOAD must not advance.
 fetch(16'h0347);byte_out(8'h44,9);fetch(16'h0207);if(complete)$fatal;
 fetch(16'h0347);byte_out(8'h44,9);byte_out(8'h55,10);fetch(16'h0207);if(!complete)$fatal;
 reset=1;tick;if(ready||loading||complete)$fatal;
 // Check ZX80 offsets and ROM patch return target.
 reset=0;halt=1;basic81=0;idx=8'h81;put(0,1);put(1,1);put(2,0);
 idx=8'h01;dl=1;tick;put(0,8'h76);ia=1;dl=0;tick;
 halt=0;fetch(16'h0207);byte_out(8'h76,0);addr=16'h020c;#1;if(patch!==8'h03)$fatal;
 fetch(16'h0203);if(!complete)$fatal;
 $display("PASS sequential tape: offsets, completion, next block, last repeat, interrupted load, ZX80");$finish;
 end
 initial begin #100000;$fatal(1,"timeout");end
endmodule
