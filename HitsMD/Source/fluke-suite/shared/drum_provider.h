/* Versioned optional drum provider. The callbacks retain existing HITS contracts. */
#ifndef ESC_DRUM_PROVIDER_H
#define ESC_DRUM_PROVIDER_H
#define DRUM_PROVIDER_TAG "esc.drum.mod.v1"
struct drum_provider_v1 {
    char tag[16];
    struct hits_grip_link grip;
    void (*publish)(int slot,const struct hits_mod_delta *pads);
    unsigned (*keyboard)(int *edited);
    void (*edit)(int key,int pressed);
};
#endif
