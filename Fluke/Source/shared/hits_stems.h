/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef ESC_HITS_STEMS_H
#define ESC_HITS_STEMS_H
enum { HITS_STEMS = 6, HITS_STEM_FRAMES = 64, HITS_STEM_PAD_BITS = 5, HITS_STEM_NO_PAD = 31 };
#define HITS_STEM_MASK ((1u << HITS_STEMS) - 1u)
#define HITS_STEM_EMPTY ((1u << (HITS_STEMS * HITS_STEM_PAD_BITS)) - 1u)
#define FLUKE_STEMS_TAG "esc.fluke.tx.v2"
#define FLUKE_STEM_ROUTE_TAG "esc.fluke.tx.v3"
#define FLUKE_STEM_ACTIVE (1u << 31)
#define HITS_STEMS_TAG "esc.hits.tx.v2"
#define HITSMD_STEMS_TAG "esc.hitsmd.t.v1"
#define HITS_LEARN_TAG "esc.hits.map.v1"
#define HITS_STEM_DYNAMIC (1u << (HITS_STEMS * HITS_STEM_PAD_BITS))
enum hits_drum_tx {
    HITS_TX_OFF, HITS_TX_POST, HITS_TX_PRE, HITS_TX_SIX_OUTS
};
struct fluke_stems_v2 {
    char tag[16];
    unsigned (*pads)(void);
};
struct fluke_stem_route_v3 {
    char tag[16];
    /* The active bit means FLUKE owns the drum sequencer, even with no pads. */
    unsigned (*route)(void);
};
struct hits_stems_v2 {
    char tag[16];
    int (*selected)(void);
    void (*block)(unsigned mask, unsigned pads, short *out);
};
/* Optional second provider. block returns true only when it supplied the
 * requested lanes; when false it does not touch the output. NULL drains. */
struct hitsmd_stems_v1 {
    char tag[16];
    int (*block)(unsigned mask, unsigned pads, short *out);
    void (*enable)(int);
};
/* This capability adds HITS_STEM_DYNAMIC as a pads argument to v2 block. */
struct hits_learn_v1 {
    char tag[16];
    void (*enable)(int);
};
static inline unsigned hits_stem_map(unsigned fluke_route)
{
    return fluke_route & FLUKE_STEM_ACTIVE ? fluke_route & HITS_STEM_EMPTY : HITS_STEM_DYNAMIC;
}
static inline unsigned hits_stem_pad(unsigned pads, unsigned lane)
{
    return (pads >> (lane * HITS_STEM_PAD_BITS)) & HITS_STEM_NO_PAD;
}
#endif
