// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef ZX81_SIDECAR_XML_H
#define ZX81_SIDECAR_XML_H
#include "media_reader.h"
#include <string.h>
namespace zx81_media {
// Bounded, non-recursive reader for Chroma Program Enhancement Creator
// version 1 files. No external entities, DTD, includes, or general XML
// interpretation. Description and computer metadata are ignored; values must be literal digits.
inline bool space(int c){return c==' '||c=='\t'||c=='\r'||c=='\n';}
inline bool ident(int c){return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'||c=='-'||c==':';}
struct Tag{
    char name[24];
    int code=-1,quantity=-1,index=-1;
    bool close=false,empty=false;
};
class Xml {
    Reader in;
    void ws(){while(space(in.peek()))in.get();}
    bool name(char *out,unsigned n){
        unsigned i=0;
        while(ident(in.peek())){
            if(i+1>=n)return false;
            out[i++]=char(in.get());
        }
        out[i]=0;return i!=0;
    }
    bool until(const char *end){
        unsigned i=0;
        for(int c;(c=in.get())>=0;){
            if(c==end[i]){if(!end[++i])return true;}
            else i=c==end[0]?1:0;
        }
        return false;
    }
public:
    explicit Xml(const Source &s):in(s){}
    bool begin(){
        if(in.peek()==0xef){if(in.get()!=0xef || in.get()!=0xbb || in.get()!=0xbf)return false;}
        return true;
    }
    bool tag(Tag &t){
        t=Tag{};
        for(;;){
            ws();if(in.get()!='<')return false;
            if(in.peek()=='?'){in.get();if(!until("?>"))return false;continue;}
            if(in.peek()=='!'){
                in.get();if(in.get()!='-'||in.get()!='-'||!until("-->"))return false;
                continue;
            }
            break;
        }
        if(in.peek()=='/'){in.get();t.close=true;}
        if(!name(t.name,sizeof t.name))return false;
        ws();
        if(t.close)return in.get()=='>';
        while(in.peek()!='>'){
            if(in.peek()=='/'){in.get();t.empty=true;return in.get()=='>';}
            char key[24];if(!name(key,sizeof key))return false;
            ws();if(in.get()!='=')return false;ws();
            const int quote=in.get();if(quote!='"'&&quote!='\'')return false;
            int *value=!strcmp(key,"code")?&t.code:!strcmp(key,"quantity")?&t.quantity:!strcmp(key,"index")?&t.index:nullptr;
            unsigned v=0,n=0;
            for(int c;(c=in.get())!=quote;){
                if(c<0 || c=='<')return false;
                if(value){
                    if(c<'0'||c>'9'||v>1000)return false;
                    v=v*10u+unsigned(c-'0');++n;
                }
            }
            if(value){if(*value!=-1 || !n || v>4096)return false;*value=int(v);}
            ws();
        }
        in.get();return true;
    }
    bool open(const char *n){
        Tag t;return tag(t)&&!t.close&&!t.empty&&!strcmp(t.name,n);
    }
    bool close(const char *n){
        Tag t;return tag(t)&&t.close&&!strcmp(t.name,n);
    }
    bool metadata(const Tag &t){
        if(t.empty)return true;
        while(in.peek()>=0&&in.peek()!='<')in.get();
        return close(t.name);
    }
    bool number(const char *n,unsigned limit,unsigned &v){
        if(!open(n))return false;
        ws();v=0;unsigned k=0;
        while(in.peek()>='0'&&in.peek()<='9'){
            if(v>limit || k>=10)return false;
            v=v*10u+unsigned(in.get()-'0');++k;
        }
        return k && v<=limit && close(n);
    }
    bool literal_one(const char *n){
        ws();return in.get()=='1' && close(n);
    }
    bool pixels(unsigned &v){
        ws();v=0;
        for(unsigned j=0;j<8;j++){
            const int c=in.get();if(c!='0'&&c!='1')return false;
            v=(v<<1)|unsigned(c-'0');
        }
        return close("line");
    }
    bool done(){
        for(;;){
            ws();if(in.eof())return true;
            if(in.get()!='<')return false;
            const int c=in.get();
            if(c=='?'){if(!until("?>"))return false;}
            else if(c=='!'){if(in.get()!='-'||in.get()!='-'||!until("-->"))return false;}
            else return false;
        }
    }
};
inline bool color_fields(Xml &x,const char *end,unsigned &color){
    unsigned c=0,b=0;
    if(!x.number("colour",7,c)||!x.number("bright",1,b)||!x.close(end))return false;
    color=c|(b<<3);return true;
}
inline bool color(Xml &x,const char *name,unsigned &v){
    return x.open(name)&&color_fields(x,name,v);
}
// .col version 1 indexes a packed 128-character (64 normal/64 inverse)
// table; .chr version 1 uses actual Sinclair character codes 0..63 and
// 128..191. The video logic selects high nibble for paper, low for ink.
// An XML inverse glyph describes visible bits; QS RAM is read before
// Sinclair inversion, so invert its bits on writing that bank.
inline const char *sidecar_xml(const Source &s,bool colours,const uint8_t *romfont,uint8_t *out,unsigned &len){
    len=0;
    if(!s.size||s.size>512u*1024u)return "XML sidecar exceeds 512 KiB limit";
    if(!colours&&!romfont)return "ZX81 ROM font unavailable";
    if(colours){memset(out,0xf0,1024);out[1024]=15;}
    else {memcpy(out,romfont,512);memcpy(out+512,romfont,512);}
    Xml x(s);
    Tag t;
    const char *root=colours?"colourisation":"definition";
    const char *err=colours?"Invalid colourisation XML":"Invalid character definition XML";
    if(!x.begin()||!x.open(root))return err;
    bool ver=false,border=false;
    unsigned entries=0;
    for(;;){
        if(!x.tag(t))return err;
        if(t.close){if(strcmp(t.name,root))return err;break;}
        if(!strcmp(t.name,"description")||!strcmp(t.name,"computer")){
            if(!x.metadata(t))return err;
        }else if(!strcmp(t.name,"version")){
            // version is already opened, read one literal digit.
            if(ver||t.empty)return err;
            // only version 1 is supported; read its text using a dedicated leaf.
            // Re-use the same strict leaf-value reader below.
            if(!x.literal_one("version"))return "Unsupported sidecar XML version";
            ver=true;
        }else if(!strcmp(t.name,"border")&&colours){
            unsigned c;
            if(border||t.empty||!color_fields(x,"border",c))return err;
            out[1024]=uint8_t(c);border=true;
        }else if(!strcmp(t.name,"entry")){
            if(t.empty||t.code<0||++entries>1024)return err;
            int code=t.code;
            if(!colours){
                if(code>=128&&code<=191)code-=64;
                else if(code>=64)return err;
            }
            const unsigned qty=t.quantity<0?1u:unsigned(t.quantity);
            if(code>=128||!qty||qty>128u-unsigned(code))return err;
            uint8_t rows[8];unsigned seen=0;
            for(unsigned j=0;j<8;++j){
                Tag l;unsigned value=0;
                if(!x.tag(l)||l.close||l.empty||strcmp(l.name,"line")||l.index<0||l.index>=8||(seen&(1u<<l.index)))return err;
                if(colours){
                    unsigned paper,ink;
                    if(!color(x,"paper",paper)||!color(x,"ink",ink)||!x.close("line"))return err;
                    value=(paper<<4)|ink;
                }else if(!x.pixels(value))return err;
                rows[l.index]=uint8_t(value);seen|=1u<<l.index;
            }
            if(!x.close("entry"))return err;
            for(unsigned k=unsigned(code);k<unsigned(code)+qty;++k)
                for(unsigned j=0;j<8;++j)
                    out[k*8+j]=uint8_t(rows[j]^(!colours && k>=64?0xff:0));
        }else return err;
    }
    if(!ver||!entries||!x.done())return err;
    len=colours?1025:1024;
    return nullptr;
}
inline bool looks_xml(const Source &s){
    if(s.size>512u*1024u)return false;
    Reader in(s);
    if(in.peek()==0xef){
        if(in.get()!=0xef||in.get()!=0xbb||in.get()!=0xbf)return false;
    }
    while(space(in.peek()))in.get();
    if(in.get()!='<')return false;
    int c=in.peek();
    // XML declaration, comment, document type (the parser refuses it),
    // or the two expected root element names.
    if(c=='?'){
        const char *decl="?xml";for(;*decl;++decl)if(in.get()!=*decl)return false;
        return space(in.peek());
    }
    if(c=='!'){
        in.get();return in.peek()=='-'||in.peek()=='D'; // comment or DTD (rejected)
    }
    const char *root=c=='c'?"colourisation":c=='d'?"definition":nullptr;
    if(!root)return false;
    for(;*root;++root)if(in.get()!=*root)return false;
    c=in.peek();return c=='>'||space(c);
}
}
#endif
