// Optional host-only benchmark: compile with -DFUSED for 0.1.4 native sink;
// without FUSED it uses the legacy Q31 + interpolation path (also builds on 0.1.3).
#include "hitsmd_core.h"
#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
int main(){
 void* mem=nullptr; assert(!posix_memalign(&mem,hm_align()<sizeof(void*)?sizeof(void*):hm_align(),hm_size()));
 auto* pool=hm_init(mem); hm_pad p{}; short out[128],prev[6]={}; uint64_t hash=14695981039346656037ull;
 auto t=std::chrono::steady_clock::now();
 for(unsigned m=0;m<HM_MODELS;m++){
   hm_default(0,&p);p.model=m;for(auto& x:p.param)x=64;
   p.level=100;
   for(unsigned b=0;b<1536;b++){
      if(b%16==0){p.filter=(b/16)%32;p.srr=(b/16)%16;p.level=1+(b/16)%127;for(unsigned h=0;h<6;h++){assert(hm_trigger(pool,h,h,&p,127));prev[h]=0;}}
      unsigned ratio=(b&64)?131072:65536;
      for(unsigned h=0;h<6;h++){
         if(hm_finished(pool,h)){for(auto& x:out)x=0;}
         else {
#ifdef FUSED
           hm_render_native(pool,h,nullptr,ratio,out,&prev[h]);
#else
           int32_t block[64];hm_render_pitch(pool,h,nullptr,ratio,block);int previous=prev[h];
           for(unsigned j=0;j<64;j++){int next=block[j]>>16;out[2*j]=(short)((previous+next)>>1);out[2*j+1]=(short)next;previous=next;}
           prev[h]=(short)previous;
#endif
         }
         for(auto x:out){hash^=(uint16_t)x;hash*=1099511628211ull;}
      }
   }
 }
 auto us=std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-t).count();
 printf("%lld us, native hash %016llx, state %zu bytes\n",(long long)us,(unsigned long long)hash,hm_size());free(mem);
}
