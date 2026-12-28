// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef ZX81_PROGRAM_IMAGE_H
#define ZX81_PROGRAM_IMAGE_H
#include <stdint.h>
#include <stddef.h>
namespace zx81_image {
inline char lower(char c){return c>='A' && c<='Z'?char(c-'A'+'a'):c;}
inline bool ext_is(const char *path,const char *wanted){
    const char *ext=nullptr;
    for(;*path;++path){
        if(*path=='/' || *path=='\\')ext=nullptr;
        else if(*path=='.')ext=path;
    }
    if(!ext)return false;
    while(*ext && *wanted && lower(*ext)==lower(*wanted)){++ext;++wanted;}
    return !*ext && !*wanted;
}
inline bool p81(const char *path){return ext_is(path,".p81");}
// .p81 prefixes 1..127 ZX81 character codes, bit 7 set on the last.
// Scan only the bounded filename window; zero indicates malformed header.
inline unsigned filename_length(const uint8_t *data,unsigned n){
    if(n>127)n=127;
    for(unsigned i=0;i<n;i++)if(data[i]&0x80)return i+1;
    return 0;
}
inline unsigned word(const uint8_t *p){return unsigned(p[0])|(unsigned(p[1])<<8);}
// Check the original ZX80 editor call, its decoder and the three key table
// entries used by the gateware. Alternative ROMs with incompatible editor
// layouts can still boot and use the manual tape path. No ROM data is bundled.
inline bool zx80_editor_compatible(const uint8_t *r,unsigned n){
    return n==4096 && r[0x31d]==0xcd && word(r+0x31e)==0x05c2 &&
           r[0x320]==0xcd && word(r+0x321)==0x013f &&
           r[0x323]==0xcb && r[0x324]==0x28 &&
           r[0x325]==0x9f && r[0x326]==0xf6 && r[0x327]==0x26 &&
           r[0x076]==0x3c && r[0x078]==0x37 && r[0x089]==0x76;
}
// An ordinary ZX81 image from $4009 carries D_FILE at $400C and
// NXTLIN at $4029. A saved next BASIC line is already an autostart:
// don't send RUN to a program that is about to start itself. If the
// pointers are unusual, leave the ROM's native load behavior alone.
inline bool zx81_needs_run(const uint8_t *data,unsigned n){
    if(n<0x74)return false;
    const unsigned dfile=word(data+3),next=word(data+0x20);
    const unsigned first=0x407d;
    if(dfile<=first || dfile>=0x4009u+n)return false;
    // The standard non-autostart case points at the display-file marker.
    // ROM NEXT-LINE also stops on a character whose upper two bits are
    // nonzero; support another such marker if the byte is inside the image.
    return next==dfile ||
           (next>=0x4009u && next<0x4009u+n && (data[next-0x4009u]&0xc0));
}
}
#endif
