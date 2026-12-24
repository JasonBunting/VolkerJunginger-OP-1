#include "hitsmd_core.h"
#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
// Frozen from 0.1.5: TRX-CH / TRX-B2 / TRX-XT, including a long B2 HOLD.
int main(){
 void *mem=nullptr; assert(!posix_memalign(&mem,hm_align()<sizeof(void*)?sizeof(void*):hm_align(),hm_size()));
 uint64_t hash=14695981039346656037ull;
 auto start=std::chrono::steady_clock::now();
 const unsigned models[]={6,12,2};
 for(unsigned k=0;k<32;k++){
  auto *p=hm_init(mem);short prev[3]={};short out[128];hm_pad pad[3];
  for(unsigned h=0;h<3;h++){
   hm_default(h,&pad[h]);pad[h].model=models[h];for(auto& x:pad[h].param)x=64;
   if(h==1){pad[h].param[3]=127;pad[h].param[1]=100;}
   assert(hm_trigger(p,h,h,&pad[h],127));
  }
  for(unsigned b=0;b<1024;b++){
   if(b&&b%128==0)for(unsigned h=0;h<3;h+=2){assert(hm_trigger(p,h,h,&pad[h],127));prev[h]=0;}
   for(unsigned h=0;h<3;h++){hm_render_native(p,h,nullptr,65536,out,&prev[h]);for(auto x:out){hash^=(uint16_t)x;hash*=1099511628211ull;}}
  }
 }
 auto us=std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-start).count();
 printf("%lld us, three-voice hash %016llx\n",(long long)us,(unsigned long long)hash);assert(hash==0xf3b244967973d465ull);free(mem);
}
