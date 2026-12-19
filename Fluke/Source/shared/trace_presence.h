/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef SYNC_TRACE_PRESENCE_H
#define SYNC_TRACE_PRESENCE_H

/* OPUS stats v1, plugin and string sections. */
static unsigned stats_u16(const unsigned char *p)
{
    return (unsigned)p[0] | ((unsigned)p[1] << 8);
}

static unsigned stats_u32(const unsigned char *p)
{
    return stats_u16(p) | (stats_u16(p + 2) << 16);
}

static bool stats_plugin_image(const unsigned char *r, unsigned bytes,
                               const char *id, unsigned id_size, unsigned *base, unsigned *size)
{
    unsigned plugins = 0, strings = 0, count = 0, stride = 0, strings_size = 0;
    if (bytes < 72 || stats_u32(r) != 0x5453504fu || stats_u16(r+4) != 1)
        return false;
    unsigned total = stats_u32(r+8), header = stats_u16(r+6);
    if (total > bytes || total < 72 || header < 68 || header > total-4 ||
        stats_u32(r+total-4) != stats_u32(r+12))
        return false;
    unsigned at = header;
    for (unsigned i = 0; i < r[59]; ++i) {
        at = (at+7u)&~7u;
        if (at > total-4 || total-4-at < 8) return false;
        unsigned tag = stats_u16(r+at), width = stats_u16(r+at+2);
        unsigned rows = stats_u16(r+at+4);
        at += 8;
        if (width*rows > total-4-at) return false;
        if (tag == 4 && width >= 24) { plugins = at; count = rows; stride = width; }
        if (tag == 8 && width == 1) { strings = at; strings_size = rows; }
        at += width*rows;
    }
    if (!plugins || !strings) return false;
    for (unsigned i = 0; i < count; ++i) {
        const unsigned char *row = r+plugins+i*stride;
        unsigned name = stats_u16(row+16);
        if (row[14] || name > strings_size || strings_size-name < id_size ||
            memcmp(r+strings+name, id, id_size))
            continue;
        unsigned address = stats_u32(row+4), length = stats_u32(row+8);
        if (!address || length < 16 || length > 1048576u || address > 0xffffffffu-length)
            return false;
        *base = address;
        *size = length;
        return true;
    }
    return false;
}
#endif
