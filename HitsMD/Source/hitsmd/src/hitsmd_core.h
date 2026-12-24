#ifndef ESC_HITSMD_CORE_H
#define ESC_HITSMD_CORE_H
#if defined(HM_FREESTANDING)
typedef __INT32_TYPE__ int32_t;
typedef __UINT16_TYPE__ uint16_t;
typedef __UINT8_TYPE__ uint8_t;
typedef __INT8_TYPE__ int8_t;
typedef __UINTPTR_TYPE__ uintptr_t;
typedef __SIZE_TYPE__ size_t;
#else
#include <stdint.h>
#include <stddef.h>
#endif
#ifdef __cplusplus
extern "C" {
#endif
enum { HM_PADS=24, HM_VOICES=6, HM_HANDLES=12, HM_BLOCK=64, HM_MODELS=33 };
typedef struct hm_pool hm_pool;
typedef struct { uint8_t model, param[8], level, choke, filter, srr; } hm_pad;
// filter: 0..31, neutral 16. choke: 0..15, zero off. srr: 0..15.
size_t hm_size(void);
size_t hm_align(void);
hm_pool* hm_init(void* storage);
int hm_valid(const hm_pad*);
void hm_default(unsigned pad, hm_pad*);
int hm_encode(const hm_pad*, uint16_t words[8]);
int hm_decode(const uint16_t words[8], hm_pad*);
int hm_trigger(hm_pool*, unsigned handle, unsigned pad, const hm_pad*, unsigned velocity);
int hm_finished(const hm_pool*, unsigned handle);
unsigned hm_active(const hm_pool*);
void hm_kill(hm_pool*, unsigned handle);
void hm_choke(hm_pool*, unsigned handle);
void hm_render_pitch(hm_pool*, unsigned handle, const hm_pad* live, unsigned ratio_q16, int32_t output[HM_BLOCK]);
void hm_render_native(hm_pool*, unsigned handle, const hm_pad* live, unsigned ratio_q16, short output[2*HM_BLOCK], short* previous);
void hm_render(hm_pool*, unsigned handle, const hm_pad* live, int32_t output[HM_BLOCK]);
const char* hm_model_name(unsigned model);
const char* hm_family(unsigned model);
const char* hm_parameter(unsigned model, unsigned slot);
#ifdef __cplusplus
}
#endif
#endif
