#include <dirent.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

#define main hits_regression_main
#include "test_hits_mod.c"
#undef main

static char sandbox[] = "/tmp/hits-sampler-XXXXXX";
static const struct opus_engine *registered_hits;
static const struct opus_folder *folder;
static unsigned registrations_count, allocations_count;
static void *allocations[SAMPLE_SLOTS];
static int in_audio, in_take, fail_headroom, fail_rename, fail_journal;
static int force_copy, fail_create, fail_write, short_io;
static unsigned copy_writes;
#define CORE_STAGE HITS_SAMPLE_DIR "/.core-stage"
static unsigned notices, journal_failures;
static char refused[64];

static void check_path(char out[160], const char *path)
{
    assert(!in_audio && !strncmp(path, HITS_SAMPLE_DIR, sizeof HITS_SAMPLE_DIR - 1));
    int n = snprintf(out, 160, "%s%s", sandbox, path + sizeof HITS_SAMPLE_DIR - 1);
    assert(n > 0 && n < 160);
}
int fw_yaffs_open(const char *path, int flags, int mode)
{
    char out[160];
    (void)mode;
    check_path(out, path);
    if (fail_create && flags && !strcmp(path, HITS_SAMPLE_TEMP)) return -1;
    return open(out, flags ? O_RDWR | O_CREAT | O_TRUNC : O_RDONLY, 0600);
}
int fw_yaffs_close(int fd) { assert(!in_audio); return close(fd); }
int fw_yaffs_read(int fd, void *b, unsigned n)
{
    assert(!in_audio && (uintptr_t)b % 32 == 0);
    if (in_take && short_io && n > 137) n = 137;
    return (int)read(fd, b, n);
}
int fw_yaffs_write(int fd, const void *b, unsigned n)
{
    assert(!in_audio && (uintptr_t)b % 32 == 0);
    if (in_take) {
        ++copy_writes;
        if (fail_write) return -1;
        if (short_io && n > 61) n = 61;
    }
    return (int)write(fd, b, n);
}
int fw_yaffs_lseek(int fd, int offset, int whence) { assert(!in_audio); return (int)lseek(fd, offset, whence); }
int fw_yaffs_unlink(const char *path)
{
    char out[160];
    check_path(out, path);
    return unlink(out);
}
int fw_yaffs_mkdir(const char *path, int mode)
{
    char out[160];
    (void)mode;
    check_path(out, path);
    return mkdir(out, 0700);
}
void *fw_yaffs_opendir(const char *path)
{
    char out[160];
    check_path(out, path);
    return opendir(out);
}
void *fw_yaffs_readdir(void *dir)
{
    static char out[512];
    const struct dirent *entry = readdir(dir);
    if (!entry) return NULL;
    strcpy(out + 11, entry->d_name);
    return out;
}
int fw_yaffs_closedir(void *dir) { return closedir(dir); }
void *opus_alloc(struct opl_self *self, unsigned bytes)
{
    assert(self && !in_audio && allocations_count < SAMPLE_SLOTS);
    void *p = calloc(1, bytes);
    assert(p);
    allocations[allocations_count++] = p;
    return p;
}
void opus_folder_refused(const char *msg) { strcpy(refused, msg); }
void opus_notice(const char *title, const char *line, unsigned ms, int colour)
{
    assert(!strcmp(title, "hits samples") && strstr(line, "restart") && ms && colour);
    ++notices;
}
void opus_log(struct opl_self *self, const char *msg)
{
    assert(self && !strcmp(msg, "sample: restart to finish import"));
    ++journal_failures;
}
int opus_on_folder(struct opl_self *self, const struct opus_folder *f)
{
    assert(self && !strcmp(f->name, "hits") && !strcmp(f->ext, ".wav") && f->max == SAMPLE_BYTES);
    folder = f;
    return 1;
}
int opus_engine_add(struct opl_self *self, const struct opus_engine *e)
{
    assert(self && !registrations_count && e == &engine);
    assert((e->flags & OPUS_ENGINE_DRUM) && !(e->flags & (OPUS_ENGINE_OS_VOICES | OPUS_ENGINE_SAMPLE)));
    assert(e->finished && e->render && !e->type && !e->mark);
    registered_hits = e;
    ++registrations_count;
    return 256;

}
int opus_setting(struct opl_self *self, const char *name) { assert(self && name); return 0; }
void opus_on_post_fx(struct opl_self *self, void (*fn)(int, short *)) { assert(self && fn); }


int opus_flash_headroom(void) { return fail_headroom ? 0 : 1024 * 1024; }
int opus_rename(const char *old_path, const char *new_path)
{
    assert(in_take);
    if (fail_rename) return OPUS_RENAME_FAILED;
    if (force_copy && !strcmp(old_path, CORE_STAGE)) return OPUS_RENAME_REFUSED;
    char from[160], to[160];
    check_path(from, old_path);
    check_path(to, new_path);
    return rename(from, to) == 0 ? OPUS_RENAME_OK : OPUS_RENAME_FAILED;
}

static int take_wave(const char *file, const char *incoming)
{
    /* The core supplies a separate staging file and unlinks it after take. */
    int source = fw_yaffs_open(incoming, 0, 0);
    int target = fw_yaffs_open(CORE_STAGE, 1, 0);
    assert(source >= 0 && target >= 0);
    unsigned char block[2048];
    ssize_t count;
    while ((count = read(source, block, sizeof block)) > 0)
        assert(write(target, block, (size_t)count) == count);
    assert(!count && !close(source) && !close(target));
    in_take = 1;
    int accepted = folder->take(file, CORE_STAGE);
    in_take = 0;
    fw_yaffs_unlink(CORE_STAGE);
    return accepted;
}

int opus_journal_run(struct opl_self *self, const char *journal)
{
    assert(self && !in_audio && !in_take);
    if (fail_journal) return -1;
    int steps = 0;
    char op[10], a[96], b[96], from[160], to[160];
    for (; strncmp(journal, "end\n", 4); journal = strchr(journal, '\n') + 1, ++steps) {
        assert(sscanf(journal, "%9[^\t]\t%95[^\t\n]", op, a) == 2);
        check_path(from, a);
        if (!strcmp(op, "unlink")) unlink(from);
        else {
            assert(!strcmp(op, "rename"));
            assert(sscanf(journal, "%9[^\t]\t%95[^\t]\t%95[^\n]", op, a, b) == 3);
            check_path(to, b);
            assert(rename(from, to) == 0);
        }
    }
    return steps;
}

static void put16(FILE *f, int n) { fputc(n & 255, f); fputc((n >> 8) & 255, f); }
static void put32(FILE *f, int n) { put16(f, n); put16(f, n >> 16); }
static void make_wave(unsigned rate, int channels, int bits, unsigned frames, int level, int odd_chunk)
{
    int fd = fw_yaffs_open(HITS_SAMPLE_DIR "/.test-wave", 1, 0);
    assert(fd >= 0);
    FILE *f = fdopen(fd, "wb");
    unsigned data = frames * 2 * channels;
    fwrite("RIFF", 1, 4, f); put32(f, (int)data + 36 + (odd_chunk ? 10 : 0));
    fwrite("WAVE", 1, 4, f);
    if (odd_chunk) {
        fwrite("JUNK", 1, 4, f); put32(f, 1); put16(f, 0x0080);
    }
    fwrite("fmt ", 1, 4, f); put32(f, 16); put16(f, 1); put16(f, channels);
    put32(f, (int)rate); put32(f, (int)rate * channels * 2); put16(f, channels * 2); put16(f, bits);
    fwrite("data", 1, 4, f); put32(f, (int)data);
    for (unsigned n = 0; n < frames; ++n) {
        put16(f, level + (int)n % 701);
        if (channels == 2) put16(f, level - 1200 + (int)n % 701);
    }
    fclose(f);
}

static void mock_boot(struct opl_self *self)
{
    for (unsigned i = 0; i < allocations_count; ++i) free(allocations[i]);
    allocations_count = registrations_count = 0;
    memset(sample_sources, 0, sizeof sample_sources);
    memset(sample_files, 0, sizeof sample_files);
    memset(pending_files, 0, sizeof pending_files);
    import_pending = 0;
    assert(hits_init(self) == 0);
    assert(registered_hits == &engine && !strcmp(engine.name, "hits"));
}

static void fire(const struct opus_engine *e, struct voice *v, short *p, int velocity)
{
    in_audio = 1;
    e->note_key(v, p, 4, velocity);
    in_audio = 0;
}

static void block(const struct opus_engine *e, struct voice *v, short pcm[128], short *p, unsigned pitch)
{
    in_audio = 1;
    e->render(v, pcm, p, &pitch);
    in_audio = 0;
    for (int i = 0; i < 128; i += 2) assert(pcm[i] == pcm[i+1]);
}

/* Independent semantic test; do not extend the immutable PCM scenario with
 * additional blocks. The normal sanitizer host suite runs this test. */
#ifndef P3_CAPTURE_H
static void relative_sampler_test(const struct opus_engine *e)
{
    struct voice v={0};
    short p[8], expected[8], modulated[128], manual[128];
    memcpy(p,kit[4],sizeof p);
    sample_defaults(p);
    p[S_MODEL]=(short)model_value(MODEL_COUNT);
    p[S_LENGTH]=24575; p[S_ATTACK]=16384; p[S_LEVEL]=24576;
    p[S_QUALITY]=16384; p[S_PITCH]=p[S_DRIVE]=0;
    p[S_CUTS]=(20<<6)|20;
    memcpy(expected,p,sizeof p);
    expected[S_LENGTH]=28671; expected[S_ATTACK]=8192; expected[S_LEVEL]=12288;
    expected[S_QUALITY]=8192; expected[S_CUTS]=(10<<6)|42;
    struct hits_mod_delta table[24]={0};
    table[4].value[LENGTH]=16384; table[4].value[COLOR]=-16384;
    table[4].value[LEVEL]=-16384; table[4].value[TIMBRE]=16384;
    table[4].value[LOW_CUT]=16384; table[4].value[HIGH_CUT]=-16384;
    end_block();
    hits_mod_publish_v2(slot_number,table);
    e->init(&v,0);fire(e,&v,p,127);block(e,&v,modulated,p,65536);
    unsigned end=v.sample.end,attack=v.sample.attack;
    end_block();
    fire(e,&v,expected,127);block(e,&v,manual,expected,65536);
    assert(end==v.sample.end && attack==v.sample.attack);
    assert(!memcmp(modulated,manual,sizeof manual));
    assert(p[S_LENGTH]==24575 && p[S_LEVEL]==24576);
    end_block();
    puts("PASS relative sampler controls equal manually adjusted patch PCM");
}
#endif

static void audio_test(const struct opus_engine *e)
{
    struct voice v = {0};
    short p[8], pcm[128], clean[128];
    memcpy(p, kit[4], sizeof p);
    sample_defaults(p);
    p[S_MODEL] = (short)model_value(MODEL_COUNT);
    p[S_LEVEL] = 32767;
    e->init(&v, 0);
    assert(e->finished(&v));
    assert(sample_step(&sample_sources[0], 0, 65536) == 16384);
    fire(e, &v, p, 127);
    hits_stem_block(1, 4, NULL);
    block(e, &v, clean, p, 65536);
    assert(clean[0] == sample_sources[0].pcm[0] - 1 && clean[126] > clean[0]);
    short stems[HITS_STEMS * HITS_STEM_FRAMES];
    hits_stem_block(1, 4, stems);
    for (unsigned i = 0; i < HITS_STEM_FRAMES; ++i) assert(clean[i*2] == stems[i]);
    hits_stem_block(0, HITS_STEM_EMPTY, NULL);
    for (unsigned quality = 0; quality < QUALITY_CLEAN; ++quality) {
        p[S_QUALITY] = (short)clamp((QUALITY_CLEAN - (int)quality) * QUALITY_STEP, 0, 32767);
        assert(sample_quality_index(p[S_QUALITY]) == quality);
        fire(e, &v, p, 127);
        block(e, &v, pcm, p, 65536);
        unsigned changes = 0;
        for (int i = 2; i < 128; i += 2) changes += pcm[i] != pcm[i-2];
        assert(pcm[0] == sample_hold(sample_sources[0].pcm[0]) - 1 && changes < 5);
        assert(v.sample.clock == SAMPLE_RATE + 64u * sample_rates[quality] -
                          ((63u * sample_rates[quality] / SAMPLE_RATE) + 1u) * SAMPLE_RATE);
    }
    p[S_QUALITY] = 0;
    p[S_PITCH] = 12 * 512;
    fire(e, &v, p, 127);
    block(e, &v, pcm, p, 65536);
    assert(pcm[2] == sample_sources[0].pcm[2] - 1);
    p[S_PITCH] = 0;
    fire(e, &v, p, 127);
    block(e, &v, pcm, p, 32768);
    assert(v.sample.pos == 32u << SAMPLE_FRAC && pcm[4] == sample_sources[0].pcm[1] - 1);
    p[S_DRIVE] = 2047;
    fire(e, &v, p, 127);
    block(e, &v, pcm, p, 65536);
    assert(v.sample.held == 32767 && pcm[0] == 32766 && pcm[126] == 32766);
    p[S_DRIVE] = 0;
    p[S_LEVEL] = 0;
    fire(e, &v, p, 127);
    block(e, &v, pcm, p, 65536);
    for (unsigned i = 0; i < 128; ++i) assert(pcm[i] == 0);
    p[S_LEVEL] = 32767;
    p[S_ATTACK] = 32767;
    fire(e, &v, p, 127);
    block(e, &v, pcm, p, 65536);
    assert(!pcm[0] && pcm[126] > 0 && pcm[126] < clean[126] / 10);
    p[S_ATTACK] = 0;
    p[S_CUTS] = 63;
    fire(e, &v, p, 127);
    block(e, &v, pcm, p, 65536);
    assert(pcm[0] < clean[0] && pcm[126] < 20);
    p[S_CUTS] = 63 << 6;
    fire(e, &v, p, 127);
    block(e, &v, pcm, p, 65536);
    assert(pcm[0] < clean[0] / 4 && pcm[126] > pcm[0]);
    p[S_CUTS] = 0;
    p[S_LENGTH] = 4095;
    fire(e, &v, p, 127);
    block(e, &v, pcm, p, 65536);
    assert(v.sample.end >> SAMPLE_FRAC == 64 && pcm[0] == clean[0]);
    /* The decay is audible well before the old 32-frame terminal fade. */
    assert(pcm[40] > 0 && pcm[40] < clean[40] * 2 / 3);
    assert(pcm[80] < pcm[40] && e->finished(&v) && !pcm[126]);
    block(e, &v, pcm, p, 65536);
    for (unsigned i = 0; i < 128; ++i) assert(!pcm[i]);

    p[S_LENGTH] = 32767;
    for (int n = 0; n < 12; ++n) {
        p[S_PITCH] = (short)(n & 1 ? -12288 : 12288);
        p[S_CUTS] = (short)(n * 373);
        p[S_QUALITY] = (short)(n * 2901);
        p[S_DRIVE] = (short)(n * 185);
        fire(e, &v, p, n + 114);
        unsigned blocks = 0;
        while (!e->finished(&v)) {
            assert(++blocks < 300);
            block(e, &v, pcm, p, n & 1 ? 16384u : 262144u);
        }
    }
}

static void choke_test(const struct opus_engine *e)
{
    short dry[8], wet[8], pcm[128], ref_pcm[128];
    memcpy(dry, kit[4], sizeof dry);
    sample_defaults(dry);
    dry[S_MODEL] = (short)model_value(MODEL_COUNT);
    dry[S_LEVEL] = 32767;
    /* OPUS dispatches choke to a busy peer based on the group's return value. */
    dry[S_QUALITY] = dry[S_CUTS] = 0;
    dry[S_DRIVE] = 2 << 11;
    memcpy(wet, kit[0], sizeof wet);
    wet[S_DRIVE] = 2 << 11;
    assert(e->group(dry, 4) == e->group(wet, 0));
    struct voice sample, synth;
    e->init(&sample, 0);
    e->init(&synth, 1);
    fire(e, &sample, dry, 127);
    e->note_key(&synth, wet, 0, 127);
    block(e, &sample, ref_pcm, dry, 65536);
    e->choke(&sample);
    e->choke(&synth);
    assert(synth.choked && sample.sample.choke_left == SAMPLE_CHOKE);
    block(e, &sample, pcm, dry, 65536);
    assert(!e->finished(&sample) && pcm[0] > pcm[126] && pcm[126] > 0);
    e->choke(&sample);
    assert(sample.sample.choke_left == 64);
    block(e, &sample, pcm, dry, 65536);
    assert(e->finished(&sample) && pcm[0] > 0 && pcm[126] == 0);
    block(e, &sample, pcm, dry, 65536);
    assert(!peak(pcm));
}

static void mixed_pad_test(const struct opus_engine *e)
{
    short sample[8], sample_pcm[128], synth_pcm[128];
    memcpy(sample, kit[4], sizeof sample);
    sample_defaults(sample);
    sample[S_MODEL] = (short)model_value(MODEL_COUNT + 5);
    struct voice synth_voice, sample_voice;
    e->init(&synth_voice, 0);
    e->init(&sample_voice, 1);
    e->note_key(&synth_voice, kit[0], 0, 127);
    e->note_key(&sample_voice, sample, 4, 127);
    e->render(&synth_voice, synth_pcm, kit[0], NULL);
    block(e, &sample_voice, sample_pcm, sample, 65536);
    assert(synth_voice.model == KICK && peak(synth_pcm) > 0);
    assert(sample_voice.model == MODEL_COUNT + 5 && peak(sample_pcm) > 0);
    assert(!e->finished(&synth_voice) && !e->finished(&sample_voice));
    sample[S_MODEL] = (short)model_value(MODEL_COUNT + 1);
    e->note_key(&sample_voice, sample, 4, 127);
    assert(e->finished(&sample_voice));
    block(e, &sample_voice, sample_pcm, sample, 65536);
    assert(!peak(sample_pcm));
}

static void page_test(const struct opus_engine *e)
{
    current_drum_pad = 3;
    memcpy(mock_pad_params[3], kit[3], sizeof mock_pad_params[3]);
    mock_pad_params[3][S_MODEL] = (short)model_value(RING);
    mock_pad_params[3][S_LEVEL] = 32767;
    short *p = mock_pad_params[3];
    visible = (struct opus_page){.kind=OPUS_PAGE_DRUM, .where=OPUS_FX_DRUM,
                                 .t=1, .slot=2, .module=e};
    struct opus_page pg;
    opus_page_now(&pg);
    short other = mock_pad_params[4][S_MODEL];
    assert(e->page_key(&pg, 0x3b, 1));
    assert(model_index(p[S_MODEL]) == MODEL_COUNT && mock_pad_params[4][S_MODEL] == other);
    assert(e->page_key(&pg, 0x3b, 0) && model_index(p[S_MODEL]) == MODEL_COUNT);
    assert(e->page_turn(&pg, 0, 1) && p[S_PITCH] == 512);
    assert(e->page_turn(&pg, 1, 1) && p[S_QUALITY] == 0);
    for (int quality = QUALITY_CLEAN - 1; quality >= 0; --quality) {
        assert(e->page_turn(&pg, 1, -1) && sample_quality_index(p[S_QUALITY]) == (unsigned)quality);
    }
    for (unsigned quality = 1; quality <= QUALITY_CLEAN; ++quality) {
        assert(e->page_turn(&pg, 1, 1) && sample_quality_index(p[S_QUALITY]) == quality);
    }
    assert(e->page_turn(&pg, 1, -1) && p[S_QUALITY] == QUALITY_STEP);
    assert(e->page_turn(&pg, 2, 1) && p[S_ATTACK] == 328);
    assert(e->page_turn(&pg, 3, -1) && p[S_LENGTH] == 32767-328);
    assert(e->page_key(&pg, 0x3c, 1) && e->group(p, pg.key) == 1);
    assert(e->page_key(&pg, 0x3c, 0) && e->group(p, pg.key) == 1);
    assert(e->page_turn(&pg, 4, 1) && sample_drive(p[S_DRIVE]) == 1);
    assert(e->group(p, pg.key) == 1);
    assert(e->page_turn(&pg, 5, -1) && p[S_LEVEL] == 32767-328);
    assert(e->page_turn(&pg, 6, 1) && p[S_CUTS] == 1);
    defer_timer = 1;
    assert(e->page_turn(&pg, 7, 1) && p[S_CUTS] == 1);
    assert(e->page_turn(&pg, 7, -1) && p[S_CUTS] == 65);
    assert(e->page_turn(&pg, 7, -2) && p[S_CUTS] == 321);
    assert(e->page_turn(&pg, 7, 16) && p[S_CUTS] == 1);
    void *document = &pg;
    void *screen = &document;
    e->screen_init(screen);
    shifted = 0;
    e->screen_draw(screen, 0);
    assert(svg_nodes[242][0x50] && !svg_nodes[241][0x50]);
    assert(!strcmp(panel_text[2].shown, sample_sources[0].name));
    assert(!strcmp(panel_text[4].shown, "resample") && !strcmp(panel_text[8].shown, "hd"));
    assert(!strcmp(panel_text[12].shown, "choke 01"));
    shifted = 1;
    e->screen_draw(screen, 0);
    assert(!strcmp(panel_text[3].shown, "drive"));
    shifted = 0;
    assert(native_draws == 2 && parameter_labels == 4 && parameter_values == 4);
    assert(e->page_key(&pg, 0x3b, 1) && model_index(p[S_MODEL]) == MODEL_COUNT+5);
    assert(p[S_PITCH] == 512 && p[S_QUALITY] == QUALITY_STEP);
    assert(e->page_key(&pg, 0x3b, 1) && model_index(p[S_MODEL]) == KICK);
    e->screen_draw(screen, 0);
    assert(!svg_nodes[242][0x50] && svg_nodes[241][0x50]);
    assert(!strcmp(panel_text[2].shown, "kick"));

}

int main(void)
{
    assert(mkdtemp(sandbox));
    struct opl_self self = {0};
    mock_boot(&self);
    assert(registrations_count == 1);
    make_wave(44100, 2, 16, 512, 4700, 1);
    const char *incoming = HITS_SAMPLE_DIR "/.test-wave";
    assert(!take_wave("07_too-many.wav", incoming));
    assert(!take_wave("00_zero.wav", incoming));
    assert(!take_wave("01_bad\tname.wav", incoming));
    assert(!take_wave("01_extremely-long-name.wav", incoming));
    assert(!take_wave("01_wrong..wav", incoming));
    assert(!take_wave("01_.wav", incoming));
    assert(!take_wave("01_bad.flac", incoming));
    assert(take_wave("01_Kick.WAV", incoming));
    assert(!take_wave("06_kick.wav", incoming) && strstr(refused, "already"));
    assert(take_wave("06_Clap.wav", incoming));
    assert(!copy_writes);
    folder->changed();
    assert(notices == 1 && registrations_count == 1);
    mock_boot(&self);
    assert(registrations_count == 1 && !strcmp(sample_sources[0].name, "kick"));
    assert(!strcmp(sample_sources[5].name, "clap") && sample_sources[0].pcm[0] == 4100);
    assert(!sample_sources[1].frames);
    const int first_mark = hits_engine_mark;

    make_wave(44100, 1, 24, 512, 3000, 0);
    assert(!take_wave("01_Clipped.wav", incoming) && strstr(refused, "16-bit"));
    make_wave(44100, 1, 16, 512, 5200, 0);
    force_copy = 1;
    fail_headroom = 1;
    assert(!take_wave("01_Kick.WAV", incoming) && strstr(refused, "flash"));
    fail_headroom = 0;
    fail_create = 1;
    assert(!take_wave("01_Kick.WAV", incoming) && !strcmp(refused, "stage create failed"));
    fail_create = 0;
    fail_write = 1;
    assert(!take_wave("01_Kick.WAV", incoming) && !strcmp(refused, "stage write failed"));
    assert(fw_yaffs_open(HITS_SAMPLE_TEMP, 0, 0) < 0);
    fail_write = 0;
    fail_rename = 1;
    assert(!take_wave("01_Kick.WAV", incoming) && !strcmp(refused, "stage rename failed"));
    assert(fw_yaffs_open(HITS_SAMPLE_TEMP, 0, 0) < 0);
    fail_rename = 0;
    short_io = 1;
    assert(take_wave("01_Kick.WAV", incoming));
    short_io = force_copy = 0;
    assert(sample_sources[0].pcm[0] == 4100); /* Active playback is immutable until restart. */
    fail_journal = 1;
    mock_boot(&self);
    assert(journal_failures == 1 && sample_sources[0].pcm[0] == 4100);
    fail_journal = 0;
    mock_boot(&self);
    assert(hits_engine_mark == first_mark && sample_sources[0].frames == 512);
    for (unsigned i = 0; i < 512; ++i)
        assert(sample_sources[0].pcm[i] == 5200 + (int)i);
    audio_test(registered_hits);
#ifndef P3_CAPTURE_H
    relative_sampler_test(registered_hits);
#endif
    choke_test(registered_hits);
    page_test(registered_hits);
    mixed_pad_test(registered_hits);

    assert(take_wave("01_Snare.wav", incoming));
    mock_boot(&self);
    assert(fw_yaffs_open(HITS_SAMPLE_DIR "/01_Kick.WAV", 0, 0) < 0);
    assert(registrations_count == 1 && !strcmp(sample_sources[0].name, "snare"));
    assert(hits_engine_mark == first_mark);
    assert(fw_yaffs_unlink(HITS_SAMPLE_DIR "/06_Clap.wav") == 0);
    mock_boot(&self);
    assert(registrations_count == 1 && !sample_sources[5].frames);
    assert(fw_yaffs_unlink(HITS_SAMPLE_DIR "/01_Snare.wav") == 0);
    assert(fw_yaffs_unlink(incoming) == 0);
    mock_boot(&self);
    assert(registrations_count == 1);
    make_wave(48000, 2, 16, 96000, -7000, 0);
    for (unsigned slot = 1; slot <= SAMPLE_SLOTS; ++slot) {
        char file[24];
        snprintf(file, sizeof file, "%02u_sample%u.wav", slot, slot);
        assert(take_wave(file, incoming));
    }
    mock_boot(&self);
    assert(registrations_count == 1 && allocations_count == 6);
    for (unsigned slot = 1; slot <= SAMPLE_SLOTS; ++slot) {
        short p[8];
        memcpy(p, kit[slot], sizeof p);
        p[S_MODEL] = (short)model_value(MODEL_COUNT + (int)slot - 1);
        struct voice v;
        registered_hits->init(&v, 11);
        fire(registered_hits, &v, p, 127);
        assert(v.model == MODEL_COUNT + (int)slot - 1 && !registered_hits->finished(&v));
        assert(sample_sources[v.model - MODEL_COUNT].frames == 96000);
        char file[80];
        snprintf(file, sizeof file, HITS_SAMPLE_DIR "/%02u_sample%u.wav", slot, slot);
        assert(!fw_yaffs_unlink(file));
    }
    assert(!fw_yaffs_unlink(incoming));
    mock_boot(&self);
    assert(registrations_count == 1 && rmdir(sandbox) == 0);
    puts("PASS HITS sampler imports, WAV validation, numbered replacement, per-pad model selection, DSP, decay, direct drive, choke, 44.1 kHz stems, eight controls and native draw");
}
