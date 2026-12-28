// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef ZX81_MEDIA_READER_H
#define ZX81_MEDIA_READER_H
#include <stdint.h>
namespace zx81_media {
struct Source {
    void *ctx;
    uint64_t size;
    bool (*read_at)(void *,uint64_t,void *,uint32_t);
    bool read(uint64_t pos,void *dest,uint32_t n) const {
        return pos<=size && n<=size-pos && (!n || read_at(ctx,pos,dest,n));
    }
};
// Small read cache for streaming XML. No heap or unbounded recursion.
class Reader {
    const Source &src;
    uint64_t pos=0,base=0;
    unsigned used=0;
    uint8_t buf[512];
    bool bad=false;
public:
    explicit Reader(const Source &s):src(s){}
    int peek(){
        if(bad || pos>=src.size)return -1;
        if(pos<base || pos-base>=used){
            base=pos;const uint64_t left=src.size-pos;
            used=left<sizeof buf?unsigned(left):sizeof buf;
            if(!src.read(base,buf,used)){bad=true;return -1;}
        }
        return buf[unsigned(pos-base)];
    }
    int get(){int c=peek();if(c>=0)++pos;return c;}
    bool eof(){return !bad && pos==src.size;}
};
}
#endif
