// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef ZX81_TZX_IMAGE_H
#define ZX81_TZX_IMAGE_H
#include "media_reader.h"
#include "program_image.h"
#include <string.h>
namespace zx81_media {
inline uint32_t le32(const uint8_t *b){
    return uint32_t(b[0])|(uint32_t(b[1])<<8)|(uint32_t(b[2])<<16)|(uint32_t(b[3])<<24);
}
inline unsigned le16(const uint8_t *b){return unsigned(b[0])|(unsigned(b[1])<<8);}
// TZX 1.x block 0x19: the ZX80/81 ROM tape encoding uses bursts of
// 4 and 9 waves, with a much longer gap after each bit. Recognize
// standard symbol shapes rather than treating arbitrary tape data as bytes.
inline unsigned zx_symbol(const uint8_t *d,unsigned pulses){
    if(d[0]>3)return 0;
    unsigned count=0,gap=0;
    bool terminated=false;
    for(unsigned j=0;j<pulses;j++){
        unsigned t=le16(d+1+2*j);
        if(!t){terminated=true;continue;}
        if(terminated || gap)return 0;
        if(t>=2000 && t<=16000)gap=t;
        else if(t>=200 && t<=1200)++count;
        else return 0;
    }
    if(!gap)return 0;
    if(count==7 || count==8)return 1; // zero
    if(count==17 || count==18)return 2; // one
    return 0;
}
// At most 32 sequential, ordinary ROM blocks in the existing 16 KiB tape RAM.
// Endpoints are absolute exclusive offsets in that buffer.
struct TapeImage { unsigned count=0,total=0; uint16_t ends[32]={}; };
inline const char *tzx_programs(const Source &s,bool for80,uint8_t *out,unsigned limit,TapeImage &image){
    image=TapeImage{};
    uint8_t h[20];
    if(s.size>4u*1024u*1024u)return "TZX exceeds 4 MiB limit";
    if(!s.read(0,h,10)||memcmp(h,"ZXTape!\x1a",8)||h[8]!=1)
        return "Invalid or unsupported TZX header";
    uint64_t p=10;
    unsigned blocks=0;
    while(p<s.size){
        if(++blocks>4096)return "Too many TZX blocks";
        if(!s.read(p++,h,1))return "TZX block read failure";
        const unsigned id=h[0];
        uint64_t skip=0;
        unsigned header=0;
        switch(id){
        case 0x19: {
            if(image.count>=32)return "Too many TZX program blocks (maximum 32)";
            if(!s.read(p,h,4))return "Truncated TZX block length";
            const uint32_t n=le32(h);
            p+=4;
            if(n<14 || n>s.size-p || !s.read(p,h,14))return "Truncated TZX data block";
            const uint32_t bits=le32(h+8);
            const unsigned pulses=h[12],alphabet=h[13];
            if(le32(h+2)!=0 || alphabet!=2 || pulses<18 || pulses>32 || !bits || (bits&7))
                return "Unsupported TZX encoding (expected ZX80/81 ROM data)";
            const unsigned stride=1+2*pulses,byte_count=bits/8;
            const unsigned table_size=2*stride;
            if(uint64_t(14)+table_size+byte_count!=n)
                return "Invalid TZX symbol table/data length";
            uint8_t table[130];
            if(!s.read(p+14,table,table_size))return "TZX symbol table read failure";
            const unsigned a=zx_symbol(table,pulses),b=zx_symbol(table+stride,pulses);
            if(!a || !b || a==b)return "Unsupported TZX pulse timings";
            const bool flip=a==2;
            if(byte_count>limit+(for80?0u:127u) || byte_count<12)
                return "TZX program does not fit selected RAM";
            const uint64_t data=p+14+table_size;
            unsigned name=0;
            if(!for80){
                uint8_t filename[127];
                const unsigned k=byte_count<sizeof filename?byte_count:sizeof filename;
                if(!s.read(data,filename,k))return "TZX filename read failure";
                if(flip)for(unsigned j=0;j<k;++j)filename[j]^=0xff;
                name=zx81_image::filename_length(filename,k);
                if(!name || name>=byte_count)return "Invalid ZX81 TZX filename";
                for(unsigned j=0;j<name;++j)if(filename[j]&0x40)
                    return "Invalid ZX81 TZX filename";
            }
            const unsigned len=byte_count-name;
            if(len>limit || len<(for80?0x28u:0x74u))
                return "TZX program does not fit selected RAM";
            if(len>16383u-image.total)return "TZX programs exceed 16383-byte tape buffer";
            uint8_t *payload=out+image.total;
            if(!s.read(data+name,payload,len))return "TZX data read failure";
            if(flip)for(unsigned j=0;j<len;++j)payload[j]^=0xff;
            // Confirm saved RAM range matches the selected model; no Spectrum
            // images, arbitrary pulses, or accidental model mismatch.
            const unsigned end=le16(payload+(for80?10:11));
            if(end!=(for80?0x4000u:0x4009u)+len)
                return "TZX data is not a complete program for the selected ZX80/ZX81 model";
            image.total+=len;image.ends[image.count++]=uint16_t(image.total);
            p+=n;
            continue;
        }
        case 0x20: header=2;break; // silence
        case 0x21: case 0x30: header=1;break; // group/text length
        case 0x22: continue; // group end
        case 0x31: header=2;break; // timed message
        case 0x32: header=2;break; // archive info length
        case 0x33: header=1;break; // hardware info entries
        case 0x35: header=20;break; // custom info: 16-byte ID and DWORD length
        case 0x2b: header=4;break; // set signal level (ignored by byte loader)
        default: return "Unsupported TZX block (custom waveform or tape control)";
        }
        if(!s.read(p,h,header))return "Truncated TZX metadata";
        if(id==0x21 || id==0x30)skip=h[0];
        else if(id==0x31)skip=h[1];
        else if(id==0x32)skip=le16(h);
        else if(id==0x33)skip=3u*h[0];
        else if(id==0x35)skip=le32(h+16);
        else if(id==0x2b){
            skip=le32(h);if(skip!=1)return "Invalid TZX signal level block";
        }
        p+=header;
        if(skip>s.size-p)return "Truncated TZX metadata";
        p+=skip;
    }
    return image.count?nullptr:"No ZX80/ZX81 program in TZX";
}
// Single-block compatibility helper used by the existing parser tests/tools.
inline const char *tzx_program(const Source &s,bool for80,uint8_t *out,unsigned limit,unsigned &length){
    // Keep the old output-capacity contract for callers with a limit-sized buffer.
    uint8_t stage[16384]; TapeImage image;
    const char *error=tzx_programs(s,for80,stage,limit,image);
    length=0;
    if(error)return error;
    if(image.count!=1)return "Multiple blocks require sequential tape API";
    memcpy(out,stage,image.total);length=image.total;return nullptr;
}
}
#endif
