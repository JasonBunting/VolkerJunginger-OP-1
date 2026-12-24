#include "hitsmd_core.h"
// No standard C++ headers required on a bare-metal cross compiler.
inline void* operator new(size_t, void* p) noexcept { return p; }
#include "engine.cpp"
namespace {
struct Slot {
    mdkit::Voice voice;
    hm_pad patch;
    unsigned pad, velocity, age, fade, ratio;
    opxy::u32 pitch;
    int owner;
    volatile uint8_t reserved; // key-thread mutation may be interrupted by another note
    int32_t gain;
    int32_t params[8];
};
int32_t gain(unsigned level, unsigned velocity) {
    // At most one calculation when level changes; Q31 full-scale at 127/127.
    const unsigned product=level*velocity;
    // Exact quotient, with only 32-bit arithmetic (no __udivdi3).
    constexpr unsigned scale=2147483647u, divisor=127u*127u;
    return int32_t(product*(scale/divisor) + (product*(scale%divisor))/divisor);
}
}
enum : uint8_t { HANDLE_BUSY=1, HANDLE_CHOKE=2, HANDLE_CANCEL=4 };
struct hm_pool {
    mdkit::Shared shared;
    Slot slots[HM_VOICES];
    unsigned clock;
    volatile int8_t handle_slot[HM_HANDLES];
    volatile uint8_t handle_busy[HM_HANDLES];
};
static Slot* lookup(hm_pool* p,unsigned h) {
    const int i=p->handle_slot[h];
    // The handle is published only after the slot is completely initialized.
    __asm__ volatile("" ::: "memory");
    return i>=0 && i<HM_VOICES && !p->slots[i].reserved && p->slots[i].owner==int(h)?&p->slots[i]:nullptr;
}
size_t hm_size(){return sizeof(hm_pool);}
size_t hm_align(){return alignof(hm_pool);}
hm_pool* hm_init(void* storage){
    if (!storage || (reinterpret_cast<uintptr_t>(storage)%hm_align())) return nullptr;
    auto* p=new(storage) hm_pool{};
    for(auto& s:p->slots) s.owner=-1;
    for(auto& i:p->handle_slot) i=-1;
    return p;
}
int hm_valid(const hm_pad* p){
    if(!p||p->model>=HM_MODELS||p->level>127||p->choke>15||p->filter>31||p->srr>15)return 0;
    for(auto v:p->param) if(v>127)return 0;
    return 1;
}
void hm_default(unsigned pad,hm_pad* p){
    if(!p)return;
    *p=hm_pad{};
    mdkit::drum_defaults(53+(pad%HM_PADS),&p->model,p->param);
    p->level=100; p->filter=16;
}
int hm_encode(const hm_pad* p,uint16_t w[8]){
    if(!w||!hm_valid(p))return 0;
    for(unsigned i=0;i<4;i++)w[i]=uint16_t(p->param[2*i]|(p->param[2*i+1]<<7));
    w[4]=p->model; w[5]=uint16_t(p->level|(p->choke<<7));
    w[6]=uint16_t(p->filter|(p->srr<<5)); w[7]=1;
    return 1;
}
int hm_decode(const uint16_t w[8],hm_pad* p){
    if(!w||!p||w[7]!=1||w[4]>=HM_MODELS||w[5]>2047||w[6]>511)return 0;
    hm_pad r{};
    for(unsigned i=0;i<4;i++){
        if(w[i]>16383)return 0;
        r.param[2*i]=w[i]&127;r.param[2*i+1]=w[i]>>7;
    }
    r.model=w[4];r.level=w[5]&127;r.choke=w[5]>>7;
    r.filter=w[6]&31;r.srr=w[6]>>5;
    *p=r;return 1;
}
static void forget(hm_pool* p, Slot* s){
    if(s->owner>=0 && p->handle_slot[s->owner]==s-p->slots)p->handle_slot[s->owner]=-1;
    // Unpublish before any slot fields are overwritten.
    __asm__ volatile("" ::: "memory");
    s->owner=-1;
}
static int32_t parameter(unsigned model,unsigned i,unsigned raw){
    return !mdkit::kit::model[model].labels[i][0]?0:
           raw==127?2147483647:int32_t(raw*16909320u);
}
static void prepare(Slot& s){
    for(unsigned i=0;i<8;i++)s.params[i]=parameter(s.patch.model,i,s.patch.param[i]);
}
static void prepare_fx(Slot& s,hm_pool* p){
    const int32_t fx[2]={int32_t(s.patch.filter)-16,s.patch.srr};
    mdkit::drum_pad(s.voice,p->shared,s.pad,fx);
}
// Save/restore the actual interrupt mask, also when called from the audio IRQ.
// Only bounded allocator bookkeeping (six slots) is protected; never DSP.
namespace {
struct VoiceGuard {
#ifdef __bfin__
    unsigned mask;
    VoiceGuard(){__asm__ volatile("cli %0;" : "=d"(mask) : : "memory");}
    ~VoiceGuard(){__asm__ volatile("sti %0;" : : "d"(mask) : "memory");}
#else
    VoiceGuard(){__asm__ volatile("" ::: "memory");}
    ~VoiceGuard(){__asm__ volatile("" ::: "memory");}
#endif
    VoiceGuard(const VoiceGuard&)=delete;
    VoiceGuard& operator=(const VoiceGuard&)=delete;
};
}
int hm_trigger(hm_pool* p,unsigned h,unsigned pad,const hm_pad* patch,unsigned vel){
    if(!p||h>=HM_HANDLES||pad>=HM_PADS||!hm_valid(patch)||vel>127||vel==0)return 0;
    Slot* s=nullptr;
    unsigned age;
    {
        VoiceGuard guard;
        if(p->handle_busy[h])return 0;
        s=lookup(p,h);
        if(!s){
            if(p->handle_slot[h]>=0)return 0; // slot already reserved
            for(auto& q:p->slots)if(!q.reserved&&q.owner<0){s=&q;break;}
            if(!s){
                for(auto& q:p->slots)if(!q.reserved&&(!s||(p->clock-q.age)>(p->clock-s->age)))s=&q;
            }
        }
        if(!s)return 0;
        // Atomic selection + reservation: no IRQ can steal this candidate
        // between lookup and setting reserved.
        p->handle_busy[h]=HANDLE_BUSY;
        s->reserved=1;
        age=++p->clock;
        if(patch->choke)for(auto& q:p->slots)
            if(&q!=s&&!q.reserved&&q.owner>=0&&q.patch.choke==patch->choke&&!q.fade)q.fade=128;
    }
#ifdef HM_AUDIT_REENTRY
    extern void hm_audit_reserved(hm_pool*,unsigned);
    hm_audit_reserved(p,h);
#endif
    forget(p,s);
    s->owner=int(h);s->patch=*patch;s->pad=pad;s->velocity=vel;s->age=age;s->fade=0;
    s->gain=gain(patch->level,vel);prepare(*s);
    s->ratio=65536u;s->pitch=md::kit::middle_c;
    // Reset metadata; each member reset on the first render (no union copy).
    mdkit::initialize(s->voice,p->shared,h);
    mdkit::drum_select(s->voice,p->shared,pad,patch->model);
    mdkit::start(s->voice,p->shared,pad);
    prepare_fx(*s,p);
    // Key-thread triggers must not expose a half-initialized slot to render.
    {
        VoiceGuard guard;
        const unsigned pending=p->handle_busy[h];
        if(pending&HANDLE_CANCEL){
            forget(p,s);
        }else{
            if(pending&HANDLE_CHOKE)s->fade=128;
            p->handle_slot[h]=int8_t(s-p->slots);
        }
        s->reserved=0;
        p->handle_busy[h]=0;
        return !(pending&HANDLE_CANCEL);
    }
}
int hm_finished(const hm_pool* p,unsigned h){
    if(!p||h>=HM_HANDLES)return 1;
    return !p->handle_busy[h] && p->handle_slot[h]<0;
}
unsigned hm_active(const hm_pool* p){
    unsigned n=0;if(p) for(auto& s:p->slots)n+=s.owner>=0;return n;
}
void hm_kill(hm_pool* p,unsigned h){
    if(!p||h>=HM_HANDLES)return;
    VoiceGuard guard;
    if(p->handle_busy[h])p->handle_busy[h]|=HANDLE_CANCEL;
    else if(auto* s=lookup(p,h))forget(p,s);
}
void hm_choke(hm_pool* p,unsigned h){
    if(!p||h>=HM_HANDLES)return;
    VoiceGuard guard;
    if(p->handle_busy[h])p->handle_busy[h]|=HANDLE_CHOKE;
    else if(auto* s=lookup(p,h))if(!s->fade)s->fade=128;
}
void hm_render(hm_pool* p,unsigned h,const hm_pad* live,int32_t out[HM_BLOCK]){
    hm_render_pitch(p,h,live,65536u,out);
}
// Keep synthesis and voice retirement common; specialize just the output stage.
// The native sink fuses Q31 gain/fade and 2x interpolation into one pass.
static Slot* synthesize(hm_pool* p,unsigned h,const hm_pad* live,unsigned ratio,int32_t* out){
    auto* s=p&&h<HM_HANDLES?lookup(p,h):nullptr;
    if(!s)return nullptr;
    if(hm_valid(live)&&live->model==s->patch.model){
        if(live->level!=s->patch.level){s->gain=gain(live->level,s->velocity);s->patch.level=live->level;}
        for(unsigned i=0;i<8;i++)if(s->patch.param[i]!=live->param[i]){
            s->params[i]=parameter(s->patch.model,i,live->param[i]);s->patch.param[i]=live->param[i];
        }
        const bool fx_changed=live->filter!=s->patch.filter||live->srr!=s->patch.srr;
        if(fx_changed){s->patch.filter=live->filter;s->patch.srr=live->srr;prepare_fx(*s,p);}
        if(s->patch.choke!=live->choke)s->patch.choke=live->choke;
    }
    if(ratio!=s->ratio){
        s->ratio=ratio;
        ratio=ratio<8192u?8192u:ratio>524288u?524288u:ratio;
        const unsigned base=md::kit::middle_c;
        s->pitch=ratio==65536u?base:(base>>16)*ratio+(((base&65535u)*(ratio>>16)))+(((base&65535u)*(ratio&65535u))>>16);
    }
    mdkit::render_prepared(s->voice,p->shared,out,s->params,&s->pitch);
    return s;
}
struct Q31Sink {
    int32_t* out;
    void put(unsigned i,int32_t x){out[i]=x;}
};
struct NativeSink {
    short* out;
    int previous;
    void put(unsigned i,int32_t x){
        const int next=x>>16;
        out[2*i]=short((previous+next)>>1);
        out[2*i+1]=short(next);
        previous=next;
    }
};
// Generators are bounded to Q31 half-scale. Full gain is exact for that range.
static inline int32_t full_gain(int32_t x){return x-(x>0);}
template<class Sink> static void output_block(hm_pool* p,Slot* s,const int32_t* block,Sink& sink){
    unsigned fade=s->fade;
    const int32_t g=s->gain;
    if(!g){
        for(unsigned i=0;i<HM_BLOCK;i++)sink.put(i,0);
        fade=fade>HM_BLOCK?fade-HM_BLOCK:0;
    }else if(fade){
        for(unsigned i=0;i<HM_BLOCK;i++){
            const int32_t f=fade==128?2147483647:int32_t(fade<<24);
            sink.put(i,opxy::q31::multiply(opxy::q31::multiply(block[i],g),f));
            if(fade)--fade;
        }
    }else if(g==2147483647){
        for(unsigned i=0;i<HM_BLOCK;i++)sink.put(i,full_gain(block[i]));
    }else{
        for(unsigned i=0;i<HM_BLOCK;i++)sink.put(i,opxy::q31::multiply(block[i],g));
    }
    const bool ended=(s->fade&&!fade)||mdkit::finished(s->voice,p->shared);
    s->fade=fade;
    if(ended)forget(p,s);
}
void hm_render_pitch(hm_pool* p,unsigned h,const hm_pad* live,unsigned ratio,int32_t out[HM_BLOCK]){
    if(!out)return;
    auto* s=synthesize(p,h,live,ratio,out);
    if(!s){for(unsigned i=0;i<HM_BLOCK;i++)out[i]=0;return;}
    Q31Sink sink{out};output_block(p,s,out,sink);
}
void hm_render_native(hm_pool* p,unsigned h,const hm_pad* live,unsigned ratio,short out[2*HM_BLOCK],short* previous){
    if(!out||!previous)return;
    int32_t block[HM_BLOCK];
    auto* s=synthesize(p,h,live,ratio,block);
    if(!s){for(unsigned i=0;i<2*HM_BLOCK;i++)out[i]=0;return;}
    NativeSink sink{out,*previous};output_block(p,s,block,sink);
    *previous=short(sink.previous);
}
const char* hm_model_name(unsigned model){return model<HM_MODELS?mdkit::model_name(model):"";}
const char* hm_family(unsigned m){return m<13?"TRX":m<21?"EFM":m<30?"P-I":m<33?"GND":"";}
const char* hm_parameter(unsigned m,unsigned s){return m<HM_MODELS?mdkit::parameter_name(m,s):"";}
