#ifndef HITS_MOD_LINK_H
#define HITS_MOD_LINK_H

#define HITS_MOD_PADS 24

enum hits_mod_target {
    LENGTH, LEVEL, PITCH, TIMBRE, COLOR, LOW_CUT, HIGH_CUT, TARGET_COUNT
};

struct hits_mod_delta {
    short value[TARGET_COUNT];
};

/* FLUX has already scaled and summed signed Q15 LFO contributions.
 * Use TILT's directional headroom rule, rounding the final fixed-point step.
 * Both full-scale peaks reach the corresponding endpoint exactly.
 * The ranges used here are at most 32767: no division or 64-bit arithmetic. */
static inline int hits_mod_relative(int base,int minimum,int maximum,int delta)
{
    if(base<minimum)base=minimum;
    if(base>maximum)base=maximum;
    if(!delta)return base;
    unsigned magnitude;
    if(delta>=32767||delta<=-32767)magnitude=32768u;
    else magnitude=(unsigned)(delta<0?-delta:delta);
    unsigned travel=(unsigned)(delta<0?base-minimum:maximum-base);
    int offset=(int)((travel*magnitude+16384u)>>15);
    return delta<0?base-offset:base+offset;
}


/* Audio interrupt. The table is valid through the end of this block. */
void hits_mod_publish_v2(int slot, const struct hits_mod_delta pads[HITS_MOD_PADS]);

/* UI threads. Mask of FLUKE lanes and the lane currently being edited. */
unsigned hits_mod_keyboard(int *edited);
int hits_is_selected(void);
void hits_edit_key(int key, int pressed);
int hits_fluke_hold_state(void); /* -1 if FLUKE is off or not selected */
int hits_fluke_hold_key(int pressed);

#include "fluke_link.h"

#endif
