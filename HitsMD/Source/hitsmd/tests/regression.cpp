#include "hitsmd_core.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
int main(){
    void *s=nullptr; assert(!posix_memalign(&s,hm_align()<sizeof(void*)?sizeof(void*):hm_align(),hm_size()));
    auto* p=hm_init(s); uint64_t hash=14695981039346656037ull;
    int32_t out[64]; hm_pad a{};
    for(unsigned m=0;m<HM_MODELS;m++)for(unsigned k=0;k<4;k++){
        hm_default(0,&a); a.model=m; a.level=127-k*39;
        for(unsigned j=0;j<8;j++)a.param[j]=k==0?64:k==1?0:k==2?127:(m*13+j*23)%128;
        a.filter=k==0?16:k==1?1:k==2?31:16; a.srr=k==3?15:0;
        assert(hm_trigger(p,m%12,0,&a,127));
        for(unsigned b=0;b<160;b++){
            if(b==100)a.param[0]=(a.param[0]+37)%128;
            hm_render(p,m%12,&a,out);
            for(auto v:out){hash^=(uint32_t)v;hash*=1099511628211ull;}
        }
        hm_kill(p,m%12);
    }
    printf("REGRESSION HASH %016llx\n",(unsigned long long)hash);
    free(s);
}
