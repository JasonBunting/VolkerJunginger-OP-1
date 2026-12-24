/* HITSMD mono pad stems, one block of subscriber-gated accumulation. */
#ifndef ESC_HITSMD_STEMS_H
#define ESC_HITSMD_STEMS_H
#include "hits_stems.h"
static volatile unsigned learned_map=HITS_STEM_EMPTY, learn_active, learn_epoch;
static unsigned stem_mask, stem_map, stem_epoch, stem_written, stem_renewed;
static int stem_slot=-1;
static int stem_sum[HITS_STEMS][HITS_STEM_FRAMES];
static void stem_enable(int enabled){
#ifdef __bfin__
    unsigned irq; __asm__ volatile("cli %0;" : "=d"(irq) : : "memory");
#endif
    if(enabled && !learn_active){learned_map=HITS_STEM_EMPTY; ++learn_epoch;}
    learn_active=!!enabled;
#ifdef __bfin__
    __asm__ volatile("sti %0;" : : "d"(irq) : "memory");
#endif
}
static void stem_learn(unsigned pad){
    if(pad>=24 || !learn_active)return;
#ifdef __bfin__
    unsigned irq; __asm__ volatile("cli %0;" : "=d"(irq) : : "memory");
#endif
    if(learn_active){
        unsigned map=learned_map;
        for(unsigned lane=0;lane<HITS_STEMS;++lane){
            unsigned assigned=hits_stem_pad(map,lane);
            if(assigned==pad)break;
            if(assigned==HITS_STEM_NO_PAD){
                unsigned shift=lane*HITS_STEM_PAD_BITS;
                learned_map=(map & ~(HITS_STEM_NO_PAD<<shift)) | (pad<<shift);
                break;
            }
        }
    }
#ifdef __bfin__
    __asm__ volatile("sti %0;" : : "d"(irq) : "memory");
#endif
}
static inline void stem_capture(int slot,unsigned pad,const short *out){
    if(!stem_mask || pad>=24 || slot!=stem_slot)return;
#ifdef __bfin__
    /* Same R246 audio-interrupt guard as the HITS provider. */
    if(!(*(const volatile unsigned *)0xffe02108u & (1u<<11)))return;
#endif
    unsigned map=stem_map;
    if(map==HITS_STEM_DYNAMIC){
        if(!learn_active || stem_epoch!=learn_epoch)return;
        map=learned_map;
    }
    for(unsigned lane=0;lane<HITS_STEMS;++lane){
        unsigned bit=1u<<lane;
        if(!(stem_mask&bit)||hits_stem_pad(map,lane)!=pad)continue;
        int *dst=stem_sum[lane];
        if(stem_written&bit){for(unsigned i=0;i<HITS_STEM_FRAMES;++i)dst[i]+=out[2*i+1];}
        else{for(unsigned i=0;i<HITS_STEM_FRAMES;++i)dst[i]=out[2*i+1]; stem_written|=bit;}
    }
}
static int stem_block(unsigned mask,unsigned pads,short *out){
    const int slot=opus_sound_slot(OPUS_FX_DRUM);
    unsigned old=stem_written&mask&HITS_STEM_MASK;
    if(slot!=stem_slot||(unsigned)slot>=8)old=0;
    if(pads!=stem_map || (pads==HITS_STEM_DYNAMIC && (!learn_active || stem_epoch!=learn_epoch))) old=0;
    if(old && out){
        for(unsigned lane=0;lane<HITS_STEMS;++lane){
            unsigned bit=1u<<lane;
            if(!(mask&bit))continue;
            for(unsigned i=0;i<HITS_STEM_FRAMES;++i){
                int x=(old&bit)?stem_sum[lane][i]:0;
                out[lane*HITS_STEM_FRAMES+i]=(short)(x>32767?32767:x< -32768?-32768:x);
            }
        }
    }
    stem_mask=(unsigned)slot<8?mask&HITS_STEM_MASK:0;stem_slot=slot;stem_map=pads;stem_epoch=learn_epoch;
    stem_written=0;stem_renewed=1;
    return old && out;
}
static void stem_finish(void){
    if(!stem_renewed)stem_mask=stem_written=0;
    stem_renewed=0;
}
static const volatile struct hitsmd_stems_v1 hitsmd_stems __attribute__((used))={HITSMD_STEMS_TAG,stem_block,stem_enable};
#endif
