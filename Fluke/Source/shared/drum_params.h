/* Optional extension to the unchanged drum-provider v1 ABI.
 * Direct targets are machine parameter slots, not UI encoder positions.
 * Only two contributions per pad (the two FLUX LFOs); inactive pads are masked.
 */
#ifndef ESC_DRUM_PARAMS_H
#define ESC_DRUM_PARAMS_H
#define DRUM_PARAMS_TAG "esc.drum.par.v1"
enum { DRUM_PARAM_COUNT=8, DRUM_TARGET_COUNT=TARGET_COUNT+DRUM_PARAM_COUNT };
struct drum_param_pair {
    unsigned char target[2];
    short value[2];
};
struct drum_params_v1 {
    char tag[16];
    /* UI: read current key; select only in response to an explicit edit.
     * Returns model, or -1 if the selected key/slot cannot be verified. */
    int (*model)(int slot,int pad,int select);
    const char *(*label)(unsigned model,unsigned target);
    /* Audio: table valid through end of block; mask identifies nonzero pairs. */
    void (*publish)(int slot,unsigned mask,const struct drum_param_pair *pads);
};
#endif
