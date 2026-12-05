/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef ESC_FLUKE_LINK_TRANSPORT_H
#define ESC_FLUKE_LINK_TRANSPORT_H

#define FLUKE_BLOCK_TRANSPORT_TAG "esc.fluke.tr.v3"
#define FLUKE_CLOCK_TRANSPORT_TAG "esc.fluke.tr.v2"
#define FLUKE_TRANSPORT_TAG "esc.fluke.tr.v1"

/* Called on OP_Main by SYNC on changes to the enabled Link transport. */
struct fluke_transport_v1 {
    char tag[16];
    void (*set_playing)(unsigned playing);
};

enum { FLUKE_LINK_PLAYING = 1u, FLUKE_LINK_REMOTE_START = 2u };

/* SYNC calls this in the sequencer thread before the stock MIDI drain.
 * For a remote start, the first sequencer tick is the pattern's origin. */
struct fluke_transport_v2 {
    char tag[16];
    void (*set_transport)(unsigned flags);
};

/* A remote start runs the first pattern step in this sequencer block. */
struct fluke_transport_v3 {
    char tag[16];
    void (*set_transport)(unsigned flags);
};

#endif
