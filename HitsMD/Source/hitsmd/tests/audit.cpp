#include "hitsmd_core.h"
#include "trx_cb.hpp"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
static uint32_t rng=0x5b2a1c17u;
static uint32_t next(){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;}
static hm_pool* allocate(void** storage){
    assert(!posix_memalign(storage,hm_align()<sizeof(void*)?sizeof(void*):hm_align(),hm_size()));
    auto* p=hm_init(*storage);assert(p);return p;
}
#ifdef HM_AUDIT_REENTRY
static int inject;
static int deferred;
void hm_audit_reserved(hm_pool* pool,unsigned h){
    if(deferred){
        const int action=deferred;deferred=0;
        assert(!hm_finished(pool,h));
        if(action==1)hm_choke(pool,h);
        else hm_kill(pool,h);
        return;
    }
    if(!inject)return;
    inject=0;assert(h==6);
    hm_pad patch;hm_default(0,&patch);
    assert(!hm_trigger(pool,h,h,&patch,127)); // overlapping same-handle request cannot orphan a slot
    // Full pool, handle 0 is oldest and reserved for handle 6. ISR notes
    // must not steal it or overwrite a half-published voice.
    hm_kill(pool,0);hm_choke(pool,0);
    assert(!hm_trigger(pool,0,0,&patch,127));
    int32_t muted[64];hm_render(pool,0,nullptr,muted);for(auto x:muted)assert(!x);
    for(unsigned i=7;i<12;i++)assert(hm_trigger(pool,i,i,&patch,127));
}
#endif
int main(){
    // High ENH + low TONE, low DAMP formerly doubled a Q31 value above
    // half-scale and produced signed overflow / a negative oscillator level.
    {md::trx_cb::Block cb{};int32_t params[8]={};params[2]=80*16909320;
     cb.plan(params,25479004u);assert(cb.voice>0&&cb.voice<md::half_scale);}

    void *a_mem=nullptr,*b_mem=nullptr;
    auto *a=allocate(&a_mem),*b=allocate(&b_mem);
    hm_pad pad[HM_HANDLES]{};short prev[HM_HANDLES]={},actual[128],expected[128];
    int32_t block[64];
    unsigned blocks=0;
    for(unsigned m=0;m<HM_MODELS;m++){
        assert(hm_init(a)&&hm_init(b));
        for(unsigned t=0;t<384;t++){
            unsigned h=next()%HM_HANDLES;
            if(t%3==0){
                hm_default(h,&pad[h]);pad[h].model=m;
                for(auto& x:pad[h].param)x=next()%128;
                pad[h].level=next()%128;pad[h].filter=next()%32;pad[h].srr=next()%16;pad[h].choke=next()%4;
                unsigned velocity=1+next()%127;prev[h]=0;
                assert(hm_trigger(a,h,h,&pad[h],velocity));assert(hm_trigger(b,h,h,&pad[h],velocity));
            }else if(t%11==0){hm_kill(a,h);hm_kill(b,h);}
            else if(t%7==0){hm_choke(a,h);hm_choke(b,h);}
            else {pad[h].param[next()%8]=next()%128;pad[h].filter=next()%32;pad[h].srr=next()%16;pad[h].level=next()%128;}
            for(unsigned k=0;k<HM_HANDLES;k++){
                assert(hm_finished(a,k)==hm_finished(b,k));
                const unsigned ratios[]={0,8192,65536,131072,524288,0xffffffffu};
                unsigned ratio=ratios[next()%6];
                const hm_pad* live=t%5?&pad[k]:nullptr;
                if(hm_finished(a,k)){
                    hm_render_native(a,k,live,ratio,actual,&prev[k]);
                    for(auto x:actual)assert(!x);
                    continue;
                }
                int p=prev[k];hm_render_pitch(b,k,live,ratio,block);
                for(unsigned j=0;j<64;j++){int n=block[j]>>16;expected[2*j]=short((p+n)>>1);expected[2*j+1]=short(n);p=n;}
                hm_render_native(a,k,live,ratio,actual,&prev[k]);
                assert(!memcmp(expected,actual,sizeof actual)&&prev[k]==p);++blocks;
            }
            assert(hm_active(a)==hm_active(b)&&hm_active(a)<=HM_VOICES);
        }
    }
    // Machine extremes intentionally include simultaneous parameter endpoints,
    // muted output, both pitch limits, and all 15 choke IDs across the matrix.
    // These are safety/invariant tests, not new audio golden references.
    unsigned corners=0;
    for(unsigned m=0;m<HM_MODELS;m++)for(unsigned c=0;c<16;c++){
        assert(hm_init(a));
        hm_pad edge;hm_default(0,&edge);edge.model=m;edge.level=(c&1)?127:0;
        edge.filter=(c&2)?31:0;edge.srr=(c&4)?15:0;edge.choke=c;
        for(unsigned j=0;j<8;j++)edge.param[j]=(c&8)?127:0;
        assert(hm_trigger(a,0,0,&edge,(c&1)?127:1));
        for(unsigned t=0;t<16;t++){
            hm_render_pitch(a,0,&edge,(c&2)?8192u:524288u,block);
            if(!edge.level)for(auto x:block)assert(x==0);
            assert(hm_active(a)<=1);
        }
        hm_choke(a,0);hm_render(a,0,&edge,block);hm_render(a,0,&edge,block);
        assert(hm_finished(a,0)&&hm_active(a)==0);++corners;
    }
    printf("Audit endpoints: %u machine/parameter/level/velocity/filter/SRR/pitch/choke cases passed.\n",corners);
#ifdef HM_AUDIT_REENTRY
    assert(hm_init(a));hm_pad patch;hm_default(0,&patch);
    for(unsigned i=0;i<6;i++)assert(hm_trigger(a,i,i,&patch,127));
    inject=1;assert(hm_trigger(a,6,6,&patch,127));assert(!inject);
    for(unsigned i=0;i<6;i++)assert(hm_finished(a,i));
    for(unsigned i=6;i<12;i++)assert(!hm_finished(a,i));
    assert(hm_active(a)==6);
    // A choke/kill can arrive while a new handle is reserved but unpublished.
    assert(hm_init(a));deferred=1;
    assert(hm_trigger(a,0,0,&patch,127));assert(!deferred&&!hm_finished(a,0));
    hm_render(a,0,nullptr,block);hm_render(a,0,nullptr,block);
    assert(hm_finished(a,0));
    deferred=2;assert(!hm_trigger(a,1,1,&patch,127));
    assert(!deferred&&hm_finished(a,1)&&hm_active(a)==0);
    assert(hm_trigger(a,1,1,&patch,127));assert(!hm_finished(a,1));
    hm_kill(a,1);
    puts("Audit reservation: injected IRQ triggers cannot steal a reserved slot; all six published owners valid.");
#endif
    assert(hm_finished(a,HM_HANDLES));assert(!hm_trigger(a,HM_HANDLES,0,&pad[0],127));
    hm_render_native(a,HM_HANDLES,nullptr,65536,actual,&prev[0]);for(auto x:actual)assert(!x);
    printf("Audit stress: %u active blocks across 33 models; native/Q31 bit-identical, steal/retrigger/choke/kill, pitch clamp, live controls and stale handles passed.\n",blocks);
    free(a_mem);free(b_mem);
}
