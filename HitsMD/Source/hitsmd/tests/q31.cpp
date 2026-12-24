#include "opxy/q31.hpp"
#include <cassert>
#include <cstdio>
#include <cstdint>
using namespace opxy;
static int32_t ref(int32_t x,int32_t y){
    const int64_t p=int64_t(x)*y;
    const int64_t q=(p>>31);
    return q>2147483647?2147483647:int32_t(q);
}
int main(){
    const int32_t edge[]={INT32_MIN,INT32_MIN+1,-65536,-1,0,1,65536,INT32_MAX-1,INT32_MAX};
    for(auto x:edge)for(auto y:edge)assert(q31::multiply(x,y)==ref(x,y));
    uint32_t rng=0x5bc68933;
    for(unsigned i=0;i<1000000;i++){
        rng=rng*1664525u+1013904223u; auto x=int32_t(rng);
        rng=rng*1664525u+1013904223u; auto y=int32_t(rng);
        assert(q31::multiply(x,y)==ref(x,y));
    }
#if defined(HM_TEST_BF524_MAC)
    puts("BF524 accumulator math model: 1,000,081 exact comparisons passed.");
#else
    puts("BF524 split-product Q31: 1,000,081 exact comparisons passed.");
#endif
}
