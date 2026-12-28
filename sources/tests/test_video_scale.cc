// SPDX-License-Identifier: GPL-3.0-or-later
// Exercise the exact recompiled SDK Video class with a mock pixel port and
// four fake DDR buffers. No board/ROM or FPGA toolchain is needed.
#include "video.h"
#include "videomode.h"
#include "trxcanvas.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <vector>
#include <map>

bool video_gateware_vic_scale() { return false; }
static const uint32_t BASE = 0x01C00000, STEP = 0x00100000;
static const uint32_t CROP = 24 * 640 + 32 * 2;
static uint32_t size32(unsigned w, unsigned h) { return (h << 16) | w; }

class Io : public CoreIo {
public:
    std::vector<uint8_t> ddr = std::vector<uint8_t>(0x1000000);
    uint8_t regs[512] = {};
    uint8_t rd(uint32_t reg) override { assert(reg < sizeof regs); return regs[reg]; }
    void wr(uint32_t reg, uint8_t v) override { assert(reg < sizeof regs); regs[reg] = v; }
    void ddr_write(uint32_t off, const void *p, uint32_t n) override {
        assert(off+n <= ddr.size()); memcpy(ddr.data()+off,p,n);
    }
    void ddr_read(uint32_t off, void *p, uint32_t n) override {
        assert(off+n <= ddr.size()); memcpy(p,ddr.data()+off,n);
    }
    void ddr_abs_read(uint32_t addr, void *p, uint32_t n) override {
        assert(addr >= 0x01000000); ddr_read(addr-0x01000000,p,n);
    }
    void rom_write(uint32_t, const void*, uint32_t) override {}
    void rom_read(uint32_t, void*, uint32_t) override {}
    void ram_write(uint32_t, const void*, uint32_t) override {}
    void ram_read(uint32_t, void*, uint32_t) override {}
    void stop(bool) override {}
    void mode_reset(bool) override {}
    uint32_t now_ms() override { return 0; }
    void delay_ms(uint32_t) override {}
    void delay_us(uint32_t) override {}
    uint16_t pixel(unsigned slot, unsigned x, unsigned y) {
        assert(slot<4 && x<320 && y<240);
        uint16_t col = 0;
        ddr_abs_read(BASE + slot*STEP + 2*(y*320+x), &col, sizeof col);
        return col;
    }
    void pattern(unsigned slot) {
        for (unsigned y=0; y<240; y++) {
            uint16_t line[320];
            for (unsigned x=0; x<320; x++)
                line[x] = x>=32 && x<288 && y>=24 && y<216
                         ? (uint16_t)((1+(x-32)+256*(y-24)) ^ (slot<<13))
                         : 0xFFFF;
            ddr_write(BASE-0x01000000+slot*STEP+y*640,line,sizeof line);
        }
    }
};

class Port : public PxPort {
public:
    std::map<uint32_t,uint32_t> val;
    void w32(uint32_t reg, uint32_t value) override { val[reg]=value; }
};

static VideoDesc desc() {
    VideoDesc d{};
    d.w=320; d.h=240; d.scale=3; d.x0=480; d.y0=180;
    d.fb_base=BASE; d.fb_stride=STEP; d.nbuf=4;
    d.reg_latest=0xc0; d.reg_seq=0xc1; d.reg_fb_base=0xc4; d.reg_fb_stride=0xc8;
    return d;
}

static void check(Port &p, Video &v, Io &io, int scale, int hdmi, int sys, unsigned slot) {
    const bool crop = scale != VID_SCALE_INTEGER;
    unsigned w=crop ? 256 : 320, h=crop ? 192 : 240;
    unsigned x=crop ? 32 : 0, y=crop ? 24 : 0;
    unsigned addr=BASE+slot*STEP+(crop?CROP:0);
    int ow,oh,px,py;
    video_layout_aspect(w,h,1,1,hdmi,sys,scale,0,0,&ow,&oh,&px,&py);
    assert(p.val[PX_SIZE]==size32(w,h));
    assert(p.val[PX_STRIDE]==640);
    assert(p.val[PX_OSIZE]==size32(ow,oh));
    assert(p.val[PX_POS]==size32(px,py));
    assert(p.val[PX_FRONT]==addr && p.val[PX_BACK]==addr);
    assert(!(addr&15));
    assert(v.front()==BASE+slot*STEP);
    assert(addr+(h-1)*640+w*2<=BASE+slot*STEP+320*240*2);
    int rx,ry,rw,rh,fw,fh;
    video_active_size(hdmi,sys,&fw,&fh);
    const TrxCanvas c=trx_canvas_for(fw,fh);
    assert(v.picture_rect(&rx,&ry,&rw,&rh));
    assert(rw==(ow+c.factor/2)/c.factor && rh==(oh+c.factor/2)/c.factor);
    // Sample every pixel: the native still is exactly the same source window.
    std::vector<uint16_t> image(w*h);
    assert(v.grab(image.data(),w,h));
    for(unsigned j=0;j<h;j++) for(unsigned i=0;i<w;i++)
        assert(image[j*w+i]==io.pixel(slot,x+i,y+j));
}

int main() {
    Io io;
    Port p;
    Video v(desc(),&p,&io);
    v.set_gateware(true);
    v.init();
    for(unsigned slot=0;slot<4;slot++) io.pattern(slot);
    v.set_mode(VID_HDMI_480_576,VID_SYS_NTSC60);
    v.show();
    // 640x480 Integer and Fit have the same output size; the source geometry
    // and addresses must still update when switching in both directions.
    check(p,v,io,VID_SCALE_INTEGER,VID_HDMI_480_576,VID_SYS_NTSC60,0);
    v.set_scale_mode(VID_SCALE_FIT);
    check(p,v,io,VID_SCALE_FIT,VID_HDMI_480_576,VID_SYS_NTSC60,0);
    v.set_scale_mode(VID_SCALE_INTEGER);
    check(p,v,io,VID_SCALE_INTEGER,VID_HDMI_480_576,VID_SYS_NTSC60,0);

    unsigned slot=0;
    for(int sys: {VID_SYS_PAL50,VID_SYS_NTSC60}) {
        for(int hdmi=0;hdmi<VID_HDMI_COUNT;hdmi++) {
            v.set_mode(hdmi,sys);
            for(int scale=0;scale<VID_SCALE_COUNT;scale++) {
                // Same pattern as setting Scale while the menu owns the layer.
                v.hide();
                v.set_scale_mode(scale);
                v.show();
                check(p,v,io,scale,hdmi,sys,slot);
                slot=(slot+1)&3;
                io.regs[0xc0]=0x80|slot; ++io.regs[0xc1];
                assert(v.poll());
                assert(p.val[PX_BACK]==BASE+slot*STEP+(scale?CROP:0));
                // Smoothing updates the register set, not the source crop.
                v.set_smoothing(true);
                check(p,v,io,scale,hdmi,sys,slot);
                v.set_smoothing(false);
            }
        }
    }
    // Other geometries remain generic: a different frame register map
    // cannot accidentally acquire the Sinclair crop even at 320x240.
    auto d=desc();d.reg_latest=0x44;d.reg_seq=0x45;
    Port other;
    Video ov(d,&other,&io);
    ov.set_gateware(true);ov.init();ov.set_mode(VID_HDMI_1080P,VID_SYS_PAL50);
    ov.set_scale_mode(VID_SCALE_FILL);ov.show();
    assert(other.val[PX_SIZE]==size32(320,240) && other.val[PX_FRONT]==BASE);
    puts("PASS: borderless Fit/Fill source window, Integer unchanged, mode changes, 4-buffer flips, stride, stills and smoothing");
}
