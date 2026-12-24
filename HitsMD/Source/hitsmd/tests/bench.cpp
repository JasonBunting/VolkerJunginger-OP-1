#include "hitsmd_core.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <chrono>
#include <cstdint>
int main(){
    void *s=nullptr; assert(!posix_memalign(&s,hm_align()<sizeof(void*)?sizeof(void*):hm_align(),hm_size()));
    auto* p=hm_init(s); int32_t out[64]; hm_pad a; unsigned long long worst=0, sum=0;unsigned worstmodel=0; unsigned checksum=0;
    for(unsigned m=0;m<HM_MODELS;m++){
        hm_default(0,&a);a.model=m;for(auto& x:a.param)x=64;
        a.level=127;a.srr=0;a.filter=16;
        auto t=std::chrono::steady_clock::now();
        for(unsigned b=0;b<1536;b++){
            if(b%16==0)for(unsigned h=0;h<6;h++)assert(hm_trigger(p,h,h,&a,127));
            for(unsigned h=0;h<6;h++){hm_render(p,h,nullptr,out);checksum+=(unsigned)out[b%64];}
        }
        auto elapsed=(unsigned long long)std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-t).count();
        sum+=elapsed;if(elapsed>worst){worst=elapsed;worstmodel=m;}
    }
    printf("6 voices, 33 models, 1536 blocks/model: %llu us total; worst %s-%s %llu us; checksum %08x\n",sum,hm_family(worstmodel),hm_model_name(worstmodel),worst,checksum);
    free(s);
}
