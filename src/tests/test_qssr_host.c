/* Test the generated renderer table on mock memory. No PS5 connection. */
#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "data_qssr.h"
#include "../qssr/qssr.h"
static int g_late,g_own_gone,g_pid,stopped,writes,fail,model,live,bad_symbol,pro;
static int invalid_file,checked,preloaded,qs_available,reads,lookups,stops;
static void qs_select_menu(int enabled) { qs_available=enabled; }
static int qs_module_ok(const char *path,size_t n,const uint8_t digest[32]) {
    assert(!strcmp(path,"/data/leonida-ee/qssr/libScePsmlMfsr2b.prx"));
    assert(n==927818 && digest[0]==0x3e && digest[31]==0x18);
    ++checked;
    return !invalid_file;
}
static uint64_t g_base;
static unsigned char packets[QS_PM4_END-QS_PM4], arena[QS_LIMIT-QS_CODE], state[QS_END-QS_STATE], bytes[42][19];
static uint8_t refresh[3],render_ready;
static uint32_t current,caps;
static uint64_t provider;
static int refused;
static int qs_read(uint64_t addr,void *data,size_t n) {
    ++reads;
    memset(data,0,n);
    if (addr==QS_MODEL_KNOWN) *(unsigned char *)data=model;
    if (addr==QS_IS_PRO) *(unsigned char *)data=pro;
    if (addr==QS_SELECTED) *(unsigned char *)data=live;
    if (addr>=QS_STATE && addr+n<=QS_END) memcpy(data,state+(addr-QS_STATE),n);
    if (addr==QS_REFRESH) memcpy(data,refresh,n);
    if (addr==QS_RENDER_READY) *(uint8_t *)data=render_ready;
    if (addr==QS_CURRENT) memcpy(data,&current,n);
    if (addr==QS_CAPS) memcpy(data,&caps,n);
    if (addr==QS_PROVIDER) memcpy(data,&provider,n);
    return 0;
}
static int game_stop(void) { assert(!stopped); ++stops; stopped=1; return 0; }
static void game_cont(void) { assert(stopped); stopped=0; }
static unsigned char *at(uint64_t addr,size_t n);
static int qs_matches(uint64_t addr,const void *value,size_t n) { return !memcmp(at(addr,n),value,n); }
static int qs_put(uint64_t addr,const void *value,size_t n) {
    if (addr==QS_REFRESH) {
        assert(n==1 && !stopped);
        if (refused) return 0;
        memcpy(refresh,value,n);
        return 1;
    }
    memcpy(at(addr,n),value,n);
    if (addr>=QS_PM4) return 1;
    assert(stopped);
    return ++writes!=fail;
}
static void lg(const char *s,...) { (void)s; }
static void notify(const char *s,...) { (void)s; }
static const char *input_setting;
static int output_4k;
static int is_on(const char *s) {
    return (input_setting && !strcmp(s,input_setting)) || (output_4k && !strcmp(s,"QSSR output 2160p"));
}
static int kernel_dynlib_handle(int p,const char *s,uint32_t *m) {
    (void)p;
    ++lookups;
    if (!strcmp(s,QS_MODULE)) {
        if (!preloaded) return -1;
        *m=3;
    } else *m=1;
    return 0;
}
static intptr_t kernel_dynlib_mapbase_addr(int p,int m) { (void)p;(void)m;return 0x10000; }
static intptr_t kernel_dynlib_dlsym(int p,int h,const char *name) {
    (void)p;(void)h;assert(!strcmp(name,"sceKernelLoadStartModule") || !strcmp(name,"sceKernelUsleep") || !strcmp(name,"sceKernelAvailableDirectMemorySize"));return 1;
}
static intptr_t kernel_dynlib_resolve(int p,int h,const char *name) {
    (void)p;assert(h==3);
    static const char *const symbols[]={"qK6Ll0jePDs","P8Nv6GNg6Ik","xzuzGRZyEtc","gSu+8EdfrVI",
                                         "+f2lu7RLR8w","TYJO30eBgDU","SRRwSchoJ8Q","PZazHznDmRk"};
    for (int i=0;i<8;i++) if (!strcmp(symbols[i],name)) return 0x100d0+16*i+(bad_symbol && i==7);
    return 0;
}
#ifdef LEONIDA_QSSR_LIVE_INPUT
static int restored=-1;
static void qs_restore_choice(int index) { restored=index; }
#endif
#include "../qssr/host.h"
#define NR (sizeof qs_routes/sizeof *qs_routes)
_Static_assert(NR==17 && QS_POOL_COUNT==10 && QS_POOL_MIB==6160 && QS_POOL_4K_MIB==6072,"review renderer changes");
static unsigned char *at(uint64_t addr,size_t n) {
    if (addr>=QS_STATE && addr+n<=QS_END) return state+(addr-QS_STATE);
    if (addr>=QS_PM4 && addr+n<=QS_PM4_END) return packets+(addr-QS_PM4);
    if (addr>=QS_CODE && addr+n<=QS_LIMIT) return arena+(addr-QS_CODE);
    for (unsigned i=0;i<NR;i++) if (addr==qs_routes[i].site && n==qs_routes[i].size) return bytes[i];
    assert(0);return NULL;
}
static void reset(void) {
    invalid_file=checked=preloaded=reads=lookups=stops=0;
    qs_begin_launch("PPSA01547");
    provider=current=caps=render_ready=0;
    memset(refresh,0,sizeof refresh);
    writes=stopped=qs_installed=live=pro=bad_symbol=fail=0;
    model=1;
    memset(packets,0,sizeof packets);
    memset(arena,0,sizeof arena); memset(state,0,sizeof state); qs_last_phase=-1; qs_waiting=qs_next_check=0;
    for (unsigned i=0;i<NR;i++) memcpy(bytes[i],qs_routes[i].before,qs_routes[i].size);
}
int main(void) {
    static const unsigned choices[]={1440,1112,1080,960,900,846,720,480};
    static const unsigned widths[]={2560,1976,1920,1706,1600,1504,1280,853};
    _Static_assert(QS_INPUT_COUNT==8 && QS_OUTPUT_COUNT==2,"review resolution presets");
    for (unsigned i=0;i<QS_INPUT_COUNT;i++) for (unsigned k=0;k<2;k++) {
        reset();
        char key[40];
        snprintf(key,sizeof key,"QSSR input %up",choices[i]);
        input_setting=choices[i]==1080 ? NULL : key;
        output_4k=k;
        qs_start();
        struct qs_state preset;
        memcpy(&preset,state,sizeof preset);
        float multiplier;
        memcpy(&multiplier,&preset.input_scale,sizeof multiplier);
        assert(qs_installed && preset.input_lines==choices[i] && preset.output_lines==(k?2160u:1440u));
        assert((unsigned)(3840*multiplier)==widths[i] && (unsigned)(2160*multiplier)==choices[i]);
        assert(qs_pool_mib(&preset)==(k?6072u:6160u));
    }
    input_setting=NULL; output_4k=0;
#ifdef LEONIDA_QSSR_DEBUG
    /* Descriptor words from the first 1080p -> 1440p console trace. */
    const uint32_t scene[]={0,0xc4700000,0x10dc1df}, output[]={0,0xc4700000,0x167c27f};
    assert(qs_surface_width(scene)==1920 && qs_surface_height(scene)==1080);
    assert(qs_surface_width(output)==2560 && qs_surface_height(output)==1440);
#endif
    struct qs_state higher={.output_lines=2160};
    reset(); assert(!qs_publish(&(struct qs_state){.output_lines=1800}) && !writes);
    reset(); assert(qs_publish(&higher) && writes==NR);
    for (unsigned i=QS_POOL_START;i<QS_POOL_START+QS_POOL_COUNT;i++) {
        uint64_t original, adjusted, applied;
        assert(qs_routes[i].size==8);
        memcpy(&applied,bytes[i],8);
        assert(applied==(6072ull<<20));
        memcpy(&original,qs_routes[i].before,8); memcpy(&adjusted,qs_routes[i].after,8);
        assert(original==(6236ull<<20) && adjusted==(6160ull<<20));
    }
    for (unsigned i=QS_POOL_START;i<QS_POOL_START+QS_POOL_COUNT;i++) {
        reset(); bytes[i][0]^=1; assert(!qs_publish(&higher) && !writes);
        qs_start(); assert(!writes && !qs_installed);
    }
    reset(); model=0; qs_start(); assert(!writes);
    reset(); pro=1; qs_start(); assert(!writes);
    reset(); live=1; qs_start(); assert(!writes);
    for (int loaded=0;loaded<=1;loaded++) {
        reset();
        preloaded=loaded;
        qs_installed=qs_waiting=1;    /* the previous game had a valid module */
        invalid_file=1;
        qs_begin_launch("PPSA01547");
        qs_start(); qs_tick(100);
        assert(!qs_publish(&higher));
        assert(checked==2 && !qs_available && !qs_installed && !qs_waiting);
        assert(!reads && !lookups && !stops && !writes);
        invalid_file=0;
        qs_begin_launch("PPSA38500");
        qs_start();
        assert(checked==2 && !qs_available && !reads && !lookups && !stops && !writes);
        qs_begin_launch("PPSA01547");
        qs_start();
        assert(checked==3 && qs_available && qs_installed && writes==NR);
    }
    reset(); packets[0]=1; qs_start(); assert(!writes && !qs_installed);
    reset(); arena[0]=1; qs_start(); assert(!writes && !qs_installed);
    reset(); state[0]=1; qs_start(); assert(!writes && !qs_installed);
    reset(); bad_symbol=1; preloaded=1; qs_start(); assert(!writes && !qs_installed);
    reset(); bad_symbol=1; qs_start(); assert(qs_installed && qs_waiting);
    struct qs_report r={.module=3,.phase=QS_LINKING};
    memcpy(state,&r,sizeof r); qs_tick(1);
    struct qs_state bad;
    memcpy(&bad,state,sizeof bad);
    assert(!qs_waiting && bad.report.linked==2 && !bad.api.initialize);
    for (unsigned i=1;i<=NR;i++) {
        reset(); fail=i; assert(!qs_publish(&higher) && !stopped && qs_original());
        reset(); fail=i; qs_start();
        assert(!stopped && !qs_installed && qs_original());
    }
    reset(); qs_start();
    assert(!stopped && qs_installed && writes==NR && qs_waiting);
    struct qs_state s;
    memcpy(&s,at(QS_STATE,sizeof s),sizeof s);
    assert(s.input_lines==1080 && s.output_lines==1440 && !s.report.enabled && s.start_module && s.sleep_us && !strcmp(s.module, QS_MODULE_PATH));
    assert(qs_preset_overlap(qs_routes[0].site+2,bytes[0]+2,4));
    for (unsigned i=0;i<NR;i++) assert(!memcmp(bytes[i],qs_routes[i].after,qs_routes[i].size));
    qs_tick(1);
    memcpy(state,&r,sizeof r); qs_tick(5);
    memcpy(&s,state,sizeof s);
    assert(!qs_waiting && s.report.linked==1 && s.api.dispatch);
    assert(s.start_disabled);
    assert(qs_routes[0].site==0x61f57b6 && qs_routes[1].site==0x61f5a43 && qs_routes[2].site==0x61f5ca0);
    assert(qs_routes[3].site==0x61f98e0 && qs_routes[4].site==0x36f9c5d);
    assert(qs_routes[5].site==0x6414689 && qs_routes[NR-1].site==0x84595c2);
    uint8_t scale[21];
    memcpy(scale,bytes[3],18);
    memset(scale+18,0xcc,3);
    assert(qs_preset_overlap(qs_routes[3].site,scale,21));
    scale[18]=0;
    assert(!qs_preset_overlap(qs_routes[3].site,scale,21));
    live=render_ready=1;
    current=6; provider=QS_TAA; caps=0x120;
    r=(struct qs_report){.enabled=1,.active=1,.requested=1,.phase=QS_DRAWING,.frames=99};
    memcpy(state,&r,sizeof r);
    assert(qs_mode()==1);
    refresh[1]=1;
    assert(qs_request(0,100)==-2 && !refresh[0]);
    refresh[1]=0; provider=QS_UPSCALER;
    assert(qs_request(0,100)==-2 && !refresh[0]);
    provider=QS_TAA; refused=1;
    assert(qs_request(0,100)==-1 && !refresh[0] && state[offsetof(struct qs_report,requested)]==1);
    refused=0;
#ifndef LEONIDA_QSSR_LIVE_INPUT
    input_setting="QSSR input 960p";
#endif
    for (int j=0;j<6;j++) {
        int target=j%2;
        assert(qs_request(target,5000*j+700)==0 && refresh[0]==1);
        assert(qs_mode()==target && qs_request(!target,5000*j+710)==-2);
        memcpy(&r,state,sizeof r);
        assert(r.active!=target && r.requested==target && caps==0x120);
        assert(current==6 && provider==QS_TAA);
        r.active=target; ++r.rebuilds; r.phase=target?QS_DRAWING:QS_STANDBY;
        memcpy(state,&r,sizeof r);
        refresh[0]=0;
        qs_tick(5000*j+1000);
        assert(!qs_change_until && qs_mode()==target);
    }
#ifdef LEONIDA_QSSR_LIVE_INPUT
    /* Scroll twice, then rebuild once. No acknowledgement until a
       new frame is recorded at the requested dimensions. */
    memcpy(&r,state,sizeof r);
    r.input_pair=qs_size(0); r.view_h=1080; r.view_w=1920;
    memcpy(state,&r,sizeof r);
    assert(qs_stage_input(-1,27000)==-1 && qs_stage_input(QS_INPUT_COUNT,27000)==-1);
    assert(qs_stage_input(2,27000)==0 && qs_stage_input(1,28000)==0);
    qs_size_tick(&r,29000);
    assert(!refresh[0] && !qs_input_sent && qs_input_choice==1);
    qs_size_tick(&r,29400);
    assert(refresh[0] && qs_input_sent && qs_stage_input(3,29500)==-2);
    refresh[0]=0;
    r.input_pair=qs_size(1); ++r.rebuilds;
    qs_size_tick(&r,29600); assert(qs_input_sent);
    r.view_w=1976; r.view_h=1112; ++r.frames;
    memcpy(state,&r,sizeof r);
    qs_size_tick(&r,29700);
    assert(!qs_input_due && !qs_input_sent && !refresh[0]);
#else
    /* A newly saved preset must survive Off/On without updating this session. */
    qs_tick(30000);
    memcpy(&s,state,sizeof s);
    assert(!refresh[0] && s.input_request==qs_size(0) && qs_input_choice==0);
#endif
    assert(qs_set_sharpness(101)<0 && qs_set_sharpness(-1)<0);
    for (int i=0;i<=100;i++) {
        assert(!qs_set_sharpness(i));
        memcpy(&r,state,sizeof r);
        assert(r.sharpness==qs_float_bits(i/100.0f) && !refresh[0]);
    }
    assert(!qs_set_sharpness(0));
#ifdef LEONIDA_QSSR_LIVE_INPUT
    assert(!qs_stage_input(4,30000));
    refused=1; qs_size_tick(&r,31500); refused=0;
    assert(!qs_input_due && !qs_input_sent && restored==1 && qs_input_choice==1);
#endif
    assert(qs_request(0,32000)==0);
    refresh[0]=0;
    qs_tick(45000);
    assert(!qs_change_until && qs_mode()==1 && state[offsetof(struct qs_report,requested)]==1);
#ifdef LEONIDA_QSSR_LIVE_INPUT
    assert(!qs_stage_input(7,46000));
    qs_size_tick(&r,48000);
    assert(qs_input_sent && refresh[0]); refresh[0]=0;
    r.phase=QS_AUX; qs_size_tick(&r,64000);
    assert(qs_input_sent && !refresh[0]);
    r.phase=QS_BOUND; r.input_pair=qs_size(7); r.stage=0;
    qs_size_tick(&r,65000); assert(qs_input_sent && !refresh[0]);
    r.phase=QS_SKIPPED;
    qs_size_tick(&r,78000);
    assert(!qs_input_sent && refresh[0] && qs_input_choice==1);
    refresh[0]=0;
    r.active=r.requested=0; r.phase=QS_STANDBY;
    memcpy(state,&r,sizeof r);
    assert(!qs_stage_input(6,80000) && !qs_input_due && !refresh[0]);
    memcpy(&s,state,sizeof s);
    assert(s.input_request==qs_size(6) && s.report.input_pair==qs_size(7));
    r.enabled=0;
    memcpy(state,&r,sizeof r);
    assert(!qs_stage_input(0,81000) && !refresh[0] && qs_input_choice==0);
#else
    reset();
    qs_start();
    memcpy(&s,state,sizeof s);
    assert(qs_installed && s.input_lines==960 && !refresh[0]);
#endif
    qs_installed=0;
    assert(qs_request(1,82000)==0 && !refresh[0] && qs_mode()==-1);
    puts("QSSR guards, live switches with the TAA provider, busy/timeout and every graphics rollback passed");
}
