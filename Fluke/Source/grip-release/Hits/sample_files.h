#ifndef HITS_SAMPLE_FILES_H
#define HITS_SAMPLE_FILES_H

#define HITS_SAMPLE_DIR "/yaffs2/mod/hits"
#define HITS_SAMPLE_TEMP HITS_SAMPLE_DIR "/.incoming"
#define HITS_SAMPLE_IMPORT ".import-"
enum { SAMPLE_SLOTS = 6, SAMPLE_NAME = 15, SAMPLE_FILE = 3 + SAMPLE_NAME + 4 + 1,
       SAMPLE_BYTES = 448 * 1024, SAMPLE_SECONDS = 2 };
struct sample_source {
    const short *pcm;
    unsigned frames, step;
    char name[SAMPLE_NAME + 1];
};
static struct sample_source sample_sources[SAMPLE_SLOTS];
static char sample_files[SAMPLE_SLOTS][SAMPLE_FILE];
static char pending_files[SAMPLE_SLOTS][SAMPLE_FILE];
static unsigned char file_buffer[2048] __attribute__((aligned(32)));
static int import_pending;

static char sample_lower(char c)
{
    return c >= 'A' && c <= 'Z' ? (char)(c + 'a' - 'A') : c;
}

static int sample_order(const char *a, const char *b)
{
    while (*a && *a == *b) { ++a; ++b; }
    return (unsigned char)*a - (unsigned char)*b;
}

static void sample_copy_name(char *dst, const char *src)
{
    while ((*dst++ = *src++)) {}
}

static int sample_file_slot(const char *file, char name[SAMPLE_NAME + 1])
{
    if (file[0] != '0' || file[1] < '1' || file[1] > '6' || file[2] != '_')
        return -1;
    const char *s = file + 3;
    unsigned n = 0;
    for (; n < SAMPLE_NAME && s[n] && s[n] != '.'; ++n) {
        char c = sample_lower(s[n]);
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
              c == '-' || c == '_' || c == ' '))
            return -1;
        name[n] = c;
    }
    if (!n || name[0] == ' ' || name[n-1] == ' ' || s[n] != '.' ||
        sample_lower(s[n+1]) != 'w' || sample_lower(s[n+2]) != 'a' ||
        sample_lower(s[n+3]) != 'v' || s[n+4])
        return -1;
    name[n] = 0;
    /* HITS is already the name of the factory engine. */
    return sample_order(name, "hits") ? file[1] - '1' : -1;
}

static unsigned wave_u16(const unsigned char *b) { return b[0] | (unsigned)b[1] << 8; }
static unsigned wave_u32(const unsigned char *b) { return wave_u16(b) | wave_u16(b+2) << 16; }
#define WAVE_TAG(a,b,c,d) ((unsigned)(a) | (unsigned)(b)<<8 | (unsigned)(c)<<16 | (unsigned)(d)<<24)

struct wave_info { unsigned start, frames, rate, stride; };

static int wave_read_at(int fd, unsigned off, unsigned bytes)
{
    return fw_yaffs_lseek(fd, (int)off, 0) == (int)off &&
           fw_yaffs_read(fd, file_buffer, bytes) == (int)bytes;
}

static int wave_info(int fd, int bytes, struct wave_info *info)
{
    if (bytes < 44 || bytes > SAMPLE_BYTES || !wave_read_at(fd, 0, 12) ||
        wave_u32(file_buffer) != WAVE_TAG('R','I','F','F') ||
        wave_u32(file_buffer+8) != WAVE_TAG('W','A','V','E'))
        return 0;
    unsigned end = wave_u32(file_buffer+4);
    if (end < 36 || end > (unsigned)bytes - 8) return 0;
    end += 8;
    unsigned data_bytes = 0;
    *info = (struct wave_info){0, 0, 0, 0};
    unsigned off = 12;
    for (unsigned chunk = 0; chunk < 64 && off + 8 <= end; ++chunk) {
        if (!wave_read_at(fd, off, 8)) return 0;
        unsigned tag = wave_u32(file_buffer), size = wave_u32(file_buffer+4);
        off += 8;
        if (size > end - off || (size & 1u) > end - off - size) return 0;
        if (tag == WAVE_TAG('f','m','t',' ')) {
            if (info->rate || size < 16 || !wave_read_at(fd, off, 16)) return 0;
            unsigned channels = wave_u16(file_buffer+2);
            unsigned rate = wave_u32(file_buffer+4);
            unsigned stride = channels * 2;
            if (wave_u16(file_buffer) != 1 || (channels != 1 && channels != 2) ||
                rate < 8000 || rate > 48000 || wave_u16(file_buffer+14) != 16 ||
                wave_u16(file_buffer+12) != stride || wave_u32(file_buffer+8) != rate * stride)
                return 0;
            info->rate = rate;
            info->stride = stride;
        } else if (tag == WAVE_TAG('d','a','t','a')) {
            if (info->start || !size) return 0;
            info->start = off;
            data_bytes = size;
        }
        off += size + (size & 1u);
        if (info->rate && info->start) break;
    }
    if (!info->rate || !info->start || data_bytes % info->stride) return 0;
    info->frames = data_bytes / info->stride;
    return info->frames <= info->rate * SAMPLE_SECONDS;
}

static void sample_load(struct opl_self *self, unsigned slot, const char *path)
{
    int fd = fw_yaffs_open(path, 0, 0);
    if (fd < 0) return;
    struct wave_info wav;
    int bytes = fw_yaffs_lseek(fd, 0, 2);
    if (!wave_info(fd, bytes, &wav) || fw_yaffs_lseek(fd, (int)wav.start, 0) != (int)wav.start) {
        fw_yaffs_close(fd);
        return;
    }
    short *pcm = opus_alloc(self, wav.frames * sizeof *pcm);
    if (!pcm) {
        opus_log(self, "sample: no pcm memory");
        fw_yaffs_close(fd);
        return;
    }
    unsigned offset = 0;
    while (offset < wav.frames) {
        unsigned count = wav.frames - offset;
        unsigned capacity = sizeof file_buffer / wav.stride;
        if (count > capacity) count = capacity;
        unsigned chunk = count * wav.stride;
        if (fw_yaffs_read(fd, file_buffer, chunk) != (int)chunk) break;
        const unsigned char *p = file_buffer;
        for (unsigned i = 0; i < count; ++i, p += wav.stride) {
            int value = (short)wave_u16(p);
            if (wav.stride == 4) value = (value + (short)wave_u16(p+2)) / 2;
            pcm[offset++] = (short)value;
        }
    }
    if (fw_yaffs_close(fd) != 0 || offset != wav.frames) return;
    struct sample_source *src = &sample_sources[slot];
    if (sample_file_slot(sample_files[slot], src->name) != (int)slot) return;
    src->pcm = pcm;
    src->frames = wav.frames;
    src->step = ((wav.rate << 14) + 22050u) / 44100u;
}

static void sample_commit(struct opl_self *self, unsigned slot)
{
    const char *file = pending_files[slot];
    const char *before = sample_files[slot];
    char dir[sizeof HITS_SAMPLE_DIR + sizeof HITS_SAMPLE_IMPORT + SAMPLE_FILE];
    fw_snprintf(dir, sizeof dir, HITS_SAMPLE_DIR "/" HITS_SAMPLE_IMPORT "%s", file);
    char journal[240];
    int same = before[0] && !sample_order(before, file);
    int steps = before[0] ? 2 : 1;
    if (same)
        fw_snprintf(journal, sizeof journal, "unlink\t" HITS_SAMPLE_DIR "/%s\nrename\t%s\t"
                    HITS_SAMPLE_DIR "/%s\nend\n", before, dir, file);
    else if (before[0])
        fw_snprintf(journal, sizeof journal, "rename\t%s\t" HITS_SAMPLE_DIR
                    "/%s\nunlink\t" HITS_SAMPLE_DIR "/%s\nend\n", dir, file, before);
    else
        fw_snprintf(journal, sizeof journal, "rename\t%s\t" HITS_SAMPLE_DIR "/%s\nend\n", dir, file);
    if (opus_journal_run(self, journal) != steps) {
        import_pending = 1;
        opus_log(self, "sample: restart to finish import");
        return;
    }
    sample_copy_name(sample_files[slot], file);
    pending_files[slot][0] = 0;
}

static void sample_scan(struct opl_self *self)
{
    void *dir = fw_yaffs_opendir(HITS_SAMPLE_DIR);
    if (!dir) return;
    const unsigned char *entry;
    while ((entry = fw_yaffs_readdir(dir))) {
        const char *file = (const char *)entry + 11;
        char (*list)[SAMPLE_FILE] = sample_files;
        if (file[0] == '.') {
            const char *prefix = HITS_SAMPLE_IMPORT;
            while (*prefix && *file == *prefix) { ++file; ++prefix; }
            if (*prefix) continue;
            list = pending_files;
        }
        char name[SAMPLE_NAME + 1];
        int slot = sample_file_slot(file, name);
        if (slot >= 0 && (!list[slot][0] || sample_order(file, list[slot]) < 0))
            sample_copy_name(list[slot], file);
    }
    fw_yaffs_closedir(dir);
    /* Imports are published on OP_Main at start. Only validated, closed files
     * have the hidden import prefix; playback RAM is immutable thereafter. */
    for (unsigned slot = 0; slot < SAMPLE_SLOTS && !import_pending; ++slot)
        if (pending_files[slot][0]) sample_commit(self, slot);

    for (unsigned slot = 0; slot < SAMPLE_SLOTS; ++slot) {
        if (!sample_files[slot][0]) continue;
        char path[sizeof HITS_SAMPLE_DIR + SAMPLE_FILE];
        fw_snprintf(path, sizeof path, HITS_SAMPLE_DIR "/%s", sample_files[slot]);
        sample_load(self, slot, path);
    }
}

static const char *sample_copy_stage(const char *incoming, unsigned bytes)
{
    if (opus_flash_headroom() < (int)bytes + 8192) return "flash full";
    int input = fw_yaffs_open(incoming, 0, 0);
    if (input < 0) return "stage source missing";
    int out = fw_yaffs_open(HITS_SAMPLE_TEMP, 2 | 0x40 | 0x200, 0x180);
    if (out < 0) {
        fw_yaffs_close(input);
        return "stage create failed";
    }

    const char *why = 0;
    unsigned offset = 0;
    while (offset < bytes) {
        unsigned chunk = bytes - offset;
        if (chunk > sizeof file_buffer) chunk = sizeof file_buffer;
        if (fw_yaffs_lseek(input, (int)offset, 0) != (int)offset) {
            why = "stage seek failed";
            break;
        }
        int read = fw_yaffs_read(input, file_buffer, chunk);
        if (read <= 0 || (unsigned)read > chunk) {
            why = "stage read failed";
            break;
        }
        int written = fw_yaffs_write(out, file_buffer, (unsigned)read);
        if (written <= 0 || written > read) {
            why = "stage write failed";
            break;
        }
        /* On a short write, resume from committed bytes with the same aligned buffer. */
        offset += (unsigned)written;
    }

    if (fw_yaffs_close(out) != 0 && !why) why = "stage close failed";
    fw_yaffs_close(input);
    if (why) fw_yaffs_unlink(HITS_SAMPLE_TEMP);
    return why;
}

static int sample_take(const char *file, const char *incoming)
{
    char name[SAMPLE_NAME + 1];
    const int slot = sample_file_slot(file, name);
    if (slot < 0 || import_pending || pending_files[slot][0]) {
        opus_folder_refused(slot < 0 ? "use 01_name to 06_name" : "restart to finish import");
        return 0;
    }
    for (int i = 0; i < SAMPLE_SLOTS; ++i) {
        char other[SAMPLE_NAME + 1];
        const char *current = pending_files[i][0] ? pending_files[i] : sample_files[i];
        if (i != slot && current[0] && sample_file_slot(current, other) == i && !sample_order(name, other)) {
            opus_folder_refused("sample name already in use");
            return 0;
        }
    }
    int fd = fw_yaffs_open(incoming, 0, 0);
    if (fd < 0) {
        opus_folder_refused("stage source missing");
        return 0;
    }
    int bytes = fw_yaffs_lseek(fd, 0, 2);
    struct wave_info wav;
    int valid = wave_info(fd, bytes, &wav);
    int closed = fw_yaffs_close(fd);
    if (!valid || closed != 0) {
        opus_folder_refused(valid ? "stage source close failed" : "16-bit pcm wav, max 2s");
        return 0;
    }

    fw_yaffs_mkdir(HITS_SAMPLE_DIR, 0x4180);
    char saved[sizeof HITS_SAMPLE_DIR + sizeof HITS_SAMPLE_IMPORT + SAMPLE_FILE];
    fw_snprintf(saved, sizeof saved, HITS_SAMPLE_DIR "/" HITS_SAMPLE_IMPORT "%s", file);

    /* OPUS has already copied and closed the incoming WAV on flash. Move it
     * out of its staging path while available. OPUS can unlink the old path
     * after the callback. Keep a copy path for staging files it cannot move. */
    if (opus_rename(incoming, saved) != OPUS_RENAME_OK) {
        const char *why = sample_copy_stage(incoming, (unsigned)bytes);
        if (why) {
            opus_folder_refused(why);
            return 0;
        }
        if (opus_rename(HITS_SAMPLE_TEMP, saved) != OPUS_RENAME_OK) {
            fw_yaffs_unlink(HITS_SAMPLE_TEMP);
            opus_folder_refused("stage rename failed");
            return 0;
        }
    }
    sample_copy_name(pending_files[slot], file);
    return 1;
}

static void sample_changed(void)
{
    opus_notice("hits samples", "restart to refresh engines", 2500, OPUS_COLOR_TEXT);
}

static const struct opus_folder sample_folder = { "hits", ".wav", SAMPLE_BYTES, sample_take, sample_changed };

#endif
