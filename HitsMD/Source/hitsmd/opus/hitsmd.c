/* ESC_CODE HITSMD - original OP-1 native drum adapter, experimental.
 * Based on user's HITS key/page conventions. FLUKE uses the companion handshake.
 */
#include "opus_plugin.h"
#include "op1fw.h"
#include "hitsmd_core.h"
#include "fluke_link.h"
#include "hitsmd_stems.h"
#include "mod_link.h"
#include "grip_link.h"
#include "drum_provider.h"
#include "drum_params.h"
#include "encoder_speed.h"

static struct opl_self *plugin;
static struct encoder_speed hitsmd_speed;
static void hitsmd_expire(void){hitsmd_speed.burst=0;}
static hm_pool *pool;
static short kit[HM_PADS][8];
static struct opus_engine engine;
static int edit_pad=-1, edit_slot=-1, pad_bank, bank_slot=-1;
static unsigned intercepted, forwarded, push_owned;
static hm_pad edit_patch;
static const struct hits_fluke_link *volatile fluke_link;
static int hold_pressed, cut_owned, engine_mark;
/* Native T1 owns its release; external FLUX/GRIP own theirs. */
static int hold_external;
static const struct hits_mod_delta *mod_table;
static int mod_slot=-1;
static const struct drum_param_pair *direct_table;
static unsigned direct_mask;
static unsigned char model_param_mask[HM_MODELS];
static volatile int previous_mod_slot=-1;
static unsigned kick_peak, previous_peak, kick_lease;
static int kick_slot=-1, previous_kick_slot=-1;
/* Opt-in diagnostics on the mod panel, not the instrument display. No
 * formatting, stats polling, allocation or logging in the audio interrupt. */
static volatile unsigned diag_on, diag_l1, diag_voices, diag_voice_peak,
    diag_block_peak, diag_peak_model;
static unsigned diag_block_cycles;
static unsigned diag_cycles(void){
#ifdef __bfin__
    unsigned cycles; __asm__ volatile("%0 = CYCLES;" : "=d"(cycles) : : "memory"); return cycles;
#else
    static unsigned simulated; return simulated+=100;
#endif
}
static void diag_setting(const char *name,int value){
    (void)name; // diagnostic is the only setting
#ifdef __bfin__
    unsigned irq; __asm__ volatile("cli %0;" : "=d"(irq) : : "memory");
#endif
    diag_on=0;
    diag_voices=diag_voice_peak=diag_block_peak=diag_block_cycles=0;
    diag_peak_model=HM_MODELS;
    diag_on=!!value;
#ifdef __bfin__
    __asm__ volatile("sti %0;" : : "d"(irq) : "memory");
#endif
}
static void diag_panel(void){
    char label[32];
    opus_panel_text(plugin,0,173,35,10,OPUS_COLOR_TEXT,diag_l1?"pool: l1":"pool: ram");
    opus_panel_text(plugin,1,173,53,9,OPUS_COLOR_DIM,diag_on?"diagnostic on":"diagnostic off");
    if(!diag_on){
        for(int i=2;i<6;i++)opus_panel_text(plugin,i,173,70+(i-2)*15,8,OPUS_COLOR_DIM,"");
        return;
    }
    fw_snprintf(label,sizeof label,"max voices: %u",diag_voices);
    opus_panel_text(plugin,2,173,70,8,OPUS_COLOR_DIM,label);
    fw_snprintf(label,sizeof label,"dsp peak: %u us",diag_block_peak/400u);
    opus_panel_text(plugin,3,173,85,8,OPUS_COLOR_TEXT,label);
    fw_snprintf(label,sizeof label,"voice: %u us",diag_voice_peak/400u);
    opus_panel_text(plugin,4,173,100,8,OPUS_COLOR_DIM,label);
    unsigned model=diag_peak_model;
    fw_snprintf(label,sizeof label,"peak: %s-%s",model<HM_MODELS?hm_family(model):"",model<HM_MODELS?hm_model_name(model):"");
    /* OP-1 font expects lower-case letter IDs. */
    for(char *c=label;*c;c++)if(*c>='A'&&*c<='Z')*c+=32;
    opus_panel_text(plugin,5,173,115,8,OPUS_COLOR_DIM,label);
}

static int hitsmd_selected(void){
    int slot=opus_sound_slot(OPUS_FX_DRUM);
    if((unsigned)slot>=8)return 0;
#ifdef __bfin__
    /* R246 verified drum patch object, same lookup as HITS. */
    const unsigned *patch=(const unsigned *)(0x01ddd9a8u+(unsigned)slot*0x38u);
    if(patch[0]!=(unsigned)slot||fw_json_type(patch+1)!=7)return 0;
    const void *meta=fw_json_get(patch+1,"opus");
    if(fw_json_type(meta)!=7)return 0;
    const void *mark=fw_json_get(meta,"mark");
    int type=fw_json_type(mark);
    return (type==1||type==2)&&engine_mark>0&&fw_json_as_int(mark)==engine_mark;
#else
    struct opus_page pg;
    return engine_mark>0&&opus_page_now(&pg)&&pg.module==&engine;
#endif
}
static void mod_publish(int slot,const struct hits_mod_delta *pads){
    mod_slot=(unsigned)slot<8?slot:-1;
    mod_table=mod_slot>=0?pads:0;direct_table=0;direct_mask=0;
}
static void direct_publish(int slot,unsigned mask,const struct drum_param_pair *pads){
    mod_slot=(unsigned)slot<8?slot:-1;
    direct_table=mod_slot>=0?pads:0;
    direct_mask=direct_table?mask&0xffffffu:0;mod_table=0;
}
static unsigned hitsmd_kick_peak(void){
    kick_lease=3;
    int slot=opus_sound_slot(OPUS_FX_DRUM);
    return kick_slot==slot?kick_peak:previous_kick_slot==slot?previous_peak:0;
}
static void finish_companion_block(void){
    if(diag_on){
        unsigned active=hm_active(pool);
        if(active>diag_voices)diag_voices=active;
        if(diag_block_cycles>diag_block_peak)diag_block_peak=diag_block_cycles;
        diag_block_cycles=0;
    }
    stem_finish();previous_mod_slot=(mod_table||direct_table)?mod_slot:-1;mod_table=0;direct_table=0;direct_mask=0;
    previous_peak=kick_peak;previous_kick_slot=kick_slot;kick_peak=0;kick_slot=-1;if(kick_lease)--kick_lease;
}


static unsigned companion_keys(int *edited){
    const struct hits_fluke_link *link=fluke_link;
    *edited=-1;
    return link?link->keys(edited):0;
}
static int fluke_active(unsigned keys){
    return (keys & ((1u<<31)|(1u<<28)))==((1u<<31)|(1u<<28));
}
static int connect_fluke(const struct hits_fluke_link *link){
    if(link && fluke_link==link)return 1;
    if(!link||fluke_link||!link->keys||!link->edit||!link->root||!link->hold||!link->cut)return 0;
    fluke_link=link;return 1;
}
static int hold_key(int pressed){
    if(!pressed){
        if(!hold_pressed)return 0;
        hold_pressed=0;hold_external=0;if(fluke_link)fluke_link->hold(0);return 1;
    }
    if(hold_pressed)return 1;
    if(fw_shift_held() || opus_fn_held())return 0;
    int edited;
    if(!fluke_active(companion_keys(&edited)))return 0;
    hold_pressed=!!fluke_link->hold(1);
    return hold_pressed;
}

// Cache the raw eight native words, not only the decoded controls. Steady
// notes no longer decode, validate and copy a patch on every audio block.
enum { NATIVE_PENDING=1, NATIVE_CHOKE=2 };
struct native_voice { unsigned handle, pad; volatile unsigned pending; short previous; short words[8]; hm_pad base; unsigned char modded; int slot; };

static int clamp(int x,int a,int b){return x<a?a:x>b?b:x;}
static void silence(short *out){for(unsigned i=0;i<128;i++)out[i]=0;}
static int read_pad(const short *par,hm_pad *p){
    uint16_t w[8];
    if(!par)return 0;
    for(unsigned i=0;i<8;i++)w[i]=(uint16_t)par[i];
    return hm_decode(w,p);
}
static void write_pad(volatile short *par,const hm_pad *p){
    uint16_t w[8];
    if(!par||!hm_encode(p,w))return;
    // A model switch rewrites several packed words. Do not let the audio
    // IRQ observe a hybrid old/new patch. Only eight halfword stores here.
#ifdef __bfin__
    unsigned irq;__asm__ volatile("cli %0;" : "=d"(irq) : : "memory");
#endif
    for(unsigned i=0;i<8;i++)if(par[i]!=(short)w[i])par[i]=(short)w[i];
#ifdef __bfin__
    __asm__ volatile("sti %0;" : : "d"(irq) : "memory");
#endif
}
static void init(void *state,int index){
    struct native_voice *v=state;
    v->pending=1;
    __asm__ volatile("" ::: "memory");
    hm_kill(pool,(unsigned)index);
    v->handle=(unsigned)index;
    v->pad=HM_PADS; v->modded=0; v->slot=-1;
    v->previous=0;
    for(unsigned i=0;i<8;i++)v->words[i]=0;
    __asm__ volatile("" ::: "memory");
    v->pending=0;
}
static void note_key(void *state,const short *par,int key,int velocity){
    struct native_voice *v=state;
    // Atomically acquire publication ownership. Retriggers may interrupt the
    // key thread; choke can arrive before the pool has acquired the handle.
#ifdef __bfin__
    unsigned irq;__asm__ volatile("cli %0;" : "=d"(irq) : : "memory");
#endif
    const int acquired=!v->pending;
    if(acquired)v->pending=NATIVE_PENDING;
#ifdef __bfin__
    __asm__ volatile("sti %0;" : : "d"(irq) : "memory");
#endif
    if(!acquired)return;
    hm_pad p;
    // Retire any old mapping before changing its native interpolation/cache.
    hm_kill(pool,v->handle);
    const int slot=opus_sound_slot(OPUS_FX_DRUM);
    v->previous=0;
    v->pad=HM_PADS;
    if(par)for(unsigned i=0;i<8;i++)v->words[i]=par[i];
    if(par && (unsigned)key<HM_PADS && velocity>=1 && velocity<=127 && read_pad(v->words,&p)){
        /* Choke is owned by native OPUS, not both allocators. */
        p.choke=0;
        if(hm_trigger(pool,v->handle,(unsigned)key,&p,(unsigned)velocity)){
            v->pad=(unsigned)key; v->base=p; v->modded=0; v->slot=slot; stem_learn(v->pad);
        }
    }
    // Transfer any deferred native choke before publishing the rendered voice.
#ifdef __bfin__
    __asm__ volatile("cli %0;" : "=d"(irq) : : "memory");
#endif
    if(v->pending&NATIVE_CHOKE)hm_choke(pool,v->handle);
    __asm__ volatile("" ::: "memory");
    v->pending=0;
#ifdef __bfin__
    __asm__ volatile("sti %0;" : : "d"(irq) : "memory");
#endif
}
static int group(const short *par,int key){
    hm_pad p; (void)key;
    return read_pad(par,&p)?p.choke:0;
}
static void choke(void *state){
    struct native_voice *v=state;
#ifdef __bfin__
    unsigned irq;__asm__ volatile("cli %0;" : "=d"(irq) : : "memory");
#endif
    if(v->pending)v->pending|=NATIVE_CHOKE;
    else hm_choke(pool,v->handle);
#ifdef __bfin__
    __asm__ volatile("sti %0;" : : "d"(irq) : "memory");
#endif
}
static int finished(void *state){
    struct native_voice *v=state;
    // If the audio interrupt arrives in the short trigger publication window,
    // do not let the native allocator retire the note before it is ready.
    if(v->pending)return 0;
    __asm__ volatile("" ::: "memory");
    return hm_finished(pool,v->handle);
}
/* Per-machine control mapping. -1 is unavailable, rather than modulating
 * an unrelated or empty parameter slot. Indices follow the pinned kit. */
static const signed char model_mod[HM_MODELS][3]={
 {1,2,5},{1,4,5},{1,2,5},{-1,2,1},{1,2,-1},{1,2,4},{1,4,2},{1,4,2},
 {1,0,2},{-1,7,6},{1,2,3},{1,2,5},{1,2,5},{1,4,5},{1,4,2},{1,4,5},
 {1,4,2},{1,2,4},{1,4,2},{1,4,2},{1,4,2},{1,2,4},{1,2,3},{1,2,6},
 {1,2,3},{1,0,5},{1,2,3},{1,2,3},{1,2,3},{1,2,3},{1,2,-1},{0,-1,-1},{-1,-1,-1}
};
static unsigned char offset_control(unsigned value,int delta,int range){return (unsigned char)hits_mod_relative((int)value,0,range,delta);}
static unsigned mod_pitch(unsigned pitch,int delta){
    /* One octave in either direction, piecewise linear at semitone anchors. */
    static const unsigned ratio[]={32768,34716,36781,38968,41285,43740,46341,49097,52016,55109,58386,61858,65536,69433,73562,77936,82570,87480,92682,98193,104032,110218,116772,123715,131072};
    if(!delta)return pitch;
    delta=clamp(delta,-32767,32767);
    unsigned pos=(unsigned)(delta+32767)*12u;
    unsigned idx=pos/32767u, frac=pos%32767u;
    unsigned scale=idx>=24?ratio[24]:ratio[idx]+((ratio[idx+1]-ratio[idx])*frac)/32767u;
    if(pitch>524288u)pitch=524288u;
    return (pitch>>16)*scale+(pitch&65535u)*(scale>>16)+(((pitch&65535u)*(scale&65535u))>>16);
}
static void apply_mod(hm_pad *p,const struct hits_mod_delta *m){
    const signed char *map=model_mod[p->model];
    const unsigned target[]={LENGTH,TIMBRE,COLOR};
    for(unsigned i=0;i<3;i++)if(map[i]>=0)p->param[map[i]]=offset_control(p->param[map[i]],m->value[target[i]],127);
    p->level=offset_control(p->level,m->value[LEVEL],127);
    p->filter=offset_control(p->filter,(int)m->value[LOW_CUT]-(int)m->value[HIGH_CUT],31);
}
/* Map direct slots and legacy aliases to the same actual controls.
 * Filter directions share one bipolar control; pitch retains its musical span.
 * Two aliases aimed at the same control sum before relative scaling; empty slots are inert. */
static int direct_control(unsigned model,unsigned target){
    if(target>=TARGET_COUNT){
        unsigned i=target-TARGET_COUNT;
        return i<DRUM_PARAM_COUNT&&(model_param_mask[model]&(1u<<i))?(int)i:-1;
    }
    switch(target){
    case LENGTH:return model_mod[model][0];
    case TIMBRE:return model_mod[model][1];
    case COLOR:return model_mod[model][2];
    case LEVEL:return 8;
    case PITCH:return 9;
    case LOW_CUT:return 10;
    case HIGH_CUT:return 10;
    default:return -1;
    }
}
static void direct_apply(hm_pad *p,unsigned *ratio,const struct drum_param_pair *pair){
    int a=direct_control(p->model,pair->target[0]),b=direct_control(p->model,pair->target[1]);
    int x=pair->value[0],y=pair->value[1];
    if(pair->target[0]==HIGH_CUT)x=-x;
    if(pair->target[1]==HIGH_CUT)y=-y;
    if(a==b&&a>=0){x=clamp(x+y,-32767,32767);b=-1;}
    for(unsigned n=0;n<2;n++){
        int i=n?b:a,delta=n?y:x;
        if(!delta||i<0)continue;
        if(i<8)p->param[i]=offset_control(p->param[i],delta,127);
        else if(i==8)p->level=offset_control(p->level,delta,127);
        else if(i==9)*ratio=mod_pitch(*ratio,delta);
        else if(i==10)p->filter=offset_control(p->filter,delta,31);
    }
}
static void render(void *state,short *out,const short *par,const unsigned *pitch){
    struct native_voice *v=state;
    if(v->pending||finished(v)){silence(out);return;}
    hm_pad p;
    int changed=0, ok=0;
    if(par){
        for(unsigned i=0;i<8;i++)changed|=v->words[i]!=par[i];
        if(changed){
            for(unsigned i=0;i<8;i++)v->words[i]=par[i];
            ok=hm_decode((const uint16_t*)v->words,&p);
            if(ok){p.choke=0;if(p.model==v->base.model)v->base=p;}
        }
    }
    // Q31 gain/fade and 2x causal interpolation are fused in the core.
    unsigned ratio=pitch?*pitch:65536u;
    const struct hits_mod_delta *m=mod_table && mod_slot==v->slot && v->pad<HM_PADS?&mod_table[v->pad]:0;
    if(m){
        int active=0;for(unsigned i=0;i<TARGET_COUNT;i++)active|=m->value[i];
        if(!active)m=0;
    }
    const struct drum_param_pair *d=direct_table&&mod_slot==v->slot&&v->pad<HM_PADS&&
        (direct_mask&(1u<<v->pad))?&direct_table[v->pad]:0;
    if(d){p=v->base;direct_apply(&p,&ratio,d);ok=1;v->modded=1;}
    else if(m){p=v->base;apply_mod(&p,m);ratio=mod_pitch(ratio,m->value[PITCH]);ok=1;v->modded=1;}
    else if(v->modded){p=v->base;ok=1;v->modded=0;}
    unsigned measured=diag_on;
#ifdef __bfin__
    if(measured)measured=!!(*(const volatile unsigned *)0xffe02108u&(1u<<11));
#endif
    unsigned start=measured?diag_cycles():0;
    hm_render_native(pool,v->handle,ok?&p:0,ratio,out,&v->previous);
    if(measured){
        unsigned cycles=diag_cycles()-start;
        diag_block_cycles+=cycles;
        if(cycles>diag_voice_peak){diag_peak_model=v->base.model;diag_voice_peak=cycles;}
    }
    stem_capture(v->slot,v->pad,out);
    unsigned model=v->base.model;
    if(kick_lease&&(model==0||model==12||model==13||model==21)&&v->slot==opus_sound_slot(OPUS_FX_DRUM)){
#ifdef __bfin__
        if(!(*(const volatile unsigned *)0xffe02108u&(1u<<11)))return;
#endif
        if(kick_slot!=v->slot){kick_slot=v->slot;kick_peak=0;}
        for(unsigned i=1;i<128;i+=2){int x=out[i];unsigned a=x<0?-x:x;if(a>kick_peak)kick_peak=a;}
    }
}
static int owned(const struct opus_page *pg){
    return pg && pg->kind==OPUS_PAGE_DRUM && pg->where==OPUS_FX_DRUM &&
      pg->t==1 && pg->module==&engine && (unsigned)pg->slot<8 && pg->n>=8 && pg->par && (unsigned)pg->key<HM_PADS;
}
static int note_code(int key){
    return (key>=0x0d&&key<=0x0f)||(key>=0x16&&key<=0x20)||
      (key>=0x27&&key<=0x2a)||(key>=0x30&&key<=0x35);
}
static void page_patch(const struct opus_page *pg,hm_pad *p){
    short w[8];
#ifdef __bfin__
    unsigned irq;__asm__ volatile("cli %0;" : "=d"(irq) : : "memory");
#endif
    for(unsigned i=0;i<8;i++)w[i]=pg->par[i];
#ifdef __bfin__
    __asm__ volatile("sti %0;" : : "d"(irq) : "memory");
#endif
    if(!read_pad(w,p))hm_default((unsigned)pg->key,p);
}
static int retarget(struct opus_page *pg){
    if(!owned(pg))return 0;
    if(edit_slot!=pg->slot)edit_pad=edit_slot=-1;
    if(bank_slot!=pg->slot){bank_slot=pg->slot;pad_bank=0;}
    int target=edit_pad, companion_edit;
    if(fluke_active(companion_keys(&companion_edit)))
        target=(unsigned)companion_edit<HM_PADS?companion_edit:-1;
    // Do not attribute a cached patch to a different pad until the native
    // selection has been verified, including a concurrent sound-slot change.
    if(target!=edit_pad)edit_pad=edit_slot=-1;
    if(target<0)return 1;
    if(pg->key!=target){
        struct opus_page fresh;
        if(!opus_drum_select_key(target)||!opus_page_now(&fresh)||!owned(&fresh)||
           fresh.slot!=pg->slot||fresh.key!=target)return 0;
        *pg=fresh;
    }
    page_patch(pg,&edit_patch);
    edit_slot=pg->slot;edit_pad=target;
    return 1;
}
static unsigned push_bit(int key){return key>=0x3b&&key<=0x3d?1u<<(key-0x3b):0;}
/* FLUKE owns lane deletion; keep Split's matching release even after a
 * page/FN change. Note events during Cut must reach its sequencer. */
static int cut_key(int pressed){
    if(!pressed){
        if(!cut_owned)return 0;
        cut_owned=0;
        fluke_link->cut(0);
        int edited;
        if(fluke_active(companion_keys(&edited))&&(unsigned)edited>=HM_PADS)
            edit_pad=edit_slot=-1;
        return 1;
    }
    if(cut_owned)return 1;
    if(opus_fn_held()||!fluke_link)return 0;
    cut_owned=!!fluke_link->cut(1);
    return cut_owned;
}
static int keyboard(int key,int pressed){
    if(key==0x0c)return !pressed&&cut_owned?cut_key(0):0;
    unsigned push=push_bit(key);
    if(push){
        if(push_owned&push){
            if(!pressed)push_owned&=~push;
            return 1;
        }
        // The native page callback owns edits and the core's save contract.
        // Leave the down event on that route; only pair its release here.
        return 0;
    }
    if(key==0x3e && !pressed && hold_pressed && !hold_external){
        hold_pressed=0;
        if(fluke_link)fluke_link->hold(0);
        return 1;
    }
    if(!note_code(key))return 0;
    int pad=fw_key_to_index(key);
    if((unsigned)pad>=HM_PADS)return 0;
    const unsigned bit=1u<<pad;
    if(intercepted&bit){
        if(!pressed)intercepted&=~bit;
        return 1;
    }
    if(!pressed){forwarded&=~bit;return 0;}
    hitsmd_expire();
    // The global hook and module page may see the same down. If a normal
    // note already belongs to OPUS, never steal its release after Shift.
    if(forwarded&bit)return 0;
    struct opus_page pg;
    if(opus_fn_held()||!opus_page_now(&pg)||!owned(&pg)){
        forwarded|=bit;return 0;
    }
    if(cut_owned){forwarded|=bit;return 0;}
    if(fw_shift_held()){
        short words[8];
        struct opus_page selected;
        if(!opus_drum_select_key(pad)||opus_drum_key(words)!=pad||
           !opus_page_now(&selected)||!owned(&selected)||selected.slot!=pg.slot||selected.key!=pad){
            // Do not publish a companion edit that we could not select.
            forwarded|=bit;return 0;
        }
        if(!read_pad(words,&edit_patch))hm_default((unsigned)pad,&edit_patch);
        edit_pad=pad;edit_slot=pg.slot;
        int companion_edit;
        if(fluke_active(companion_keys(&companion_edit)))fluke_link->edit(pad);
        intercepted|=bit;
        return 1;
    }
    edit_pad=edit_slot=-1;
    int companion_edit;
    if(fluke_active(companion_keys(&companion_edit)))fluke_link->edit(-1);
    forwarded|=bit;
    return 0;
}
static int provider_hold_state(void){int edited;unsigned keys=companion_keys(&edited);return fluke_active(keys)?!!(keys&(1u<<30)):-1;}
static unsigned provider_keyboard(int *edited){unsigned keys=companion_keys(edited);return fluke_active(keys)?keys&0xffffffu:0;}
static void provider_edit(int key,int pressed){
    if(!pressed||opus_fn_held()||!note_code(key)||provider_hold_state()<0)return;
    int pad=fw_key_to_index(key);if((unsigned)pad<HM_PADS)fluke_link->edit(fw_shift_held()?pad:-1);
}
static int external_hold_key(int pressed){
    if(!pressed)return hold_external?hold_key(0):0;
    if(hold_pressed)return hold_external;
    int ok=hold_key(1);if(ok)hold_external=1;return ok;
}
static const volatile struct drum_provider_v1 drum_provider __attribute__((used))={
    DRUM_PROVIDER_TAG,{hitsmd_kick_peak,hitsmd_selected,provider_hold_state,external_hold_key,connect_fluke},mod_publish,provider_keyboard,provider_edit
};
/* Only explicit UI edits may silently select a pad. Draw never changes it. */
static int provider_model(int slot,int pad,int select){
    if((unsigned)slot>=8||(unsigned)pad>=HM_PADS||slot!=opus_sound_slot(OPUS_FX_DRUM)||!hitsmd_selected())return -1;
    short words[8];hm_pad p;
    int key=opus_drum_key(words);
    if(key!=pad&&select&&opus_drum_select_key(pad))key=opus_drum_key(words);
    if(key!=pad||slot!=opus_sound_slot(OPUS_FX_DRUM)||!hitsmd_selected()||!read_pad(words,&p))return -1;
    return p.model;
}
static const char *provider_label(unsigned model,unsigned target){
    if(model>=HM_MODELS)return "";
    int i=direct_control(model,target);
    return i>=0&&i<8?hm_parameter(model,(unsigned)i):"";
}
static const volatile struct drum_params_v1 drum_params __attribute__((used))={
    DRUM_PARAMS_TAG,provider_model,provider_label,direct_publish
};
// Hide a spare slot whenever possible, otherwise the least essential
// secondary timbre control. Preserve the underlying sound-record indices.
// Slot 5 is reserved for pad level; the selected hidden slot receives the old slot 5.
static unsigned ui_param(unsigned model,unsigned slot){
    static const unsigned char hidden[HM_MODELS]={
        7,7,7,7,5,7,5,5,7,5,7,7,6,7,7,7,7,7,7,7,7,7,7,7,5,7,7,7,7,7,5,5,5
    };
    unsigned h=hidden[model<HM_MODELS?model:0];
    return slot==h?5:slot;
}
static int page_turn(struct opus_page *pg,int encoder,int detents){
    if(!owned(pg)||encoder<0||encoder>7||opus_fn_held()){hitsmd_expire();return 0;}
    if(!retarget(pg)){hitsmd_expire();return 1;}
    if(!detents)return 1;
    hm_pad p;page_patch(pg,&p);
    const int shifted=encoder>=4||fw_shift_held(); encoder&=3;
    const int discrete=pad_bank&&encoder>=2;
    const unsigned i=ui_param(p.model,(unsigned)encoder+4u*(unsigned)shifted);
    // Distinct burst ownership for pad, engine, slot, bank, Shift and encoder.
    // Empty controls and Choke/SRR never accumulate an accelerated burst.
    if(discrete||(!(shifted&&encoder==1)&&!pad_bank&&!*hm_parameter(p.model,i))){
        hitsmd_expire();detents=clamp(detents,-32,32);
    }else{
        int tag=encoder+4*shifted+8*pad_bank+16*(p.model+HM_MODELS*(pg->key+HM_PADS*pg->slot));
        detents=clamp(encoder_speed_turn(&hitsmd_speed,plugin,hitsmd_expire,pg->par,tag,detents),-64,64);
    }
    if(shifted&&encoder==1){
      p.level=(unsigned char)clamp(p.level+detents,0,127);
    }else if(pad_bank){
      unsigned char *field[]={&p.level,&p.filter,&p.srr,&p.choke};
      static const int max[]={127,31,15,15};
      *field[encoder]=(unsigned char)clamp(*field[encoder]+detents,0,max[encoder]);
    }else{
      if(*hm_parameter(p.model,i))p.param[i]=(unsigned char)clamp(p.param[i]+detents,0,127);
    }
    write_pad(pg->par,&p);
    if(edit_pad==pg->key&&edit_slot==pg->slot)edit_patch=p;
    return 1;
}
static int page_key(struct opus_page *pg,int key,int pressed){
    if(key==0x0c){
        if(cut_owned)return cut_key(pressed);
        return owned(pg)?cut_key(pressed):0;
    }
    unsigned push=push_bit(key);
    if(push&&(push_owned&push)){
        if(!pressed)push_owned&=~push;
        return 1;
    }
    if(key==HITS_FLUKE_CONNECT_KEY)
        return !pressed && owned(pg) && connect_fluke(pg->inst);
    if(!owned(pg))return 0;
    if(key==0x3e){
        if(!pressed && hold_pressed && !hold_external){
            hold_pressed=0;
            if(fluke_link)fluke_link->hold(0);
            return 1;
        }
        return hold_external?0:hold_key(pressed);
    }
    // Core 2.67+ routes module controls to the module page. Keep the global
    // key hook as the early route; if it passed the key, this is idempotent.
    if(note_code(key))return keyboard(key,pressed);
    if(opus_fn_held())return 0;
    if(!push||!pressed)return 0;
    if(fw_shift_held()&&key!=0x3d)return 0;
    hitsmd_expire();
    push_owned|=push;
    if(!retarget(pg))return 1;
    hm_pad p;page_patch(pg,&p);
    if(key==0x3d&&fw_shift_held()){pad_bank=!pad_bank;return 1;}
    if(key==0x3c)p.choke=(p.choke+1)&15;
    else if(key==0x3d)p.srr=(p.srr+1)&15;
    else {
        p.model=(p.model+1)%HM_MODELS;
        for(unsigned i=0;i<8;i++)p.param[i]=64;
    }
    write_pad(pg->par,&p);
    if(edit_pad==pg->key&&edit_slot==pg->slot)edit_patch=p;
    return 1;
}
static void logo(void){
    // HITS block-letter construction, HITSMD extended in the same 2px grid.
    static const unsigned char glyphs[6][7]={
        {5,5,5,7,5,5,5},{7,2,2,2,2,2,7},{31,4,4,4,4,4,4},
        {15,8,8,15,1,1,15},{17,27,21,21,17,17,17},{14,9,9,9,9,9,14}
    };
    static const unsigned char widths[]={3,3,5,4,5,4};
    for(int shadow=1;shadow>=0;--shadow){
        int x=8+shadow;
        for(unsigned letter=0;letter<6;letter++){
            unsigned w=widths[letter];
            for(unsigned row=0;row<7;row++){
                for(unsigned col=0;col<w;){
                    unsigned start=col;
                    if(!(glyphs[letter][row]&(1u<<(w-1-col)))){col++;continue;}
                    do{col++;}while(col<w&&(glyphs[letter][row]&(1u<<(w-1-col))));
                    int y=7+2*(int)row+2*shadow;
                    opus_page_fill(x+2*(int)start,y,x+2*(int)col-1,y+1,
                                   shadow?OPUS_COLOR_OFF:OPUS_COLOR_DIM);
                }
            }
            x+=2*(int)w+2;
        }
    }
}
static void small_keyboard(unsigned lanes,int edited){
    // HITS 24-key geometry: 14 white, 10 black keys, original transformed bounds.
    static const unsigned char white[]={0,2,4,6,7,9,11,12,14,16,18,19,21,23};
    static const unsigned char black[]={1,3,5,8,10,13,15,17,20,22};
    static const unsigned char after[]={0,1,2,4,5,7,8,9,11,12};
    for(unsigned i=0;i<14;i++){
        int x=111+7*(int)i;
        opus_page_fill(x,8,x+6,30,OPUS_COLOR_BACK);
        opus_page_fill(x+1,9,x+5,29,edited==white[i]?OPUS_COLOR_E4:(lanes&(1u<<white[i]))?OPUS_COLOR_E2:OPUS_COLOR_DIM);
    }
    for(unsigned i=0;i<10;i++){
        int x=115+7*after[i];
        opus_page_fill(x,8,x+5,21,OPUS_COLOR_DIM);
        opus_page_fill(x+1,9,x+4,20,edited==black[i]?OPUS_COLOR_E4:(lanes&(1u<<black[i]))?OPUS_COLOR_E2:OPUS_COLOR_BACK);
    }
}
static void lower_label(char *out,const char *s){
    unsigned i=0;for(;i<15&&s[i];i++)out[i]=(char)(s[i]>='A'&&s[i]<='Z'?s[i]+32:s[i]);out[i]=0;
}
static void clear_black(void){
    int rows=0;
    unsigned short *pixels=opus_page_pixels(&rows);
    if(pixels && (rows==320||rows==376||rows==400)){
        if(!((uintptr_t)pixels&3u)){
            typedef unsigned int pixel_pair __attribute__((may_alias));
            for(int x=0;x<rows;x++){
                pixel_pair *column=(pixel_pair *)(pixels+256*x);
                for(int y=0;y<rows/4;y++)column[y]=0;
            }
        }else for(int x=0;x<rows;x++){
            unsigned short *column=pixels+256*x;
            for(int y=0;y<rows/2;y++)column[y]=0;
        }
    }else opus_page_fill(0,0,319,146,OPUS_COLOR_BACK);
}
static void format_note(char *out,unsigned size,int note,int editing){
    static const char *const notes[]={"c","c#","d","d#","e","f","f#","g","g#","a","a#","b"};
    if(note<0||note>127){fw_snprintf(out,size,"select pad");return;}
    fw_snprintf(out,size,editing?"edit %s%d":"%s%d",notes[note%12],note/12-1);
}
static void page(void){
    struct opus_page pg;
    if(!opus_page_now(&pg)||!owned(&pg))return;
    // Do not change the current key from the display thread; only the editor does that.
    int companion_edit;
    unsigned keys=companion_keys(&companion_edit);
    int own_edit=pg.slot==edit_slot&&edit_pad>=0&&
        (!fluke_active(keys)||companion_edit==edit_pad);
    int focus=own_edit?edit_pad:pg.key;
    hm_pad p;
    if(focus==pg.key)page_patch(&pg,&p);
    else p=edit_patch;
    const int shifted=fw_shift_held();
    const int bank=bank_slot==pg.slot&&pad_bank;
    const int colors[]={OPUS_COLOR_E1,OPUS_COLOR_E2,OPUS_COLOR_E3,OPUS_COLOR_E4};
    const int label_color=OPUS_COLOR_DIM, footer_color=OPUS_COLOR_DIM;
    char text[24],family[16],model[16];
    const int active=fluke_active(keys);
    const int editing=own_edit && (unsigned)focus<HM_PADS;
    const int lanes_visible=active&&(keys&(1u<<29));
    const int visible=!active||lanes_visible||previous_mod_slot==pg.slot;
    clear_black();
    unsigned lanes=active?(lanes_visible?keys&0xffffffu:0):((unsigned)focus<HM_PADS?1u<<focus:0);
    // Cache the unchanged logo and keyboard. The documented still cache keeps
    // lit pixels only; clear_black precedes it so black gaps never pick up OS art.
    unsigned art_key=visible?(0x80000000u|lanes|((unsigned)(editing?focus+1:0)<<24)):0;
    if(!opus_page_still(plugin,art_key)){
        logo();
        if(visible)small_keyboard(lanes,editing?focus:-1);
        opus_page_still_done(plugin);
    }
    format_note(text,sizeof text,editing?53+focus:active?fluke_link->root():53+focus,editing);
    opus_page_text_right(plugin,1,311,9,12,editing?colors[3]:OPUS_COLOR_TEXT,text);
    if(visible&&active&&editing&&(keys&(1u<<30))){
        format_note(text,sizeof text,fluke_link->root(),0);
    }else text[0]=0;
    opus_page_text_right(plugin,13,244,9,12,OPUS_COLOR_TEXT,text);
    lower_label(family,hm_family(p.model));lower_label(model,hm_model_name(p.model));
    fw_snprintf(text,sizeof text,"%s-%s",family,model);
    opus_page_text_centre(plugin,2,160,48,32,OPUS_COLOR_TEXT,text);
    // The four footer captions share the existing Hold typography. Only the
    // state dots carry colour; Keep Hold visible even without a companion.
    // Its red dot is hollow when unavailable or off, filled when latched.
    opus_page_dot(10,138,2,1,colors[0]);
    opus_page_dot(88,138,2,1,colors[1]);
    opus_page_dot(166,138,2,1,colors[2]);
    opus_page_dot(244,138,2,!!(active&&(keys&(1u<<30))),colors[3]);
    opus_page_text(plugin,0,16,133,9,footer_color,"engine");
    fw_snprintf(text,sizeof text,"choke %02u",(unsigned)p.choke);
    opus_page_text(plugin,3,94,133,9,footer_color,text);
    if(p.srr)fw_snprintf(text,sizeof text,"srr %02u",(unsigned)p.srr);
    else fw_snprintf(text,sizeof text,"srr off");
    opus_page_text(plugin,14,172,133,9,footer_color,text);
    static const char *const pad_labels[]={"level","filter","srr","choke"};
    unsigned pad_values[]={p.level,p.filter,p.srr,p.choke};
    for(int i=0;i<4;i++){
        int x=8+i*78, index=(int)ui_param(p.model,(unsigned)(i+4*shifted));
        int level=shifted&&i==1;
        lower_label(text,level?"level":bank?pad_labels[i]:hm_parameter(p.model,(unsigned)index));
        opus_page_text(plugin,4+i,x,93,11,label_color,text);
        unsigned value=level?p.level:bank?pad_values[i]:p.param[index];
        if(!text[0]){opus_page_text(plugin,8+i,x,107,18,colors[i],"-");continue;}
        fw_snprintf(text,sizeof text,"%u",value);
        opus_page_text(plugin,8+i,x,107,18,colors[i],text);
    }
    opus_page_text(plugin,12,250,133,9,footer_color,"hold");
}
int opl_init(struct opl_self *self){
    plugin=self;hitsmd_expire();
    // The pool is touched by both native note callbacks and the audio thread,
    // so its address must stay stable; a movable lease is not safe here.
    // Cap the permanent L1 request to 4.5 KiB; leave the rest for companions.
    unsigned bytes=(unsigned)(hm_size()+hm_align()-1);
    void *mem=bytes<=4608?opus_fast(self,bytes):0;
    diag_l1=mem!=0;
    if(!mem)mem=opus_alloc_audio(self,bytes);
    if(!mem)return -1;
    uintptr_t aligned=((uintptr_t)mem+hm_align()-1)&~(uintptr_t)(hm_align()-1);
    pool=hm_init((void *)aligned);
    if(!pool)return -2;
    for(unsigned i=0;i<HM_PADS;i++){hm_pad p;hm_default(i,&p);write_pad(kit[i],&p);}
    for(unsigned m=0;m<HM_MODELS;m++){
        unsigned mask=0;for(unsigned i=0;i<8;i++)if(hm_parameter(m,i)[0])mask|=1u<<i;
        model_param_mask[m]=(unsigned char)mask;
    }
    engine.size=sizeof engine;engine.name="hitsmd";
    engine.voice=sizeof(struct native_voice);engine.init=init;
    engine.render=render;engine.page=page;
    engine.flags=OPUS_ENGINE_DRUM|OPUS_ENGINE_OWN_LFO;
    engine.finished=finished;engine.keys=kit;engine.note_key=note_key;
    engine.group=group;engine.choke=choke;engine.page_key=page_key;engine.page_turn=page_turn;
    engine_mark=opus_engine_add(self,&engine);if(engine_mark<0)return -3;
    diag_setting("diagnostic",opus_setting(self,"diagnostic"));
    opus_on_setting(self,diag_setting);
    opus_on_panel(self,diag_panel);
    opus_on_key(self,keyboard);
    opus_on_block_end(self,finish_companion_block);
    return 0;
}

#ifdef HM_FREESTANDING
void *memcpy(void *dst,const void *src,size_t bytes){
    unsigned char *d=dst;const unsigned char *s=src;
    while(bytes--)*d++=*s++;
    return dst;
}
void *memset(void *dst,int value,size_t bytes){
    unsigned char *d=dst;while(bytes--)*d++=(unsigned char)value;
    return dst;
}
#endif
