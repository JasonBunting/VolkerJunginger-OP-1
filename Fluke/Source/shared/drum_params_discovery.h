/* Included after drum_discovery.h, from FLUX only. */
#ifndef ESC_DRUM_PARAMS_DISCOVERY_H
#define ESC_DRUM_PARAMS_DISCOVERY_H
#include "drum_params.h"
#ifdef __bfin__
static const struct drum_params_v1 *drum_find_params(const unsigned char *r,unsigned bytes){
    static const char tag[16]=DRUM_PARAMS_TAG;
    unsigned base,size;
    if(!stats_plugin_image(r,bytes,"esc.hitsmd",sizeof "esc.hitsmd",&base,&size)||
       size<sizeof(struct drum_params_v1))return 0;
    const unsigned char *image=(const unsigned char *)(unsigned long)base;
    for(unsigned i=0;i<=size-sizeof(struct drum_params_v1);i+=4){
        if(image[i]!='e'||drum_memcmp(image+i,tag,16))continue;
        int valid=1;
        for(unsigned j=0;j<3;j++){unsigned a=stats_u32(image+i+16+4*j);if((a&1)||a<base||a-base>=size)valid=0;}
        if(valid)return (const struct drum_params_v1 *)(image+i);
    }
    return 0;
}
static void drum_discover_params(const struct drum_params_v1 **out){
    static unsigned wait;
    if(*out||wait++%256)return;
    int n=opus_stats(drum_stats_record,sizeof drum_stats_record);
    if(n>0&&n<=(int)sizeof drum_stats_record)*out=drum_find_params(drum_stats_record,(unsigned)n);
}
#else
static void drum_discover_params(const struct drum_params_v1 **out){(void)out;}
#endif
#endif
