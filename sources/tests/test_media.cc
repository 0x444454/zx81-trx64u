// SPDX-License-Identifier: GPL-3.0-or-later
#include "../cores/zx81/app/lib/tzx_image.h"
#include "../cores/zx81/app/lib/sidecar_xml.h"
#include <assert.h>
#include <stdio.h>
#include <string>
#include <vector>
#include <fstream>
#include <iterator>
#include <random>
using namespace zx81_media;
using Bytes=std::vector<uint8_t>;
static bool read_mem(void *ctx,uint64_t off,void *dest,uint32_t count){
    auto &b=*static_cast<Bytes*>(ctx);
    if(off>b.size()||count>b.size()-off)return false;
    memcpy(dest,b.data()+off,count);return true;
}
static Source src(Bytes &b){return {&b,b.size(),read_mem};}
static Bytes bytes(const std::string&s){return Bytes(s.begin(),s.end());}
static Bytes read_file(const char *path){
    std::ifstream f(path,std::ios::binary);assert(f);
    return Bytes(std::istreambuf_iterator<char>(f),{});
}
static void w16(Bytes&b,unsigned v){b.push_back(v);b.push_back(v>>8);}
static void w32(Bytes&b,uint32_t v){w16(b,v);w16(b,v>>16);}
static void symbol(Bytes&b,unsigned waves){
    b.push_back(3);
    for(unsigned j=0;j<18;++j)w16(b,j==waves*2-1?4689:j<waves*2-1?530:0);
}
static Bytes tzx(Bytes data,bool swap){
    // TZX 1.20 header, text, one ROM-compatible generalized data block,
    // a final pause; table order can legally be reversed.
    Bytes b={'Z','X','T','a','p','e','!',0x1a,1,20,0x30,3,'A','B','C',0x19};
    w32(b,14+2*37+data.size());w16(b,1000);w32(b,0);b.push_back(0);b.push_back(0);
    w32(b,data.size()*8);b.push_back(18);b.push_back(2);
    symbol(b,swap?9:4);symbol(b,swap?4:9);
    for(auto x:data)b.push_back(swap?x^0xff:x);
    b.push_back(0x20);w16(b,1000);
    return b;
}
static Bytes program(bool for80,unsigned n){
    Bytes b(n);for(unsigned i=0;i<n;++i)b[i]=uint8_t(i*73+23);
    unsigned end=(for80?0x4000:0x4009)+n,ptr=for80?10:11;
    b[ptr]=end;b[ptr+1]=end>>8;return b;
}
static std::string lines(const char *pattern,bool colours){
    std::string a;
    for(unsigned i=0;i<8;++i){
        a+="<line index='"+std::to_string(i)+"'>";
        if(colours)a+="<paper><colour>4</colour><bright>1</bright></paper><ink><colour>2</colour><bright>0</bright></ink>";
        else a+=pattern;
        a+="</line>";
    }
    return a;
}
static std::string col_doc(){
    return "<?xml version='1.0'?>\r\n<colourisation><!-- test --><version>1</version><description>ignore &amp; data</description><computer>ZX81</computer><border><colour>1</colour><bright>1</bright></border><entry quantity='128' code='0'>"
        +lines("",true)+"</entry><entry code='64' quantity='1'>"+lines("",true)+"</entry></colourisation>\n";
}
static std::string chr_doc(){
    return "<definition><version>1</version><computer>ZX81</computer><entry code='08'>"+lines("00110011",false)+"</entry><entry code='128'>"+lines("10101010",false)+"</entry></definition>";
}
int main(int argc,char**argv){
    uint8_t out[16384],font[512];
    for(unsigned j=0;j<512;++j)font[j]=uint8_t(j*17+3);
    unsigned len=0;
    // Optional local file inspection: no user ROM/game files in the archive.
    if(argc>=3){
        Bytes b=read_file(argv[2]);const std::string mode=argv[1];
        const char *err=nullptr;
        if(mode=="--col")err=sidecar_xml(src(b),true,nullptr,out,len);
        else if(mode=="--chr"&&argc==4){
            Bytes rom=read_file(argv[3]);assert(rom.size()==8192);
            err=sidecar_xml(src(b),false,rom.data()+0x1e00,out,len);
        }else if(mode=="--tzx-all"){
            TapeImage image{};err=tzx_programs(src(b),false,out,16375,image);
            if(!err){printf("%u blocks:",image.count);unsigned last=0;for(unsigned i=0;i<image.count;i++){printf(" %u",image.ends[i]-last);last=image.ends[i];}puts("");return 0;}
        }else if(mode=="--tzx81"||mode=="--tzx80")
            err=tzx_program(src(b),mode=="--tzx80",out,16375,len);
        else if(mode=="--p-to-tzx"){
            const unsigned e=le16(b.data()+11);
            assert(b.size()>=0x74&&e==0x4009+b.size());
            b.insert(b.begin(),{0x26,0xA7});b=tzx(b,false);
            fwrite(b.data(),1,b.size(),stdout);return 0;
        }else {fprintf(stderr,"bad arguments\n");return 2;}
        if(err){fprintf(stderr,"%s\n",err);return 1;}
        fwrite(out,1,len,stdout);return 0;
    }
    for(bool for80:{false,true})for(bool swap:{false,true}){
        Bytes payload=program(for80,512),data=payload;
        if(!for80)data.insert(data.begin(),{0x26,0xA7});
        Bytes z=tzx(data,swap);
        assert(!tzx_program(src(z),for80,out,1024,len)&&len==payload.size()&&!memcmp(out,payload.data(),len));
        assert(tzx_program(src(z),!for80,out,1024,len));
        assert(tzx_program(src(z),for80,out,128,len));
        // Invalid pulse table, partial byte count, metadata length and repeated program.
        Bytes q=z;q[15]=0x10;assert(tzx_program(src(q),for80,out,1024,len));
        q=z;q[28]|=1;assert(tzx_program(src(q),for80,out,1024,len));
        q=z;q[34]=255;assert(tzx_program(src(q),for80,out,1024,len));
        q=z;q.insert(q.end(),z.begin()+15,z.end()-3);assert(tzx_program(src(q),for80,out,1024,len));
        TapeImage image{};
        assert(!tzx_programs(src(q),for80,out,1024,image) && image.count==2 && image.total==1024 && image.ends[0]==512 && image.ends[1]==1024);
        assert(!memcmp(out,payload.data(),512)&&!memcmp(out+512,payload.data(),512));
        for(size_t n=0;n<z.size()-3;++n){q.assign(z.begin(),z.begin()+n);assert(tzx_program(src(q),for80,out,1024,len));}
    }
    auto good=col_doc();auto cg=bytes(good);
    assert(looks_xml(src(cg)));
    assert(!sidecar_xml(src(cg),true,nullptr,out,len)&&len==1025);
    for(unsigned j=0;j<1024;++j)assert(out[j]==0xc2);
    assert(out[1024]==9);
    // A binary color image beginning with the byte '<' is not XML.
    Bytes raw(1024,0x3c);assert(!looks_xml(src(raw)));
    auto ch=chr_doc();Bytes cb=bytes(ch);
    assert(!sidecar_xml(src(cb),false,font,out,len)&&len==1024);
    for(unsigned j=0;j<8;++j){assert(out[8*8+j]==0x33);assert(out[512+j]==0x55);}
    assert(out[1]==font[1]&&out[513+8]==font[9]);
    assert(sidecar_xml(src(cb),false,nullptr,out,len));
    for(std::string bad:{"<!DOCTYPE definition SYSTEM 'file:///etc/passwd'>"+ch,
        std::string("<definition><version>2</version></definition>"),
        std::string("<definition><version>1</version><entry code='999'></entry></definition>"),
        std::string("<definition><version>1</version><entry code='0'><line index='9'>00000000</line></entry></definition>")}){
        Bytes b=bytes(bad);assert(sidecar_xml(src(b),false,font,out,len));
    }
    // Only plain leaf metadata is accepted; nested elements and DTDs remain invalid.
    auto nested=bytes(good.substr(0,good.find("<computer>"))+"<computer><model>ZX81</model></computer>"+good.substr(good.find("</computer>")+11));
    assert(sidecar_xml(src(nested),true,nullptr,out,len));
    for(size_t n=0;n<cb.size();++n){Bytes b(cb.begin(),cb.begin()+n);assert(sidecar_xml(src(b),false,font,out,len));}
    std::mt19937 rng(7753);
    for(unsigned i=0;i<4000;++i){Bytes b(i%1024);for(auto &x:b)x=uint8_t(rng());
        (void)sidecar_xml(src(b),true,nullptr,out,len);(void)tzx_program(src(b),false,out,1024,len);
    }
    puts("PASS: ZX80/ZX81 TZX data, symbol order, model/size checks; Chroma XML and QS inverse/ROM defaults; malformed, truncated and random input");
}
