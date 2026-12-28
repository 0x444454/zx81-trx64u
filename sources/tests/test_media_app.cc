// SPDX-License-Identifier: GPL-3.0-or-later
// Native host-side integration test with mocked SDK file, setting and mailbox
// services. The target build still uses the real SDK and FPGA.
#include "../cores/zx81/app/lib/zx81.cc"
#include <assert.h>
#include <stdlib.h>
#include <map>
#include <string>
#include <vector>
#include <fstream>
#include <iterator>
using Bytes=std::vector<uint8_t>;
struct SvcFile { const Bytes *b; };
static std::map<std::string,Bytes> files;
static unsigned allocs=0,opened=0;
static uint8_t regs[512];
static std::map<unsigned,Bytes> uploaded;
static unsigned writes=0;
static int selected=0,model=0;
static bool setting_write_ok=true,setting_changes=true;
static std::string choice80="Default",choice81="Default";
static uint8_t rom_mem[16384];
static unsigned pos=0;
static SvcFile *mock_open(const char *path,bool rw){
    assert(!rw);auto f=files.find(path);
    if(f==files.end())return nullptr;
    ++opened;return new SvcFile{&f->second};
}
static void mock_close(SvcFile*f){--opened;delete f;}
static uint64_t mock_size(SvcFile*f){return f->b->size();}
static bool mock_read(SvcFile*f,uint64_t off,void *p,uint32_t n){
    if(off>f->b->size()||n>f->b->size()-off)return false;
    memcpy(p,f->b->data()+off,n);return true;
}
static int mock_list(const char*dir,SvcFsEntryLong *out,int max){
    std::string prefix=std::string(dir)+"/";
    int count=0;
    for(const auto &e:files){
        if(e.first.find(prefix)!=0)continue;
        if(max<=0){++count;continue;}
        if(count==max)break;
        auto&f=out[count++];f=SvcFsEntryLong{};
        snprintf(f.name,sizeof f.name,"%s",e.first.c_str()+prefix.size());f.size=e.second.size();
    }
    return count;
}
static void* mock_alloc(uint32_t n){++allocs;return malloc(n);}
static void mock_free(void *p){--allocs;free(p);}
static uint8_t mock_rd(uint32_t a){if(a==DATA&&regs[KIND]==0)return rom_mem[pos++];return regs[a];}
static void mock_wr(uint32_t a,uint8_t v){
    ++writes;regs[a]=v;
    if(a==KIND)uploaded[v].clear();
    if(a==POS||a==POS+1)pos=regs[POS]|(unsigned(regs[POS+1])<<8);
    if(a==DATA){uploaded[regs[KIND]].push_back(v);if(regs[KIND]==0)rom_mem[pos]=v;++pos;}
    if(a==CTRL){if(v&1){regs[FLAGS]=(regs[FLAGS]&~4)|2;regs[AUTO_LOAD]=0;}else regs[FLAGS]&=~2;}
    if(a==DOWNLOAD&&!v)regs[FLAGS]|=4;
    if(a==AUTO_LOAD)regs[AUTO_LOAD]=0x80|v;
}
static int mock_setting(const char*key,int def){return !strcmp(key,"Low RAM")?selected:!strcmp(key,"Model")?model:def;}
static std::string xml_col(){
    std::string s="<colourisation><version>1</version><entry code='0' quantity='128'>";
    for(int i=0;i<8;++i)s+="<line index='"+std::to_string(i)+"'><paper><colour>4</colour><bright>1</bright></paper><ink><colour>2</colour><bright>0</bright></ink></line>";
    return s+"</entry></colourisation>";
}
static Bytes bytes_of(const std::string&s){return Bytes(s.begin(),s.end());}
static Bytes read_local(const char *path){
    std::ifstream f(path,std::ios::binary);assert(f);
    return Bytes(std::istreambuf_iterator<char>(f),{});
}
int main(int argc,char **argv){
    SvcFs fs{};fs.size=sizeof fs;fs.open=mock_open;fs.close=mock_close;fs.read=mock_read;fs.fsize=mock_size;fs.list_long=mock_list;
    SvcMem mem{};mem.size=sizeof mem;mem.malloc=mock_alloc;mem.free=mock_free;
    SvcIo io{};io.size=sizeof io;io.rd=mock_rd;io.wr=mock_wr;io.delay_us=[](uint32_t){};
    SvcSettings settings{};settings.size=sizeof settings;settings.cfg_value=mock_setting;
    settings.cfg_text=[](const char *key)->const char*{return !strcmp(key,"ZX80 ROM")?choice80.c_str():choice81.c_str();};
    settings.find=[](const char *key){return !strcmp(key,"Model")?0:-1;};
    settings.value=[](int ix){return ix==0?model:-1;};
    settings.set=[](int ix,int value){if(ix!=0)return false;if(setting_changes)model=value;return setting_write_ok;};
    SvcCtx ctx{};ctx.size=sizeof ctx;ctx.core_folder=[](const char*,char *out,int n){snprintf(out,n,"/roms");return true;};
    LibApi a{};a.struct_size=sizeof a;a.abi_major=U2A_ABI_MAJOR;a.fs=&fs;a.mem=&mem;a.io=&io;a.settings=&settings;a.ctx=&ctx;
    LibRecord lib{};assert(!zx81_register(&a,&lib));
    // Reproduce SDK 0.6.3 startup: library registration and menu rebuild
    // occur before AppHost::install() attaches the I/O window or a CoreCtx.
    // No state callback may dereference that absent service or open files.
    a.io=nullptr;a.fs=nullptr;a.ctx=nullptr;
    assert(!strcmp(model81_state(nullptr),"1"));
    assert(!strcmp(model_title(nullptr),"ZX81"));
    assert(!strcmp(model80_state(nullptr),""));
    assert(!strcmp(low_ram_on(nullptr),""));
    assert(!strcmp(udg_lock(nullptr),"Disabled"));
    for(int i=0;i<lib.nstates;++i)assert(lib.states[i].get(nullptr)!=nullptr);
    model=1;
    assert(!strcmp(model80_state(nullptr),"1"));
    assert(!strcmp(model_title(nullptr),"ZX80"));
    assert(!strcmp(qs_allowed(nullptr),""));
    assert(!strcmp(qs_lock(nullptr),"Disabled"));
    for(int i=0;i<lib.nstates;++i)assert(lib.states[i].get(nullptr)!=nullptr);
    model=0;
    assert(!strcmp(model_title(nullptr),"ZX81"));
    a.io=&io;a.fs=&fs;a.ctx=&ctx;
    regs[REV]=0x85;regs[READY]=1;regs[FLAGS]=1;regs[STATUS]=2;regs[CFG2]=16;
    files["/roms/zx81.rom"]=Bytes(8192,0x11);files["/roms/zx80.rom"]=Bytes(4096,0x22);
    auto &rom80=files["/roms/zx80.rom"];
    const uint8_t editor[]={0xcd,0xc2,0x05,0xcd,0x3f,0x01,0xcb,0x28,0x9f,0xf6,0x26};
    memcpy(rom80.data()+0x31d,editor,sizeof editor);
    rom80[0x76]=0x3c;rom80[0x78]=0x37;rom80[0x89]=0x76;files["/roms/expanded.rom"]=Bytes(8192,0x33);
    char msg[240];OpOut out{msg,sizeof msg,false,nullptr,0,0};OpArgs args{};args.n=1;args.sv[0]="/usb/Games/hopper.p";
    Bytes saved(256);
    saved[3]=0x89;saved[4]=0x40;saved[0x20]=0x89;saved[0x21]=0x40;
    saved[0x80]=0x76;
    files[args.sv[0]]=saved;
    files["/usb/Games/Hopper.COL"]=bytes_of(xml_col());
    assert(!strcmp(udg_lock(nullptr),"Disabled"));
    selected=1;assert(!strcmp(udg_lock(nullptr),""));
    selected=0;assert(!strcmp(udg_lock(nullptr),"Disabled"));
    assert(run_p(nullptr,args,out)==OPE_OK);
    assert(uploaded[0x41]==saved && uploaded[0x21].size()==1025 && uploaded[0x21][0]==0xc2);
    assert(regs[AUTO_LOAD]==0x82 && !opened&&!allocs);
    // Invalid XML is discovered before altering the running machine.
    regs[AUTO_LOAD]=0;writes=0;files["/usb/Games/Hopper.COL"]={1,2,3};
    assert(run_p(nullptr,args,out)!=OPE_OK && writes==0 && !opened&&!allocs);
    // Ambiguous case-folded companions must not be chosen arbitrarily.
    files["/usb/Games/HOPPER.COL"]=bytes_of(xml_col());
    assert(run_p(nullptr,args,out)!=OPE_OK && writes==0 && !opened&&!allocs);
    // An exact-name binary sidecar takes precedence and is unchanged.
    Bytes raw(1024,0x3c);files["/usb/Games/hopper.col"]=raw;
    assert(run_p(nullptr,args,out)==OPE_OK && uploaded[0x21]==raw && !opened&&!allocs);
    // Pending auto-load can be replaced by Inject and run; Mount cannot.
    assert(load_p(nullptr,args,out)!=OPE_OK);
    assert(run_p(nullptr,args,out)==OPE_OK && uploaded[0x81]==Bytes({1,0,1}));
    // Switch to the ZX80 model automatically, then exercise 8K alternate ROM.
    args.sv[0]="/usb/Games/test.o";files[args.sv[0]]=Bytes(128,0x44);
    assert(run_o(nullptr,args,out)==OPE_OK && model==1 && zx80() && !rd(ROM8K));
    assert(!strcmp(model_title(nullptr),"ZX80"));
    assert(rom_mem[8192]==0x22 && uploaded[1].size()==128);
    // A 4 KiB alternate ROM with an incompatible editor must not be patched.
    rom80[0x320]=0;writes=0;
    assert(run_o(nullptr,args,out)!=OPE_OK && strstr(msg,"incompatible") && writes==0);
    rom80[0x320]=0xcd;
    // The direct Model row can be changed before a reset has taken effect.
    // A ZX80 image must keep that explicit selection.
    regs[CFG0]&=~16;assert(model==1 && !zx80());
    assert(run_o(nullptr,args,out)==OPE_OK && model==1 && zx80());
    assert(!strcmp(model80_state(nullptr),"1") && !strcmp(qs_lock(nullptr),"Disabled"));
    assert(strstr(rom80_list(nullptr),"expanded.rom") && !strstr(rom81_list(nullptr),"zx80.rom"));
    choice80="expanded.rom";
    assert(!strcmp(qs_lock(nullptr),""));
    args.sv[0]="/usb/Games/hopper.p";
    assert(run_p(nullptr,args,out)==OPE_OK && model==1 && rd(ROM8K) && rom_mem[8192]==0x33);
    assert(!strcmp(model_title(nullptr),"ZX80"));
    choice80="Default";
    assert(run_p(nullptr,args,out)==OPE_OK && model==0 && !rd(ROM8K) && rom_mem[0]==0x11);
    assert(!strcmp(model_title(nullptr),"ZX81"));
    // When the save fails but the setting changes in memory, the SDK's
    // session value is still correct. A genuine failure must not be hidden.
    args.sv[0]="/usb/Games/test.o";setting_write_ok=false;
    assert(run_o(nullptr,args,out)==OPE_OK && model==1 && zx80());
    setting_changes=false;args.sv[0]="/usb/Games/hopper.p";
    assert(run_p(nullptr,args,out)!=OPE_OK && strstr(msg,"synchronize Model"));
    setting_write_ok=setting_changes=true;
    // Optional local checks using user-provided game data. No game data is
    // included in this test or source distribution.
    if(argc==3){
        // Optional actual ZX80 ROM and .o image (provided by the tester).
        files["/roms/zx80.rom"]=read_local(argv[1]);
        args.sv[0]="/usb/Games/kong.o";files[args.sv[0]]=read_local(argv[2]);
        model=1;choice80="Default";
        const auto& image=files[args.sv[0]];
        assert(zx81_image::zx80_editor_compatible(files["/roms/zx80.rom"].data(),unsigned(files["/roms/zx80.rom"].size())));
        assert(image.size()>0 && image.size()<16384 && zx81_image::word(image.data()+10)==0x4000+image.size());
        assert(run_o(nullptr,args,out)==OPE_OK && model==1 && zx80() && !rd(ROM8K));
        assert(uploaded[1]==image && uploaded[0x81]==Bytes({1,uint8_t(image.size()),uint8_t(image.size()>>8)}));
        assert(regs[AUTO_LOAD]==0x82);
        puts("PASS: supplied ZX80 4K ROM signature, exact Kong .o payload and automatic load request");
    }
    if(argc==5){
        files["/usb/Games/kong.p"]=read_local(argv[1]);
        files["/usb/Games/monsterdigger.TZX"]=read_local(argv[2]);
        files["/usb/Games/monsterdigger.col"]=read_local(argv[3]);
        files["/usb/Games/monsterdigger.chr"]=read_local(argv[4]);
        args.sv[0]="/usb/Games/kong.p";model=1;choice80="expanded.rom";
        assert(run_p(nullptr,args,out)==OPE_OK && model==1 && zx80() && rd(ROM8K));
        assert(uploaded[0x41]==files[args.sv[0]]);
        choice80="Default";
        assert(run_p(nullptr,args,out)==OPE_OK && model==0 && !zx80() && !rd(ROM8K));
        args.sv[0]="/usb/Games/monsterdigger.TZX";regs[CFG2]=16;
        assert(run_tzx(nullptr,args,out)==OPE_OK);
        assert(model==0 && uploaded[0x21].size()==1025 && uploaded[0x61].size()==1024);
        puts("PASS: supplied Kong with 4 KB/8 KB ZX80 ROM selection; supplied Monsterdigger TZX and both XML sidecars");
    }
    puts("PASS: pre-context SDK menu states, model title, UDG/QS, ROM selection, model switching, sidecars and upload");
}
