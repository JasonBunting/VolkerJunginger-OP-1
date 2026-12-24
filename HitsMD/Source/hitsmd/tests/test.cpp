#include "hitsmd_core.h"
#include <cstdio>
#include <cassert>
#include <cstring>
#include <cstdlib>
#include <chrono>
#include <cstdint>
int main(){
    void *buf=nullptr; assert(posix_memalign(&buf,hm_align()<sizeof(void*)?sizeof(void*):hm_align(),hm_size())==0);
    auto* p=hm_init(buf);assert(p);
    int32_t out[HM_BLOCK];hm_pad a{},b{};
    uint16_t w[8];unsigned passed=0;
    for(unsigned pad=0;pad<HM_PADS;pad++){
        hm_default(pad,&a);assert(hm_encode(&a,w)&&hm_decode(w,&b));
        assert(a.model==b.model && !memcmp(a.param,b.param,8)&&a.level==b.level&&a.filter==b.filter&&a.srr==b.srr&&a.choke==b.choke);
    }
    w[7]=2;assert(!hm_decode(w,&b));
    hm_default(0,&a);a.choke=15;a.level=127;a.srr=15;a.filter=31;
    for(auto& param:a.param)param=127;
    assert(hm_encode(&a,w)&&hm_decode(w,&b));
    const hm_pad original=b;
    const unsigned invalid[8]={16384,16384,16384,16384,HM_MODELS,2048,512,2};
    for(unsigned j=0;j<8;j++){
        unsigned saved=w[j];w[j]=invalid[j];
        assert(!hm_decode(w,&b)&&!memcmp(&b,&original,sizeof b));w[j]=saved;
    }
    assert(!hm_decode(nullptr,&b)&&!hm_decode(w,nullptr)&&!hm_encode(nullptr,w));
    a.level=128;assert(!hm_encode(&a,w));a.level=127;a.param[0]=128;assert(!hm_encode(&a,w));
    puts("Packed preset limits: every invalid word rejected, destination unchanged.");
    for(unsigned m=0;m<HM_MODELS;m++){
        hm_default(0,&a);a.model=m; memset(a.param,64,8);
        if(m==32){a.param[0]=64;a.param[1]=100;a.param[2]=64;a.param[3]=0;}
        a.level=127;
        assert(hm_trigger(p,0,0,&a,127));
        int64_t peak=0;
        for(int block=0;block<500;block++){
            hm_render(p,0,&a,out);
            for(auto v:out){int64_t k=v; if(k<0)k=-k;if(k>peak)peak=k;}
        }
        printf("%2u %-3s-%-2s peak %lld\n",m,hm_family(m),hm_model_name(m),(long long)peak);
        if(peak>0)passed++;
        hm_kill(p,0);
    }
    assert(passed==HM_MODELS);
    hm_default(0,&a);
    for(unsigned h=0;h<HM_HANDLES;h++){assert(hm_trigger(p,h,h,&a,127));assert(hm_active(p)<=HM_VOICES);}
    assert(hm_active(p)==HM_VOICES);
    for(unsigned h=0;h<6;h++){
        assert(hm_finished(p,h));hm_render(p,h,&a,out);
        for(auto v:out)assert(v==0);
    }
    for(unsigned h=6;h<12;h++){assert(!hm_finished(p,h));hm_kill(p,h);}
    a.choke=1;assert(hm_trigger(p,0,0,&a,127));hm_render(p,0,&a,out);
    assert(hm_trigger(p,1,1,&a,127));hm_render(p,0,&a,out);hm_render(p,0,&a,out);
    assert(hm_finished(p,0));assert(!hm_finished(p,1));hm_kill(p,1);
    a.choke=0;auto start=std::chrono::steady_clock::now();
    for(unsigned b=0;b<2000;b++){
        if(b%100==0)for(unsigned h=0;h<6;h++){a.model=(b/100+h)%HM_MODELS;assert(hm_trigger(p,h,h,&a,127));}
        for(unsigned h=0;h<6;h++)hm_render(p,h,nullptr,out);
    }
    auto us=std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-start).count();
    printf("24 pad roundtrips; %u/33 audible machines; six-voice cap; stale handles silent; choke passed.\n",passed);
    printf("Host state bytes %zu. Host mixed workload %lld us for 2000 blocks (not OP-1 CPU).\n",hm_size(),(long long)us);
    free(buf);
}
