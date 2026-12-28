// SPDX-License-Identifier: GPL-3.0-or-later
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "libapi.h"
#include "libfmt.h"
#include "core_hooks.h"
#include "svc_io.h"
#include "svc_ctx.h"
#include "program_image.h"
#include "tzx_image.h"
#include "sidecar_xml.h"
#include "svc_fs.h"
#include "svc_settings.h"
namespace {
const LibApi *api;
enum { CTRL=0xA0, STATUS=0xA4, POS=0x100, KIND=0x102, DATA=0x104, DOWNLOAD=0x105,
       CFG0=0x108, CFG1=0x109, CFG2=0x10A, READY=0x10B, FLAGS=0x10C,
       REV=0x10D, FAULT=0x10E, CPU_ADDR=0x10F, AUTO_LOAD=0x111, ROM8K=0x116 };
static uint8_t stage[16384],rom_stage[8192];
static uint8_t col_stage[1025],chr_stage[1024],romfont[512];
static bool romfont_valid=false;
static char boot_status[200]="Boot has not been attempted";
static char diag[260];
uint8_t rd(unsigned a){return api->io->rd(a);}
void wr(unsigned a,uint8_t v){api->io->wr(a,v);}
void position(unsigned a){wr(POS,a&255);wr(POS+1,(a>>8)&255);}
bool ok(){return !rd(FAULT)&&(rd(FLAGS)&1);}
int reason(char *msg,int n,const char *s){snprintf(msg,n,"%s",s);return 1;}
int fail(OpOut &o,const char *s){reason(o.msg,o.msglen,s);return OPE_FAILED;}
bool zx80(){return (rd(CFG0)&16)!=0;}
bool basic80(){return zx80() && !rd(ROM8K);}
int cfg(const char *key,int fallback){
    return api->settings&&api->settings->cfg_value?api->settings->cfg_value(key,fallback):fallback;
}
// The SDK builds the menu before AppHost::install attaches api->io and the
// CoreCtx to its service tables. Menu predicates must use settings defaults,
// never eager MMIO fallbacks (C++ evaluates function arguments first).
bool io_available(){return api && api->io && api->io->rd;}
int selected_model(){
    const auto *s=api?api->settings:nullptr;
    if(s && s->find && s->value){
        const int i=s->find("Model");
        const int v=i>=0?s->value(i):-1;
        if(v==0||v==1)return v;
    }
    return cfg("Model",0)==1?1:0;
}
bool selected80(){return selected_model()==1;}
bool sync_model(bool model80){
    // The running model must agree with the SDK setting after a successful
    // reset for Inject and run. set() can return false on a disk error even
    // though the current session's value has been updated: read it back.
    const auto *s=api->settings;
    if(!s||!s->find||!s->set)return false;
    const int i=s->find("Model");
    if(i<0)return false;
    if(selected_model()!=int(model80))s->set(i,int(model80));
    return selected_model()==int(model80);
}
const char *chroma_key(bool model80){return model80?"CHROMA80":"CHROMA81";}
int chroma_value(bool model80){
    const auto *ss=api->settings;
    // Migrate the original shared CHROMA81 key before the new ZX80 key is set.
    if(model80 && ss && ss->find && ss->layer && ss->layer(ss->find("CHROMA80"))==0)
        return cfg("CHROMA81",(rd(CFG2)>>4)&1);
    return cfg(chroma_key(model80),(rd(CFG2)>>4)&1);
}
bool valid_rom_name(const char *name){
    if(!name || !*name || strlen(name)>63 || name[0]=='!' || name[0]=='+' || name[0]==' ' || name[strlen(name)-1]==' ' ||
       !strcmp(name,".") || !strcmp(name,".."))return false;
    for(const char *c=name;*c;c++)if(*c=='/'||*c=='\\'||(unsigned char)*c<32)return false;
    return true;
}
bool rom_size_ok(bool model80,uint64_t size){return size==8192 || (model80&&size==4096);}
bool read_rom(bool model80,unsigned &size,char *name,char *msg,int n,bool read_bytes){
    const char *choice=api->settings&&api->settings->cfg_text?api->settings->cfg_text(model80?"ZX80 ROM":"ZX81 ROM"):"";
    if(!choice || !*choice || !strcmp(choice,"Default"))choice=model80?"zx80.rom":"zx81.rom";
    if(!valid_rom_name(choice)){reason(msg,n,"Invalid ROM filename");return false;}
    snprintf(name,64,"%s",choice);
    char dir[256],path[320];
    if(!api->ctx || !api->ctx->core_folder("roms",dir,sizeof dir)){reason(msg,n,"Core ROM folder unavailable");return false;}
    snprintf(path,sizeof path,"%s/%s",dir,name);
    SvcFile *f=api->fs->open(path,false);
    if(!f){snprintf(msg,n,"Missing ROM: %s",name);return false;}
    const uint64_t bytes=api->fs->fsize(f);
    bool valid=rom_size_ok(model80,bytes) && (!read_bytes || api->fs->read(f,0,rom_stage,unsigned(bytes)));
    api->fs->close(f);
    if(!valid){snprintf(msg,n,"%s: expected %s ROM",name,model80?"4 or 8 KB":"8 KB");return false;}
    size=unsigned(bytes);return true;
}
static char qs_cached_name[64];
static unsigned qs_cached_size=0;
static bool qs_cached=false;
unsigned selected_rom_size(bool model80){
    unsigned size=0;char name[64],msg[100];
    read_rom(model80,size,name,msg,sizeof msg,false);return size;
}
unsigned selected_rom_size_cached(){
    const char *choice=api->settings&&api->settings->cfg_text?api->settings->cfg_text("ZX80 ROM"):"";
    if(!choice)choice="";
    if(!qs_cached||strcmp(qs_cached_name,choice)){
        qs_cached_size=selected_rom_size(true);snprintf(qs_cached_name,sizeof qs_cached_name,"%s",choice);qs_cached=true;
    }
    return qs_cached_size;
}
void set_mask(unsigned mask,unsigned value){wr(CFG2,(rd(CFG2)&~mask)|(value&mask));}
void apply_pending(bool model80,unsigned size){
    unsigned a=rd(CFG0),b=rd(CFG1),c=rd(CFG2);
    wr(CFG0,(a&3)|(cfg("Stereo mix",(a>>2)&3)<<2)|(unsigned(model80)<<4)|
       (cfg("Black border",(a>>5)&1)<<5)|(cfg("Video frequency",(a>>6)&1)<<6)|(cfg("Inverse video",(a>>7)&1)<<7));
    wr(CFG1,(b&0x30)|cfg("Joystick",b&3)|(cfg("Main RAM",(b>>2)&3)<<2)|(cfg("CHR$128/UDG",(b>>6)&3)<<6));
    wr(CFG2,(c&0xc0)|cfg("Low RAM",c&1)|(cfg("Slow mode speed",(c>>1)&3)<<1)|
       ((model80&&size==4096?1:cfg("QS CHRS",(c>>3)&1))<<3)|(chroma_value(model80)<<4)|(cfg("Joystick ports",(c>>5)&1)<<5));
    wr(ROM8K,model80&&size==8192);
}
void remember_font(unsigned size){
    romfont_valid=size==8192;
    if(romfont_valid)memcpy(romfont,rom_stage+0x1e00,sizeof romfont);
}
void hold(){
    wr(CTRL,rd(CTRL)|1);wr(READY,0);
    if(api->io->mode_reset)api->io->mode_reset(true);
}
int boot_fail(char *msg,int n,const char *s){
    hold();snprintf(boot_status,sizeof boot_status,"%s",s);return reason(msg,n,boot_status);
}
bool send_bytes(unsigned addr,unsigned kind,const uint8_t *data,unsigned len,bool download){
    if(!ok())return false;
    wr(KIND,kind);position(addr);
    if(download)wr(DOWNLOAD,1);
    for(unsigned i=0;i<len;i++)wr(DATA,data[i]);
    if(download)wr(DOWNLOAD,0);
    return ok();
}
bool rom_verified(unsigned addr,unsigned len){
    if(!send_bytes(addr,0,rom_stage,len,false))return false;
    position(addr);
    for(unsigned i=0;i<len;i++)if(rd(DATA)!=rom_stage[i])return false;
    return ok();
}
void blank_frames(){
    memset(stage,0,4096);
    for(unsigned b=0;b<4;b++)for(unsigned off=0;off<320*240*2;off+=4096){
        unsigned n=320*240*2-off;if(n>4096)n=4096;
        api->io->ddr_write(0x00C00000u+b*0x100000u+off,stage,n);
    }
}
int cold(char *msg,int n){
    hold();
    if(rd(REV)!=0x85)return boot_fail(msg,n,"Wrong ZX81 FPGA register revision; rebuild bitstream");
    for(unsigned i=0;i<500 && !(rd(FLAGS)&1);i++)api->io->delay_us(1000);
    if(!ok())return boot_fail(msg,n,"Guest clock/loader not ready");
    blank_frames();
    snprintf(boot_status,sizeof boot_status,"Clock locked; awaiting selected machine ROM");
    return 0;
}
int release(char *msg,int n){
    hold();
    if(rd(REV)!=0x85)return boot_fail(msg,n,"Wrong ZX81 FPGA register revision; rebuild bitstream");
    if(!ok())return boot_fail(msg,n,"Guest clock/loader not ready");
    romfont_valid=false;
    const bool model80=selected80();
    qs_cached=false;
    unsigned size=0;char name[64],detail[200];
    if(!read_rom(model80,size,name,detail,sizeof detail,true))return boot_fail(msg,n,detail);
    apply_pending(model80,size);
    if(!rom_verified(model80?8192:0,size))return boot_fail(msg,n,"ROM write/read-back failed; reload core");
    remember_font(size);
    if(!api->io->mode_reset)return boot_fail(msg,n,"Host mode_reset service unavailable");
    wr(READY,1);api->io->mode_reset(false);wr(CTRL,rd(CTRL)&~1u);
    for(unsigned i=0;i<200 && (rd(FLAGS)&2);i++)api->io->delay_us(1000);
    if((rd(FLAGS)&3)!=1||!rd(READY))return boot_fail(msg,n,"Guest reset did not release");
    snprintf(boot_status,sizeof boot_status,"%s: %u-byte ROM verified; guest reset released",name,size);
    return 0;
}
int warm(char *msg,int n){hold();api->io->delay_us(20000);return release(msg,n);}
int init(char *msg,int n){return cold(msg,n);}
unsigned image_limit(bool for80,bool pending){
    if((pending?cfg("Main RAM",(rd(CFG1)>>2)&3):((rd(CFG1)>>2)&3))==3)return for80?1024:1015;
    return for80?16383:16375;
}
bool file_read(void *ctx,uint64_t off,void *out,uint32_t len){
    return api->fs->read(static_cast<SvcFile*>(ctx),off,out,len);
}
zx81_media::Source source(SvcFile *f){return {f,api->fs->fsize(f),file_read};}
int read_program(const char *path,bool for80,zx81_media::TapeImage &image,OpOut &o,bool pending){
    SvcFile *f=api->fs->open(path,false);
    if(!f)return fail(o,"Cannot open selected file");
    const uint64_t size=api->fs->fsize(f);
    unsigned offset=0;
    const unsigned maxlen=image_limit(for80,pending);
    if(zx81_image::ext_is(path,".tzx")){
        const char *error=zx81_media::tzx_programs(source(f),for80,stage,maxlen,image);
        api->fs->close(f);
        return error?fail(o,error):OPE_OK;
    }
    const bool named=!for80 && zx81_image::p81(path);
    if(!size || size>maxlen+(named?127u:0u)){
        api->fs->close(f);return fail(o,"Program does not fit selected RAM");
    }
    if(named){
        uint8_t header[127];
        const unsigned count=size<sizeof header?unsigned(size):sizeof header;
        if(api->fs->read(f,0,header,count))offset=zx81_image::filename_length(header,count);
        if(!offset || offset>=size){
            api->fs->close(f);return fail(o,"Invalid P81 filename or empty payload");
        }
    }
    const uint64_t payload=size-offset;
    if(!payload || payload>maxlen || !api->fs->read(f,offset,stage,unsigned(payload))){
        api->fs->close(f);return fail(o,"Invalid program size or read failure");
    }
    api->fs->close(f);
    image.count=1;image.total=unsigned(payload);image.ends[0]=uint16_t(payload);
    return OPE_OK;
}
// FAT is case-insensitive, but network/other file systems may not be.
// Try the exact path first, then a bounded whole-name directory listing.
// Never select an ambiguous case-folded companion or a directory.
bool nocase(const char *a,const char *b){
    while(*a&&*b&&zx81_image::lower(*a)==zx81_image::lower(*b)){++a;++b;}
    return !*a&&!*b;
}
SvcFile *open_sidecar(const char *path,bool optional,bool &ambiguous){
    ambiguous=false;
    SvcFile *f=api->fs->open(path,false);
    if(f||!optional||!SVC_HAS(api->fs,list_long))return f;
    const char *slash=strrchr(path,'/');
    if(!slash || !slash[1])return nullptr;
    char dir[320],found[256],full[576];
    const size_t dn=size_t(slash-path);
    if(dn>=sizeof dir)return nullptr;
    if(dn){memcpy(dir,path,dn);dir[dn]=0;}else strcpy(dir,"/");
    const int count=api->fs->list_long(dir,nullptr,0);
    // Large folders still have the exact-name fast path. Avoid an unbounded
    // heap allocation based on an external media directory.
    if(count<=0||count>2048)return nullptr;
    const uint32_t bytes=uint32_t(count)*sizeof(SvcFsEntryLong);
    auto *entries=static_cast<SvcFsEntryLong*>(api->mem->malloc(bytes));
    if(!entries)return nullptr;
    int n=api->fs->list_long(dir,entries,count),matches=0;
    if(n>count)n=count;
    for(int i=0;i<n;++i){
        entries[i].name[sizeof entries[i].name-1]=0;
        if(!entries[i].dir&&nocase(entries[i].name,slash+1)&&!strchr(entries[i].name,'/')&&!strchr(entries[i].name,'\\')){
            if(++matches==1)strcpy(found,entries[i].name);
        }
    }
    api->mem->free(entries);
    if(matches>1){ambiguous=true;return nullptr;}
    if(matches==1){
        const int len=snprintf(full,sizeof full,"%s%s%s",dir,dn?"/":"",found);
        if(len>=0&&size_t(len)<sizeof full)return api->fs->open(full,false);
    }
    return nullptr;
}
int prepare_sidecar(const char *path,bool colours,uint8_t *buf,unsigned &len,OpOut &o,bool optional,const uint8_t *font){
    len=0;bool ambiguous=false;
    SvcFile *f=open_sidecar(path,optional,ambiguous);
    if(!f){
        if(ambiguous)return fail(o,"Ambiguous case-insensitive sidecar filename");
        return optional?OPE_OK:fail(o,"Cannot open selected file");
    }
    const auto src=source(f);
    const char *err=nullptr;
    // Keep raw binary files compatible, and recognize XML by its markup
    // rather than truncating oversized definitions. Validation completes
    // before any guest reset or FPGA write.
    const unsigned maxlen=colours?1025:1024;
    if(zx81_media::looks_xml(src))
        err=zx81_media::sidecar_xml(src,colours,font,buf,len);
    else if(src.size>=1024&&src.size<=maxlen&&src.read(0,buf,unsigned(src.size)))
        len=unsigned(src.size);
    else err="Invalid sidecar size or read failure";
    api->fs->close(f);
    return err?fail(o,err):OPE_OK;
}
int upload_file(const char *path,unsigned kind,OpOut &o){
    const bool colours=kind==0x21;
    uint8_t *buf=colours?col_stage:chr_stage;
    unsigned len=0;
    int rc=prepare_sidecar(path,colours,buf,len,o,false,romfont_valid?romfont:nullptr);
    if(rc!=OPE_OK)return rc;
    if(!send_bytes(0,kind,buf,len,false))return fail(o,"Download failed; reload core");
    return OPE_OK;
}
bool reset_guest_frozen(bool model80,unsigned size){
    // Preserve the SDK's freeze and menu. Reset the guest before uploading
    // tape metadata; pending automatic requests are cancelled by guest reset.
    if(!(rd(STATUS)&2))return false;
    const uint8_t ctrl=rd(CTRL);
    wr(CTRL,ctrl|1);
    api->io->delay_us(20000);
    if(!(rd(FLAGS)&2))return false;
    apply_pending(model80,size);
    if(!rom_verified(model80?8192:0,size)){wr(READY,0);return false;}
    remember_font(size);
    api->io->delay_us(20000);
    wr(CTRL,ctrl&~1u);
    for(unsigned i=0;i<200 && (rd(FLAGS)&2);i++)api->io->delay_us(1000);
    return ok() && !(rd(FLAGS)&2) && !(rd(AUTO_LOAD)&0x80) && (rd(STATUS)&2);
}
int program_common(const OpArgs &a,OpOut &o,int format,bool run){
    if(rd(REV)!=0x85 || !rd(READY)||!ok()||(rd(STATUS)&3)!=2)
        return fail(o,"Boot and freeze the core before loading a program");
    const char *path=a.s(0);
    bool model80=run?selected80():zx80();
    unsigned size=0;
    bool for80=format<0?(run?(model80&&selected_rom_size(true)!=8192):basic80()):format!=0;
    if(!run && for80!=basic80())return fail(o,for80?"Mount requires ZX80 with a 4 KB ROM":"Mount requires an 8 KB ROM");
    if(!run && (rd(AUTO_LOAD)&0x80))return fail(o,"An automatic load is pending; resume or use Inject and run");
    zx81_media::TapeImage image{};
    int rc=read_program(path,for80,image,o,run);
    if(rc!=OPE_OK && run && format<0){
        // TZX has no model suffix: try the other complete saved-RAM layout.
        char first[160];snprintf(first,sizeof first,"%s",o.msg);
        rc=read_program(path,!for80,image,o,run);
        if(rc==OPE_OK)for80=!for80;
        else {snprintf(o.msg,o.msglen,"%s",first);return rc;}
    }
    if(rc!=OPE_OK)return rc;
    char rom_name[64];
    if(run){
        if(for80)model80=true;
        else if(model80 && selected_rom_size(true)!=8192)model80=false;
        if(!read_rom(model80,size,rom_name,o.msg,o.msglen,true))return OPE_FAILED;
        if(for80 && size!=4096)return fail(o,"ZX80 program requires a 4 KB ROM; select one in ROM");
        if(for80 && !zx81_image::zx80_editor_compatible(rom_stage,size))
            return fail(o,"ZX80 ROM editor is incompatible with automatic load; use Mount as tape");
        if(!for80 && size!=8192)return fail(o,"ZX81 program requires an 8 KB ROM");
    }
    const bool chroma=run?chroma_value(model80):(rd(CFG2)&16)!=0;
    const bool qs=run?!cfg("QS CHRS",(rd(CFG2)>>3)&1):!(rd(CFG2)&8);
    const uint8_t *font=run?(size==8192?rom_stage+0x1e00:nullptr):(romfont_valid?romfont:nullptr);
    unsigned col_len=0,chr_len=0;
    {
        char side[576];const char *dot=strrchr(path,'.'),*slash=strrchr(path,'/');
        if(dot&&(!slash||dot>slash)&&size_t(dot-path)<sizeof side-5){
            size_t prefix=size_t(dot-path);memcpy(side,path,prefix);
            if(chroma){
                strcpy(side+prefix,".col");
                rc=prepare_sidecar(side,true,col_stage,col_len,o,true,font);if(rc!=OPE_OK)return rc;
            }
            if(!for80 && qs){
                strcpy(side+prefix,".chr");
                rc=prepare_sidecar(side,false,chr_stage,chr_len,o,true,font);if(rc!=OPE_OK)return rc;
            }
        }
    }
    const bool run_after=for80 || zx81_image::zx81_needs_run(stage,image.ends[0]);
    if(run){
        qs_cached=false;
        if(!reset_guest_frozen(model80,size))return fail(o,"Guest reset/ROM verification failed; reset core");
        if(zx80()!=model80 || !sync_model(model80)){
            snprintf(boot_status,sizeof boot_status,"Model mismatch after automatic reset");
            return fail(o,"Could not synchronize Model after reset; reset core");
        }
        snprintf(boot_status,sizeof boot_status,"%s: %s, %u-byte ROM verified",model80?"ZX80":"ZX81",rom_name,size);
    }
    uint8_t directory[65];directory[0]=image.count;
    for(unsigned i=0;i<image.count;i++){directory[1+i*2]=image.ends[i]&255;directory[2+i*2]=image.ends[i]>>8;}
    if(!send_bytes(0,0x81,directory,1+2*image.count,false) ||
       !send_bytes(0,for80?1:0x41,stage,image.total,true))return fail(o,"Download failed; reload core");
    for(unsigned i=0;i<100 && !(rd(FLAGS)&4);i++)api->io->delay_us(100);
    if(!(rd(FLAGS)&4))return fail(o,"Tape buffer did not become ready");
    if(col_len&&!send_bytes(0,0x21,col_stage,col_len,false))return fail(o,"Color sidecar download failed; reload core");
    if(chr_len&&!send_bytes(0,0x61,chr_stage,chr_len,false))return fail(o,"Character sidecar download failed; reload core");
    if(run){
        wr(AUTO_LOAD,run_after?2:1);
        for(unsigned i=0;i<100 && !(rd(AUTO_LOAD)&0x80);i++)api->io->delay_us(100);
        if(!(rd(AUTO_LOAD)&0x80))return fail(o,"Automatic load request not accepted; tape remains mounted");
        snprintf(o.msg,o.msglen,"Automatic LOAD%s queued (%u block%s)",run_after?" and RUN":"",image.count,image.count==1?"":"s");
    }else snprintf(o.msg,o.msglen,"Tape mounted (%u block%s). Enter LOAD.",image.count,image.count==1?"":"s");
    return OPE_OK;
}
int load_o(CoreCtx*,const OpArgs&a,OpOut&o){return program_common(a,o,1,false);}
int load_p(CoreCtx*,const OpArgs&a,OpOut&o){return program_common(a,o,0,false);}
int run_o(CoreCtx*,const OpArgs&a,OpOut&o){return program_common(a,o,1,true);}
int run_p(CoreCtx*,const OpArgs&a,OpOut&o){return program_common(a,o,0,true);}
int load_tzx(CoreCtx*,const OpArgs&a,OpOut&o){return program_common(a,o,-1,false);}
int run_tzx(CoreCtx*,const OpArgs&a,OpOut&o){return program_common(a,o,-1,true);}
const char *low_ram_on(CoreCtx*){return cfg("Low RAM",0)?"1":"";}
const char *udg_lock(CoreCtx*c){return *low_ram_on(c)?"":"Disabled";}
const char *model80_state(CoreCtx*){return selected80()?"1":"";}
const char *model81_state(CoreCtx*){return selected80()?"":"1";}
// The menu can ask before I/O/context attachment, and before the selected model is reset.
const char *model_title(CoreCtx*){return selected80()?"ZX80":"ZX81";}
const char *qs_allowed(CoreCtx*){
    // Until the services are attached, use safe default visibility and do
    // not probe the ROM folder or cache a false missing-ROM result.
    return !selected80() || (io_available() && api->ctx && api->fs &&
        selected_rom_size_cached()==8192) ? "1" : "";
}
const char *qs_lock(CoreCtx*c){return *qs_allowed(c)?"":"Disabled";}
const char *rom_list(bool model80){
    qs_cached=false;
    static char list[4096];strcpy(list,"Default\n");
    char dir[256];
    if(!io_available()||!api->ctx||!api->ctx->core_folder("roms",dir,sizeof dir)||!SVC_HAS(api->fs,list_long))return list;
    int count=api->fs->list_long(dir,nullptr,0);
    if(count<=0||count>2048)return list;
    auto *entries=static_cast<SvcFsEntryLong*>(api->mem->malloc(uint32_t(count)*sizeof(SvcFsEntryLong)));
    if(!entries)return list;
    int got=api->fs->list_long(dir,entries,count);size_t used=strlen(list);
    for(int i=0;i<got&&i<count;i++){
        auto &e=entries[i];e.name[sizeof e.name-1]=0;
        if(e.dir||!valid_rom_name(e.name)||(!zx81_image::ext_is(e.name,".rom")&&!zx81_image::ext_is(e.name,".bin")))continue;
        uint64_t size=e.size;
        if(size==SVCFS_SIZE_UNKNOWN){char path[320];snprintf(path,sizeof path,"%s/%.63s",dir,e.name);
            SvcFile *f=api->fs->open(path,false);if(!f)continue;size=api->fs->fsize(f);api->fs->close(f);}
        if(!rom_size_ok(model80,size))continue;
        size_t len=strlen(e.name);
        if(used+len+2>sizeof list)break;
        memcpy(list+used,e.name,len);used+=len;list[used++]='\n';list[used]=0;
    }
    api->mem->free(entries);return list;
}
const char *rom80_list(CoreCtx*){return rom_list(true);}
const char *rom81_list(CoreCtx*){return rom_list(false);}
int set_low_ram(CoreCtx*,const OpArgs&a,OpOut&){set_mask(1,a.i(0));return OPE_OK;}
int set_speed(CoreCtx*,const OpArgs&a,OpOut&){set_mask(6,a.i(0)<<1);return OPE_OK;}
int set_qs(CoreCtx*,const OpArgs&a,OpOut&){set_mask(8,a.i(0)<<3);return OPE_OK;}
int set_swap(CoreCtx*,const OpArgs&a,OpOut&){set_mask(32,a.i(0)<<5);return OPE_OK;}
int set_chroma(bool model80,const OpArgs&a){
    if(model80!=selected80())return OPE_OK;
    unsigned value=a.i(0);
    // Preserve the v0.1.3 shared setting across model switches.
    const auto *ss=api->settings;
    if(ss&&ss->find&&ss->layer&&model80&&ss->layer(ss->find("CHROMA80"))==0){
        value=chroma_value(true);
        if(ss->set&&cfg("CHROMA80",-1)!=int(value))ss->set(ss->find("CHROMA80"),value);
    }
    set_mask(16,value<<4);
    if(ss&&ss->find&&ss->set){
        const char *other=chroma_key(!model80);
        if(cfg(other,-1)!=int(value))ss->set(ss->find(other),value);
    }
    return OPE_OK;
}
int set_chroma80(CoreCtx*,const OpArgs&a,OpOut&){return set_chroma(true,a);}
int set_chroma81(CoreCtx*,const OpArgs&a,OpOut&){return set_chroma(false,a);}
int load_col(CoreCtx*,const OpArgs&a,OpOut&o){
    if(!rd(READY)||!ok()||!(rd(STATUS)&2)||!(rd(CFG2)&16))return fail(o,"Boot/freeze and enable CHROMA first");
    return upload_file(a.s(0),0x21,o);
}
int load_chr(CoreCtx*,const OpArgs&a,OpOut&o){
    if(!rd(READY)||!ok()||!(rd(STATUS)&2)||basic80()||(rd(CFG2)&8))return fail(o,"Boot/freeze and enable Quicksilva Character Board first");
    return upload_file(a.s(0),0x61,o);
}
const char *diagnostic(CoreCtx*){
    if(!io_available())return boot_status;
    snprintf(diag,sizeof diag,"Auto=%02X bus=%04X ZX%u flags=%02X ROM=%u fault=%u; %s",
        rd(AUTO_LOAD),rd(CPU_ADDR)|(unsigned(rd(CPU_ADDR+1))<<8),zx80()?80:81,rd(FLAGS),rd(READY),rd(FAULT),boot_status);
    return diag;
}
int diagnostics(CoreCtx*c,const OpArgs&,OpOut&o){snprintf(o.msg,o.msglen,"%s",diagnostic(c));return OPE_OK;}
const ArgSpec onoff_args[]={ARG_INT("value",0,1)};
const ArgSpec speed_args[]={ARG_INT("value",0,3)};
const ArgSpec path_args[]={ARG_PATH("path")};
const LibOpDecl ops[]={
 {"zx81.load_o",path_args,1,load_o},{"zx81.load_p",path_args,1,load_p},
 {"zx81.run_o",path_args,1,run_o},{"zx81.run_p",path_args,1,run_p},
 {"zx81.load_tzx",path_args,1,load_tzx},{"zx81.run_tzx",path_args,1,run_tzx},
 {"zx81.load_col",path_args,1,load_col},{"zx81.load_chr",path_args,1,load_chr},
 {"zx81.diagnostics",nullptr,0,diagnostics},
 {"zx81.low_ram",onoff_args,1,set_low_ram},{"zx81.slow_speed",speed_args,1,set_speed},
 {"zx81.qs",onoff_args,1,set_qs},{"zx81.swap",onoff_args,1,set_swap},
 {"zx81.chroma80",onoff_args,1,set_chroma80},{"zx81.chroma81",onoff_args,1,set_chroma81}
};
const LibStateDecl states[]={{"zx81.boot_status",diagnostic},{"zx81.udg_lock",udg_lock},
 {"zx81.low_ram_on",low_ram_on},{"zx81.model80",model80_state},{"zx81.model81",model81_state},{"zx81.model_title",model_title},
 {"zx81.qs_allowed",qs_allowed},{"zx81.qs_lock",qs_lock},{"zx81.rom80_list",rom80_list},{"zx81.rom81_list",rom81_list}};
const CoreHooks hooks={offsetof(CoreHooks,start),init,release,warm,cold,0,0};
const LibExportDecl exports[]={{"corehooks",1,&hooks,(uint32_t)offsetof(CoreHooks,start)}};
}
extern "C" int zx81_register(const LibApi*a,LibRecord*out){
    if(a->abi_major!=U2A_ABI_MAJOR)return 1;
    api=a;out->ops=ops;out->nops=sizeof ops/sizeof ops[0];out->states=states;out->nstates=sizeof states/sizeof states[0];
    out->export_list=exports;out->nexport_list=1;return 0;
}
