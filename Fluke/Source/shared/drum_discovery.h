/* Discover installed optional partners only on OP_Main, never in the audio callback. */
#ifndef ESC_DRUM_DISCOVERY_H
#define ESC_DRUM_DISCOVERY_H
#include "drum_provider.h"
#ifdef __bfin__
#include <stdbool.h>
/* The bare C toolchain has no libc string header or memcmp export. */
static int drum_memcmp(const void *av,const void *bv,unsigned n){
    const unsigned char *a=av,*b=bv;for(unsigned i=0;i<n;++i)if(a[i]!=b[i])return 1;return 0;
}
#define memcmp drum_memcmp
#include "trace_presence.h"
#undef memcmp
static const struct drum_provider_v1 *drum_find(const unsigned char *r,unsigned bytes,const char *id,unsigned id_size){
    static const char tag[16]=DRUM_PROVIDER_TAG;
    unsigned base,size;
    if(!stats_plugin_image(r,bytes,id,id_size,&base,&size)||size<sizeof(struct drum_provider_v1))return 0;
    const unsigned char *image=(const unsigned char *)(unsigned long)base;
    for(unsigned i=0;i<=size-sizeof(struct drum_provider_v1);i+=4){
        if(image[i]!='e'||drum_memcmp(image+i,tag,16))continue;
        int valid=1;
        for(unsigned j=0;j<8;++j){unsigned a=stats_u32(image+i+16+4*j);if((a&1)||a<base||a>=base+size)valid=0;}
        if(valid)return (const struct drum_provider_v1 *)(image+i);
    }
    return 0;
}
static unsigned char drum_stats_record[32768];
static void drum_discover(const struct drum_provider_v1 **hits,const struct drum_provider_v1 **hitsmd){
    static unsigned wait;
    if(*hits&&*hitsmd)return;
    if(wait++%256)return;
    int n=opus_stats(drum_stats_record,sizeof drum_stats_record);
    if(n<=0||n>(int)sizeof drum_stats_record)return;
    if(!*hits)*hits=drum_find(drum_stats_record,(unsigned)n,"esc.hits",sizeof "esc.hits");
    if(!*hitsmd)*hitsmd=drum_find(drum_stats_record,(unsigned)n,"esc.hitsmd",sizeof "esc.hitsmd");
}
#else
static void drum_discover(const struct drum_provider_v1 **hits,const struct drum_provider_v1 **hitsmd){(void)hits;(void)hitsmd;}
#endif
static const struct drum_provider_v1 *drum_selected(const struct drum_provider_v1 *hits,const struct drum_provider_v1 *hitsmd){
    if(hitsmd&&hitsmd->grip.selected())return hitsmd;
    return hits&&hits->grip.selected()?hits:0;
}
#endif
