`timescale 1ns/1ps
module tb_zx81_io;
 reg clk=0,gclk=0; always #5 clk=~clk; always #9.615 gclk=~gclk;
 reg we=0,re=0; reg [16:0] addr=0; reg [7:0] wd=0;
 wire [7:0] rd; wire ack; wire [23:0] cfg;wire ready,w,dl; wire [4:0] pad1,pad2;wire [24:0] ia;
 wire [7:0] id,ik; wire auto_toggle,auto_run,rom8k; reg [7:0] auto_status=0; reg [7:0] q=0; reg [7:0] mem[0:16383];
 always @(posedge gclk) begin if(w && ik==0)mem[ia[13:0]]<=id; q<=mem[ia[13:0]]; end
 zx81_loader dut(.clk(clk),.gclk(gclk),.we(we),.re(re),.addr(addr),.wdata(wd),.rdata(rd),.ack(ack),
 .cfg(cfg),.ready(ready),.pad1(pad1),.pad2(pad2),.locked(1'b1),.guest_reset(1'b0),.tape_loaded(1'b0),.halted(1'b1),.pc_bus(16'd0),
 .ioctl_wr(w),.ioctl_addr(ia),.ioctl_dout(id),.ioctl_index(ik),.ioctl_download(dl),.rom_read(q),.rom8k(rom8k),.auto_toggle(auto_toggle),.auto_run(auto_run),.auto_status(auto_status));
 task write(input [16:0] a,input [7:0] d);
 begin @(negedge clk);addr=a;wd=d;we=1;@(negedge clk);we=0;
 while(!ack)@(negedge clk);@(negedge clk);end endtask
 task read(input [16:0] a,input [7:0] expected);
 begin @(negedge clk);addr=a;re=1;@(negedge clk);re=0;
 while(!ack)@(negedge clk);if(rd!==expected)$fatal(1,"register %h got %h expected %h",a,rd,expected);
 @(negedge clk);end endtask
 reg [63:0] keys=0; reg [15:0] ka=16'hffff;wire [4:0] kd;
 zx81_keys kbd(.clk(gclk),.keys(keys),.zx81(1'b1),.native_keys(1'b0),.addr(ka),.key_data(kd));
 initial begin
 repeat(8)@(negedge clk);
 if(cfg[3:2]!=3)$fatal(1,"mono default");
 write('h102,0);write('h100,'h00);write('h101,'h20);
 write('h104,'hA5);write('h104,'h5A);
 write('h100,0);write('h101,'h20);
 read('h104,'hA5);read('h104,'h5A);
 write('h108,'h10);if(cfg[7:0]!==8'h10)$fatal;
 write('h102,'h41);write('h100,0);write('h101,0);
 write('h105,1);if(!dl)$fatal;
 write('h104,'h99);write('h105,0);if(dl||ia!==1)$fatal;
 read('h10d,'h85);write('h116,1);read('h116,1);if(!rom8k)$fatal;
 write('h112,'h11);write('h113,'hff);write('h114,'h0a);write('h115,'hff);
 if(pad1!==5'h11||pad2!==5'h0a)$fatal(1,"pad register");
 read('h112,'h11);read('h113,0);read('h114,'h0a);read('h115,0);
 write('h10a,'h20);if(cfg[21]!==1)$fatal(1,"port swap config");
 write('h111,2);if(!auto_toggle||!auto_run)$fatal;
 auto_status=8'h81;repeat(4)@(negedge clk);read('h111,'h81);
 write('h111,1);if(!auto_toggle||!auto_run)$fatal(1,"busy autoload request changed");
 keys[10]=1;ka=16'hfdff;repeat(4)@(negedge gclk);
 if(kd!==5'b11110)$fatal(1,"A key incorrect");
 keys=0;keys[0]=1;ka=16'hfeff;repeat(4)@(negedge gclk);
 if(kd!==5'b11110)$fatal(1,"Delete shift incorrect");
 ka=16'hefff;#2;if(kd!==5'b11110)$fatal(1,"Delete zero incorrect");
 $display("PASS mailbox, ROM readback, tape download, ZX81 matrix");$finish;
 end
 initial begin #100000;$fatal(1,"timeout");end
endmodule
