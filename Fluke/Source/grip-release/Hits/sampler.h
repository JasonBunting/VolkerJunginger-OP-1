#ifndef HITS_SAMPLER_H
#define HITS_SAMPLER_H

enum { SAMPLE_RATE = 44100, SAMPLE_BLOCK = 64, SAMPLE_FRAC = 14, SAMPLE_FADE = 32 };
enum { QUALITY_COUNT = 5, QUALITY_CLEAN = QUALITY_COUNT - 1, QUALITY_STEP = 8192, DRIVE_STEPS = 24 };
/* COOKI's phase accumulator, four sample rates, rounded 8-bit codes and Q10 drive.
 * Clean mode plays the original PCM through the clean interpolation path. */
static const unsigned sample_rates[QUALITY_COUNT] = {1500, 3000, 6000, 12000, 0};
static const char *const sample_quality[QUALITY_COUNT] = {
    "low", "mid", "high", "hd", "clean"
};
static const unsigned short sample_gain[] = {
    1024, 1149, 1289, 1446, 1623, 1821, 2043, 2292, 2572, 2886, 3238, 3633,
    4077, 4574, 5132, 5758, 6461, 7249, 8134, 9126, 10240, 11489, 12891, 14464, 16229
};

static unsigned sample_quality_index(int value)
{
    /* Stored values start at Clean in 1.2.0. Keep them stable across updates. */
    return QUALITY_CLEAN - ((unsigned)(clamp(value, 0, 32767) + (QUALITY_STEP / 2)) >> 13);
}

static unsigned sample_drive(int value)
{
    return ((unsigned)(value & 2047) * DRIVE_STEPS + 1024) >> 11;
}

static unsigned sample_step(const struct sample_source *src, int pitch, unsigned ratio)
{
    /* phases[] covers semitones. Scaling the phase table makes the pitch products fit 32 bits. */
    unsigned note = (unsigned)(60 * 512 + clamp(pitch, -12288, 12288));
    unsigned a = phases[note >> 9] >> 8, b = phases[(note >> 9) + 1] >> 8;
    unsigned base = a + ((b - a) * (note & 511u) >> 9);
    const unsigned unity = phases[60] >> 8;
    unsigned factor = (base * 1024u + (unity >> 1)) / unity;
    unsigned transpose = ratio > 262144u ? 4096u : (ratio + 32u) >> 6;
    unsigned combined = (factor * transpose + 512u) >> 10;
    unsigned step = (src->step * combined + 512u) >> 10;
    return step ? step : 1;
}

static void sample_note(struct sample_voice *v, unsigned slot, int key, int velocity)
{
    v->pad = (unsigned)key;
    v->velocity = clamp(velocity, 0, 127);
    v->active = v->velocity && sample_sources[slot].frames;
    v->pos = v->age = 0;
    v->clock = SAMPLE_RATE;
    v->choke_left = 0;
    v->held = v->hp = v->lp = 0;
}

static int sample_read(const struct sample_source *src, unsigned pos)
{
    unsigned i = pos >> SAMPLE_FRAC;
    int a = src->pcm[i];
    int b = i + 1 < src->frames ? src->pcm[i+1] : a;
    return a + ((b - a) * (int)(pos & ((1u << SAMPLE_FRAC) - 1)) >> SAMPLE_FRAC);
}

static int sample_hold(int input)
{
    unsigned code = ((unsigned)(input + 32768) + 128u) >> 8;
    return (int)(code < 256 ? code : 255u) * 256 - 32768;
}

static int sample_filter(int input, int *state, int alpha)
{
    /* Q8 state avoids a DC offset on low-cut tails from rounding every update. */
    *state += ((input - (*state >> 8)) * alpha) >> 7;
    return *state >> 8;
}

static inline int sample_cuts(int input, int *low_state, int *high_state, int hp, int lp)
{
    if (hp) input = clamp(input - sample_filter(input, low_state, hp), -32768, 32767);
    if (lp) input = sample_filter(input, high_state, lp);
    return input;
}

static inline int sample_decay_gain(const struct sample_voice *v, unsigned pos)
{
    /* The decay follows source position so pitch bends cannot move its end. */
    unsigned offset = pos - v->decay_start;
    unsigned integer = offset >> SAMPLE_FRAC;
    unsigned fraction = offset & ((1u << SAMPLE_FRAC) - 1u);
    unsigned phase = integer * v->decay_recip + ((fraction * (v->decay_recip >> 7)) >> 7);
    int tail = 4096 - (int)(phase >> 12);
    return tail * tail >> 12;
}

static void sample_render(struct sample_voice *v, unsigned slot, short *out,
                          const short *par, const unsigned *pitch)
{
    unsigned i = 0;
    if (v->active) {
        const struct sample_source *src = &sample_sources[slot];
        const struct hits_mod_delta *mod = mod_for_pad((int)v->pad);
        if (!v->age) {
            unsigned length = (unsigned)hits_mod_relative(par[S_LENGTH],0,32767,mod_delta(mod,LENGTH));
            unsigned frames = (src->frames * (length + 1u)) >> 15;
            if (!frames) frames = 1;
            v->end = frames << SAMPLE_FRAC;
            /* Short Length settings devote more of the played region to decay. */
            unsigned fade_frames = (frames * (32767u - length)) >> 15;
            v->decay_start = (frames - fade_frames) << SAMPLE_FRAC;
            v->decay_recip = fade_frames ? (1u << 24) / fade_frames : 0;
            unsigned attack = (unsigned)hits_mod_relative(par[S_ATTACK],0,32767,mod_delta(mod,COLOR));
            v->attack = attack * 4410u >> 15;
            v->attack_step = v->attack ? 65536u / v->attack : 0;
        }
        unsigned step = sample_step(src, par[S_PITCH] + (mod_delta(mod, PITCH) * 6144 >> 15),
                                    pitch ? *pitch : 65536u);
        unsigned quality = sample_quality_index(hits_mod_relative(par[S_QUALITY],0,32767,-mod_delta(mod,TIMBRE)));
        unsigned rate = sample_rates[quality];
        int drive = sample_gain[sample_drive(par[S_DRIVE])];
        int level = (hits_mod_relative(par[S_LEVEL],0,32767,mod_delta(mod,LEVEL)) * (v->velocity + 1)) >> 7;
        unsigned low = (unsigned)hits_mod_relative((int)filter_position(par[S_CUTS],1),0,63,mod_delta(mod,LOW_CUT));
        unsigned high = (unsigned)hits_mod_relative((int)filter_position(par[S_CUTS],0),0,63,mod_delta(mod,HIGH_CUT));
        int hp = sample_low_alpha[low], lp = sample_high_alpha[high];
        unsigned left = v->end - v->pos;
        unsigned remaining = left > (SAMPLE_BLOCK + SAMPLE_FADE) * step ? SAMPLE_BLOCK + SAMPLE_FADE
                           : (left + step - 1u) / step;
        unsigned count = remaining < SAMPLE_BLOCK ? remaining : SAMPLE_BLOCK;
        unsigned choke = v->choke_left;
        if (choke && count > choke) count = choke;
        unsigned pos = v->pos, age = v->age, clock = v->clock;
        int held = v->held;
        for (; i < count; ++i) {
            if (!rate || clock >= SAMPLE_RATE) {
                int input = sample_read(src, pos);
                if (drive != 1024)
                    input = clamp(input * drive >> 10, -32768, 32767);
                held = rate ? sample_hold(input) : input;
                clock = rate ? clock - SAMPLE_RATE : SAMPLE_RATE;
            }
            clock += rate;
            int value = sample_cuts(held, &v->hp, &v->lp, hp, lp);
            int gain = level;
            if (age < v->attack) gain = gain * (int)(age * v->attack_step >> 8) >> 8;
            if (pos > v->decay_start)
                gain = gain * sample_decay_gain(v, pos) >> 12;
            unsigned remain = remaining - i;
            if (remain <= SAMPLE_FADE)
                gain = gain * (int)(remain - 1u) >> 5;
            if (choke) gain = gain * (int)(choke - i - 1u) >> 7;
            short word = (short)(value * gain >> 15);
            out[i * 2] = out[i * 2 + 1] = word;
            pos += step;
            ++age;
        }
        v->pos = pos;
        v->age = age;
        v->clock = clock;
        v->held = held;
        if (!hp) v->hp = 0;
        if (!lp) v->lp = 0;
        if (choke) v->choke_left -= i;
        if (pos >= v->end || (choke && !v->choke_left)) v->active = 0;
        capture_stem_at_rate(v->pad, out, i * 2, 1);
    }
    for (; i < SAMPLE_BLOCK; ++i)
        out[i * 2] = out[i * 2 + 1] = 0;
}

static void sample_defaults(volatile short *par)
{
    par[S_PITCH] = par[S_QUALITY] = par[S_ATTACK] = 0;
    par[S_LENGTH] = 32767;
    par[S_DRIVE] &= ~2047;
}

static void sample_turn(struct opus_page *pg, int shift, int encoder, int detents)
{
    volatile short *p = pg->par;
    if (!shift && encoder == 1) {
        int quality = (int)sample_quality_index(p[S_QUALITY]) + (detents > 0 ? 1 : -1);
        p[S_QUALITY] = (short)clamp((QUALITY_CLEAN - quality) * QUALITY_STEP, 0, 32767);
        return;
    }
    int tag = 2048 + encoder + 4 * shift + 8 * pg->key + 192 * pg->slot;
    detents = clamp(encoder_speed_turn(&hits_speed, plugin, hits_expire, p, tag, detents), -64, 64);
    if (!shift) {
        static const int steps[] = {512, 0, 328, 328};
        int limit = encoder == 0 ? 12288 : 32767;
        p[encoder] = (short)clamp(p[encoder] + detents * steps[encoder], encoder == 0 ? -limit : 0, limit);
    } else if (encoder == 0) {
        int drive = clamp((p[S_DRIVE] & 2047) + detents * 86, 0, 2047);
        p[S_DRIVE] = (short)((p[S_DRIVE] & ~2047) | drive);
    } else if (encoder == 1) {
        p[S_LEVEL] = (short)clamp(p[S_LEVEL] + detents * 328, 0, 32767);
    } else {
        turn_filter(&p[S_CUTS], encoder == 2, detents);
    }
}

static void draw_sample_controls(const short *p, int slot, void *raster)
{
    static const int colors[] = {OPUS_COLOR_E1, OPUS_COLOR_E2, OPUS_COLOR_E3, OPUS_COLOR_E4};
    static const char *const labels[][4] = {
        {"pitch", "resample", "attack", "length"}, {"drive", "pad level", "low cut", "high cut"}
    };
    char values[4][16];
    char number[16];
    int shift = !!fw_shift_held();
    if (!shift) {
        fw_snprintf(values[0], sizeof values[0], "%+d st", p[S_PITCH] / 512);
        fw_snprintf(values[1], sizeof values[1], "%s", sample_quality[sample_quality_index(p[S_QUALITY])]);
        fw_snprintf(values[2], sizeof values[2], "%d ms", clamp(p[S_ATTACK], 0, 32767) * 100 / 32767);
        fw_snprintf(values[3], sizeof values[3], "%u%%", ((unsigned)clamp(p[S_LENGTH], 0, 32767) * 100 + 16384) >> 15);
    } else {
        fw_snprintf(values[0], sizeof values[0], "+%u db", sample_drive(p[S_DRIVE]));
        fw_snprintf(values[1], sizeof values[1], "%u%%", ((unsigned)clamp(p[S_LEVEL], 0, 32767) * 100 + 16384) >> 15);
        unsigned low = filter_position(p[S_CUTS], 1), high = filter_position(p[S_CUTS], 0);
        if (low) fw_snprintf(values[2], sizeof values[2], "%u hz", sample_low_hz[low]);
        else sample_copy_name(values[2], "off");
        if (high) fw_snprintf(values[3], sizeof values[3], "%u hz", sample_high_hz[high]);
        else sample_copy_name(values[3], "off");
    }
    label(raster, 2, 8, 34, 16, OPUS_COLOR_E1,
          sample_sources[slot].frames ? sample_sources[slot].name : "sample missing");
    fw_snprintf(number, sizeof number, "choke %02d", group(p, 0));
    label(raster, 12, 8, 57, 8, OPUS_COLOR_E2, number);
    for (int i = 0; i < 4; ++i) {
        int x = 8 + 78 * i;
        label(raster, 3+i, x, 93, 11, colors[i], labels[shift][i]);
        label(raster, 7+i, x, 107, 18, colors[i], values[i]);
    }
}

static void register_samplers(struct opl_self *self)
{
    if (opus_on_folder(self, &sample_folder)) sample_scan(self);
    else opus_log(self, "sample: no usb folder");
}

#endif
