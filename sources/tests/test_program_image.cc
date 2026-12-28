// SPDX-License-Identifier: GPL-3.0-or-later
#include "../cores/zx81/app/lib/program_image.h"
#include <assert.h>
#include <stdio.h>
int main(){
    using namespace zx81_image;
    assert(p81("/usb0/example.P81"));
    assert(p81("example.p81"));
    assert(!p81("name.p81/other.p"));
    assert(!p81("name.81") && !p81("name.p81x"));
    uint8_t header[128]={};
    header[0]=0x80;
    assert(filename_length(header,1)==1);
    header[0]=0x26;header[1]=0xA7;
    assert(filename_length(header,2)==2);
    header[1]=0;header[127]=0x80;
    assert(filename_length(header,128)==0);
    header[126]=0x80;
    assert(filename_length(header,127)==127);
    assert(filename_length(header,0)==0);
    uint8_t image[256]={};
    // Program starts $407D, D_FILE and no-autostart marker at $4089.
    image[3]=0x89;image[4]=0x40;image[0x20]=0x89;image[0x21]=0x40;
    image[0x80]=0x76;
    assert(zx81_needs_run(image,sizeof image));
    image[0x20]=0x7d; // Valid saved program start: do not send RUN.
    assert(!zx81_needs_run(image,sizeof image));
    image[0x20]=0x89;
    assert(!zx81_needs_run(image,0x70));
    image[3]=0xff;image[4]=0xff;
    assert(!zx81_needs_run(image,sizeof image));
    puts("PASS: P81 filenames and ZX81 autostart detection");
}
