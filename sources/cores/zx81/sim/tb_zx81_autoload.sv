`timescale 1ns/1ps
module tb_zx81_autoload;
 reg clk=0; always #5 clk=~clk;
 reg reset=0,halt=1,zx81=1,tape_ready=1,request_toggle=0,request_run=0;
 reg nM1=1,loading=0,load_complete=0;
 reg [15:0] addr=0;
 wire active;wire [63:0] keys;wire [7:0] result;
 wire patch;wire [7:0] patch_data;
 zx81_autoload #(.GAP_TICKS(4),.TIMEOUT_TICKS(300)) dut(
   .clk(clk),.reset(reset),.halt(halt),.zx81(zx81),.tape_ready(tape_ready),
   .request_toggle(request_toggle),.request_run(request_run),.nM1(nM1),.addr(addr),
   .loading(loading),.load_complete(load_complete),.active(active),.key_mask(keys),.result(result),.zx80_patch(patch),.zx80_patch_data(patch_data));
 task tick(input integer n);repeat(n)@(negedge clk);endtask
 task fetch(input [15:0] a);
 begin addr=a;nM1=0;tick(1);nM1=1;tick(1);end endtask
 task check_key(input [63:0] k);
 begin if(keys!==k)$fatal(1,"key mismatch: %h expected %h",keys,k);end endtask
 task request(input bit r);
 begin request_run=r;request_toggle=~request_toggle;tick(6);if(!active)$fatal(1,"request not accepted");end endtask
 task patch_byte(input [15:0] a,input [7:0] b);
 begin addr=a; #1; if(!patch||patch_data!==b)$fatal(1,"ZX80 patch %h: %h != %h",a,patch_data,b); tick(1); end endtask
 task zx80_read_key(input [15:0] bc,input [7:0] phase);
 begin
   fetch(16'h031d); if(result!==phase)$fatal(1,"ZX80 phase %h != %h",result,phase);
   check_key(0); addr=16'h013f;#1;if(patch)$fatal(1,"overlay before editor calls keyboard");
   fetch(16'h0323); // an unrelated return cannot acknowledge an unarmed call
   if(result!==phase)$fatal(1,"unarmed keyboard return accepted");
   fetch(16'h0320);
   patch_byte(16'h013f,8'h01); patch_byte(16'h0140,bc[7:0]); patch_byte(16'h0141,bc[15:8]);
   patch_byte(16'h0142,8'h11); patch_byte(16'h0143,0); patch_byte(16'h0144,0);
   patch_byte(16'h0145,8'h21); patch_byte(16'h0146,8'h22); patch_byte(16'h0147,8'h40);
   patch_byte(16'h0148,8'haf); patch_byte(16'h0149,8'hc9);
   addr=16'h0207;#1;if(patch)$fatal(1,"overlay outside keyboard routine");
   fetch(16'h0323); addr=16'h013f;#1;if(patch)$fatal(1,"overlay left active after RET");
 end endtask
 task gap_prompt;
 begin fetch(zx81?16'h04c1:16'h031d);tick(5);end endtask
 task accept;
 begin fetch(zx81?16'h04df:16'h034d);check_key(0);end endtask
 task loaded;
 begin loading=1;tick(3);load_complete=1;loading=0;tick(3);end endtask
 task pulse_reset;
 begin reset=1;tick(5);reset=0;tick(5);end endtask
 initial begin
 tick(4);request(0); // standard ZX81 saved auto-start
 tick(350);if(!active)$fatal(1,"timeout while menu frozen");
 halt=0;gap_prompt();check_key(64'd1<<34);accept();
 gap_prompt();check_key((64'd1<<15)|(64'd1<<41));accept();
 gap_prompt();check_key((64'd1<<15)|(64'd1<<41));accept();
 gap_prompt();check_key(64'd1<<1);accept();loaded();
 if(active || result!==8'h01)$fatal(1,"ZX81 auto-start completion");
 halt=1;request(1);halt=0; // ZX81 BASIC without saved auto-start
 gap_prompt();check_key(64'd1<<34);accept();
 gap_prompt();check_key((64'd1<<15)|(64'd1<<41));accept();
 gap_prompt();check_key((64'd1<<15)|(64'd1<<41));accept();
 gap_prompt();check_key(64'd1<<1);accept();loaded();
 gap_prompt();check_key(64'd1<<17);accept();
 gap_prompt();check_key(64'd1<<1);accept();
 if(active || result!==8'h01)$fatal(1,"ZX81 LOAD/RUN completion");
 halt=1;zx81=0;request(1);halt=0;
 zx80_read_key(16'hfbfb,8'h82);
 zx80_read_key(16'hfdbf,8'h85);loaded();
 zx80_read_key(16'heffb,8'h84);
 zx80_read_key(16'hfdbf,8'h86);
 if(active || result!==8'h01)$fatal(1,"ZX80 LOAD/RUN completion");
 halt=1;request(1);pulse_reset();
 if(active || result!==8'h03)$fatal(1,"reset did not cancel");
 halt=1;request(1);halt=0;tick(305);
 if(active || result!==8'h11 || keys!==0 || patch)$fatal(1,"timeout did not release keys");
 halt=1;request(1);halt=0;
 zx80_read_key(16'hfbfb,8'h82);
 zx80_read_key(16'hfdbf,8'h85);
 loading=1;tick(3);load_complete=0;loading=0;tick(3);
 if(active || result!==8'h03)$fatal(1,"incomplete LOAD not reported");
 halt=1;request(1);halt=0;fetch(16'h031d);fetch(16'h0320);
 addr=16'h013f;#1;if(!patch)$fatal(1,"missing overlay");
 halt=1;tick(350);if(!patch||!active)$fatal(1,"overlay lost during freeze");
 halt=0;tick(305);if(active||patch||result!==8'h12)$fatal(1,"ZX80 timeout must remove overlay");
 // After an automatic operation ends manual operation has the original ROM.
 addr=16'h013f;#1;if(patch)$fatal(1,"manual LOAD intercepted");
 $display("PASS ZX81 and ZX80 autoload sequencing, freeze, reset, timeout, incomplete load");
 $finish;
 end
 initial begin #20000;$fatal(1,"simulation timeout");end
endmodule
