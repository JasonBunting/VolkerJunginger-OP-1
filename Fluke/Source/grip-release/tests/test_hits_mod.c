#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#define opl_init hits_init
#include "../Hits/braidslive.c"
#undef opl_init

static int selected = 1;
static int test_hits_is_selected(void) { return selected; }

#define plugin mod_plugin
#define opl_init hits_mod_init
#include "../HitsMod/hitsmod.c"
#undef opl_init
#undef plugin


static int slot_number = 2;
static unsigned fluke_state = (1u << 31) | 5;
static int shifted, fn_held, fluke_edited = 2;
static struct opus_page visible;
static const struct opus_lfo_type *registered;
static void (*mod_block_end)(void);
static int (*mod_key_event)(int, int);
static char text_slots[32][32];
static unsigned lines;
static unsigned lane_green, lane_red;

static int text_colours[32];
static unsigned rate_label_rgb[2];
static struct opus_tempo tempo = {.size = sizeof tempo, .mbpm = 120000};
static unsigned phase_calls;
static int art_error;

void opus_tempo(struct opus_tempo *out)
{
    assert(out->size == sizeof tempo);
    *out = tempo;
}

unsigned opus_tempo_phase(unsigned ticks)
{
    assert(ticks > 0);
    ++phase_calls;
    return (unsigned)((((unsigned long long)(tempo.ticks % ticks) << 16) + tempo.frac) * 65536 / ticks);
}

int fluke_drum_root(void) { return 60; }
int fluke_hits_cut(int pressed) { (void)pressed; return 0; }
int fluke_hits_hold(int pressed)
{
    if (pressed)
        fluke_state ^= 1u << 30;
    return 1;
}
static int current_drum_pad;
static short mock_pad_params[24][8];
int opus_drum_select_key(int key)
{
    assert(key >= 0 && key < 24);
    current_drum_pad = key;
    return 1;
}
int opus_drum_key(short par[8])
{
    memcpy(par, mock_pad_params[current_drum_pad], sizeof mock_pad_params[0]);
    return current_drum_pad;
}
int opus_set_setting(struct opl_self *self, const char *name, int value)
{ (void)self; (void)name; (void)value; return 1; }
void opus_page_bar(int x0, int y0, int x1, int y1, unsigned value, unsigned max, int colour)
{ assert(value <= max); opus_page_fill(x0, y0, x1, y1, colour); }
int opus_sound_slot(int instrument) { assert(instrument == OPUS_FX_DRUM); return slot_number; }
unsigned fluke_drum_keys(int *edited) { *edited = fluke_edited; return fluke_state; }
void fluke_hits_select_pad(int pad) { fluke_edited = pad; }
int fw_key_to_index(int key) { assert(key == 0x35 || key == 0x0d); return key == 0x35 ? 23 : 0; }
int opus_page_now(struct opus_page *page)
{
    *page = visible;
    if (page->kind == OPUS_PAGE_DRUM && page->module == &engine) {
        page->key = current_drum_pad;
        page->par = mock_pad_params[current_drum_pad];
        page->n = 8;
    }
    return 1;
}
const void *fw_json_get(const void *value, const char *key)
{ (void)value; (void)key; return 0; }
int fw_json_type(const void *value) { (void)value; return 0; }
int fw_json_as_int(const void *value) { (void)value; return 0; }
int fw_shift_held(void) { return shifted; }
int opus_fn_held(void) { return fn_held; }
int fw_snprintf(char *dst, unsigned size, const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    int length = vsnprintf(dst, size, fmt, args);
    va_end(args);
    return length;
}
int opus_lfo_register(struct opl_self *self, const struct opus_lfo_type *lfo)
{
    (void)self;
    registered = lfo;
    return 1;
}
void opus_on_key(struct opl_self *self, int (*callback)(int, int))
{ (void)self; mod_key_event = callback; }
void opus_on_main_pass(struct opl_self *self,void(*fn)(void)){assert(self&&fn);}
void opus_on_setting(struct opl_self *self, void (*fn)(const char *, int)) { assert(self && fn); }
void opus_on_block_end(struct opl_self *self, void (*callback)(void))
{ (void)self; mod_block_end = callback; }
void opus_page_fill(int x0, int y0, int x1, int y1, int colour)
{
    assert(x0 >= 0 && x0 <= x1 && x1 <= 319 && y0 >= 2 && y0 <= y1 && y1 <= 146);
    lane_green += colour == OPUS_RGB(0x08cc83);
    lane_red += colour == OPUS_RGB(0xff423f);
}
void opus_page_frame(int x0, int y0, int x1, int y1, int colour)
{
    opus_page_fill(x0, y0, x1, y1, colour);

}
void opus_page_line(int x0, int y0, int x1, int y1, int colour)
{
    (void)colour;
    assert(x0 >= 0 && x0 <= 319 && x1 >= 0 && x1 <= 319);
    assert(y0 >= 2 && y0 <= 146 && y1 >= 2 && y1 <= 146);
    ++lines;
}
void opus_page_text(struct opl_self *self, int slot, int x, int y, int size, int colour, const char *text)
{
    (void)self;
    assert((unsigned)slot < 32 && x >= 0 && x < 320 && y >= 2 && y + size <= 147);
    text_colours[slot] = colour;
    snprintf(text_slots[slot], sizeof text_slots[slot], "%s", text);
}
void opus_page_text_right(struct opl_self *self, int slot, int x, int y, int size, int colour, const char *text)
{ opus_page_text(self, slot, x, y, size, colour, text); }

static unsigned char svg_nodes[288][0x51], svg_colours[288][4];
static unsigned native_draws, edit_labels, parameter_labels, parameter_values;
static unsigned svg_index(const char *id)
{
    unsigned index;
    if (sscanf(id, "dk%u", &index) == 1) { assert(index < 24); return 1 + index; }
    if (sscanf(id, "mod%u", &index) == 1) { assert(index < 24); return 25 + index; }
    if (sscanf(id, "wave%u", &index) == 1) {
        assert(index / 10 < 2 && index % 10 < 5);
        return 49 + (index / 10) * 5 + index % 10;
    }
    if (sscanf(id, "edit%u", &index) == 1) { assert(index < 2); return 59 + index; }
    if (!strcmp(id, "selectsound")) return 61;
    if (!strcmp(id, "drumkeyboard")) return 86;
    if (sscanf(id, "red%u", &index) == 1) { assert(index < 24); return 62 + index; }
    if (sscanf(id, "pad%u", &index) == 1) { assert(index < 24); return 87 + index; }
    if (sscanf(id, "sprite%u", &index) == 1) { assert(index < 128); return 112 + index; }
    if (!strcmp(id, "flukekeys")) return 240;
    if (!strcmp(id, "fighteropponent")) return 241;
    if (!strcmp(id, "sampleopponent")) return 242;
    if (!strcmp(id, "robotaccent")) return 243;
    if (!strcmp(id, "roboteye")) return 244;
    if (!strcmp(id, "robotled")) return 245;
    if (!strcmp(id, "robotantenna")) return 246;
    assert(!strcmp(id, "fluxart"));
    return 0;
}
void *fw_svg_node_find(void *document, const char *id, int warn)
{ assert(document && !warn); return svg_nodes[svg_index(id)]; }
void *fw_screen_fill(void *screen, const char *id)
{ assert(screen); return svg_colours[svg_index(id)]; }
void *fw_screen_line_style(void *screen, const char *id)
{ return fw_screen_fill(screen, id); }
void fw_screen_draw(void *screen) { assert(screen); ++native_draws; }
void *fw_screen_raster(void) { return &native_draws; }
void *fw_text_new(void *mem, int x, int y, int size, const unsigned char *rgba, int align)
{
    assert(rgba[3] == 255);
    if (y == 9) {
        assert((x == 311 * 1024 || x == 244 * 1024) && size == 12 && align == 2);
        if (x == 311 * 1024) ++edit_labels;
    }
    if (y == 93 || y == 107) {
        assert(!align && (x / 1024 - 8) % 78 == 0);
        assert(size == (y == 93 ? 11 : 18));
        if (y == 93) {
            static const unsigned char encoder_colors[][3] = {
                {105, 142, 255}, {0, 237, 149}, {205, 205, 255}, {255, 66, 63}
            };
            const int column = (x / 1024 - 8) / 78;
            assert(column >= 0 && column < 4);
            assert(!memcmp(rgba, encoder_colors[column], 3));
            ++parameter_labels;
        }
        else ++parameter_values;
    }
    unsigned *text = mem;
    text[0] = (unsigned)x;
    text[1] = (unsigned)y;
    text[2] = (unsigned)rgba[0] << 16 | (unsigned)rgba[1] << 8 | rgba[2];
    text[3] = (unsigned)size;
    return mem;
}
static char native_target[3][16];
void fw_set_text(void *text, const char *value) {
    assert(text && value);
    unsigned *pos=text;
    int index=pos[0]==252u*1024u&&pos[1]==38?0:
              pos[0]==252u*1024u&&pos[1]==65?1:
              pos[0]==242u*1024u&&pos[1]==107?2:-1;
    if(index>=0){
        for(const char *p=value;*p;++p)assert(*p<'A'||*p>'Z');
        snprintf(native_target[index],sizeof native_target[index],"%s",value);
    }
}
void fw_text_draw(void *text, void *raster, const int *matrix)
{
    unsigned *position = text;
    assert(raster == &native_draws);
    int scale = position[1] >= 93 ? 983 : 1024;
    assert(matrix[0] == scale && matrix[4] == scale);
    assert(matrix[6] == (int)(position[0] / 1024) * (1024 - scale));
    assert(matrix[7] == 146 * (1024 - scale));
    if (position[1] == 128 && (position[0] == 86 * 1024 || position[0] == 113 * 1024)) {
        assert(position[3] == 9);
        rate_label_rgb[position[0] == 113 * 1024] = position[2];
    }
}
int opus_art_text(struct opl_self *self, const char *name, const char *svg, unsigned len)
{
    assert(self && len == strlen(svg));
    assert(!strcmp(name, "panel.svg"));
    assert(strstr(svg, "id=\"drumkeyboard\"") || strstr(svg, "id=\"flukekeys\""));
    return art_error ? -1 : 1;
}

static void test_pad_decimate(void)
{
    short par[8], stored[8];
    memcpy(par, kit[0], sizeof par);
    par[7] = 3 << 13;
    memcpy(stored, par, sizeof stored);
    stored[7] = (short)(0x8000u | (unsigned short)par[7]);
    struct voice normal, restored;
    short expected[128], actual[128];
    note_key(&normal, par, 0, 100);
    note_key(&restored, stored, 0, 100);
    render(&normal, expected, par, NULL);
    render(&restored, actual, stored, NULL);
    assert(!memcmp(expected, actual, sizeof expected));
}

static void end_block(void)
{
    finish_kick_block();
    mod_block_end();
}

static int peak(const short samples[128])
{
    int maximum = 0;
    for (unsigned i = 0; i < 128; ++i) {
        int value = samples[i] < 0 ? -samples[i] : samples[i];
        if (value > maximum)
            maximum = value;
    }
    return maximum;
}

static void test_waveforms(void)
{
    const int samples[WAVE_COUNT][4] = {
        {0, 32767, 0, -32767}, {0, 32767, 0, -32767},
        {-32767, -16383, 1, 16385}, {32767, 16383, -1, -16385},
        {32767, 32767, -32767, -32767}
    };
    for (unsigned wave = 0; wave < WAVE_COUNT; ++wave)
        for (unsigned quarter = 0; quarter < 4; ++quarter)
            assert(wave_value(wave, quarter << 30) == samples[wave][quarter]);
    assert(lfo_phase_step(0) > lfo_phase_step(63));
}

static void test_transport(short params[PARAM_COUNT])
{
    struct clock_state clock = {0};
    struct opus_lfo lfo = {.instrument = OPUS_FX_DRUM, .slot = 2, .pass = 3,
                           .params = params, .state = &clock};
    params[0] = WORD(32, 31, SQUARE, LENGTH);
    params[1] = WORD(43, 31, SQUARE, LEVEL);
    short sound[8], out[128], dry[128];
    memcpy(sound, kit[0], sizeof sound);
    sound[HITS_PAD_LEVEL] = 12000;

    /* Pass 3 must publish before the first real HITS render in this block. */
    assert(registered->apply(&lfo) == 0);
    assert(mod_for_pad(0)->value[LENGTH] == 32767 && mod_for_pad(0)->value[LEVEL] == 32767);
    assert(mod_for_pad(23)->value[LENGTH] == 0 && mod_for_pad(23)->value[LEVEL] == 0);
    unsigned phase = clock.osc[0].phase;
    registered->tick(&lfo);
    assert(clock.osc[0].phase == phase);

    struct voice modulated = {0}, other = {0};
    init(&modulated, 0);
    init(&other, 0);
    note_key(&modulated, sound, 0, 127);
    note_key(&other, sound, 23, 127);
    render(&modulated, out, sound, 0);
    render(&other, dry, sound, 0);
    assert(modulated.end == hits_length_ticks(32767));
    assert(other.end == hits_length_ticks((unsigned)sound[HITS_PAD_LENGTH]));
    assert(peak(dry) > 0 && peak(out) > peak(dry));
    slot_number = 3;
    assert(!mod_for_pad(0));
    slot_number = 2;
    end_block();
    assert(!mod_for_pad(0));

    /* Run past half a cycle with no note triggers or voice passes. */
    for (unsigned i = 0; i < 500; ++i) {
        registered->tick(&lfo);
        end_block();
    }
    assert(clock.osc[0].phase == phase + 500u * lfo_phase_step(32));
    assert(clock.osc[1].phase != clock.osc[0].phase);
    registered->apply(&lfo);
    assert(mod_for_pad(0)->value[LENGTH] == -32767 && mod_for_pad(0)->value[LEVEL] == -32767);

    /* Existing hit keeps Length, but Level changes on the next voice block. */
    render(&modulated, out, sound, 0);
    assert(modulated.end == hits_length_ticks(32767) && peak(out) == 0);
    note_key(&modulated, sound, 0, 127);
    render(&modulated, out, sound, 0);
    assert(modulated.end == hits_length_ticks(0) && peak(out) == 0);
    assert(sound[HITS_PAD_LEVEL] == 12000 && sound[HITS_PAD_LENGTH] == kit[0][HITS_PAD_LENGTH]);
    end_block();

    /* Two independent offsets add when both LFOs target LEVEL. */
    params[46] = WORD(63, 7, SQUARE, LEVEL);
    params[47] = WORD(63, 11, SQUARE, LEVEL);
    registered->tick(&lfo);
    assert(mod_for_pad(23)->value[LENGTH] == 0);
    int offset_a = wave_value(SQUARE, clock.osc[46].phase) * 7 / 31;
    int offset_b = wave_value(SQUARE, clock.osc[47].phase) * 11 / 31;
    assert(mod_for_pad(23)->value[LEVEL] == offset_a + offset_b);
    params[46] = defaults[46];
    params[47] = defaults[47];
    end_block();

    /* Bypass and synth passes cannot publish drum modulation. */
    lfo.instrument = OPUS_FX_SYNTH;
    registered->tick(&lfo);
    registered->apply(&lfo);
    assert(!mod_for_pad(0));
    lfo.instrument = OPUS_FX_DRUM;
    note_key(&modulated, sound, 0, 127);
    render(&modulated, out, sound, 0);
    assert(modulated.end == hits_length_ticks((unsigned)sound[HITS_PAD_LENGTH]) && peak(out) > 0);

    /* Keep phase over a slot/toggle gap and a manual rate edit. */
    phase = clock.osc[0].phase;
    for (unsigned i = 0; i < 10; ++i)
        end_block();
    params[0] = WORD(63, 31, SINE, LENGTH);
    registered->tick(&lfo);
    assert(clock.osc[0].phase == phase + 10u * lfo_phase_step(32) + lfo_phase_step(63));
    end_block();
}

static void test_relative_modulation(void)
{
    assert(hits_mod_relative(100,0,127,16384)==114);
    assert(hits_mod_relative(100,0,127,-16384)==50);
    assert(hits_mod_relative(100,0,127,0)==100);
    assert(hits_mod_relative(24575,0,32767,16384)==28671);
    for (int base=0; base<=127; ++base) {
        assert(hits_mod_relative(base,0,127,-32767)==0);
        assert(hits_mod_relative(base,0,127,32767)==127);
        int prev=0;
        for (int delta=-32767; delta<=32767; delta+=127) {
            int value=hits_mod_relative(base,0,127,delta);
            assert(value>=prev && value<=127);
            prev=value;
        }
    }
    assert(hits_mod_relative(-1,0,127,0)==0);
    assert(hits_mod_relative(128,0,127,0)==127);
    struct hits_mod_delta table[24]={0};
    struct voice v={0};
    short sound[8], out[128];
    memcpy(sound,kit[0],sizeof sound);
    sound[HITS_PAD_LENGTH]=24575;
    sound[HITS_PAD_LEVEL]=12000;
    table[0].value[LENGTH]=16384;
    table[0].value[LEVEL]=-16384;
    hits_mod_publish_v2(2,table);
    init(&v,0);
    note_key(&v,sound,0,127);
    render(&v,out,sound,0);
    assert(v.end==hits_length_ticks(28671));
    assert(sound[HITS_PAD_LENGTH]==24575 && sound[HITS_PAD_LEVEL]==12000);
    end_block();
    puts("PASS relative HITS range, endpoints and note-on length");
}

static void test_extended_targets(short params[PARAM_COUNT])
{
    short settings[PARAM_COUNT];
    memcpy(settings, params, sizeof settings);
    struct clock_state clock = {0};
    struct opus_lfo lfo = {.instrument = OPUS_FX_DRUM, .slot = 2,
                           .params = settings, .state = &clock};
    settings[0] = WORD(63, 31, SQUARE, LENGTH);
    settings[1] = WORD(63, 0, SQUARE, LEVEL);
    short base[8], dry[128], wet[128];
    memcpy(base, kit[0], sizeof base);
    base[1] = base[2] = 12000;
    struct voice voice = {0};
    init(&voice, 0);
    note_key(&voice, base, 0, 127);
    render(&voice, dry, base, 0);
    assert(peak(dry) > 0);

    for (unsigned target = PITCH; target < TARGET_COUNT; ++target) {
        edit_target(settings, 0, target);
        assert(read_setting(settings, 0).target == target && read_setting(settings, 1).target == LEVEL);
        registered->tick(&lfo);
        assert(mod_for_pad(0)->value[target] == 32767);
        assert(mod_for_pad(1)->value[target] == 0);
        struct voice modulated = {0};
        init(&modulated, 0);
        note_key(&modulated, base, 0, 127);
        render(&modulated, wet, base, 0);
        assert(memcmp(dry, wet, sizeof dry));
        end_block();
    }
}

static void test_page(short params[PARAM_COUNT])
{
    visible = (struct opus_page){.kind = OPUS_PAGE_LFO, .t = 4, .where = OPUS_FX_DRUM,
                                 .module = registered, .on = 1, .slot = 2,
                                 .par = params, .n = PARAM_COUNT};
    fluke_edited = -1;
    fluke_state = (1u << 31) | (1u << 28);
    short before[PARAM_COUNT];
    memcpy(before, params, sizeof before);
    for (int encoder = 0; encoder < 4; ++encoder)
        assert(registered->page_turn(&visible, encoder, 1));
    assert(registered->page_key(&visible, 0x3b, 1));
    assert(!memcmp(before, params, sizeof before) && active_lfo[2] == 0);
    registered->page();
    assert(!strcmp(text_slots[18], "select sound with shift + note"));

    /* Active FLUKE can pick a pad from the FLUX page. */
    shifted = 1;
    assert(!mod_key_event(0x35, 1) && fluke_edited == 23);
    assert(!mod_key_event(0x35, 0) && fluke_edited == 23);
    int direct_edit;
    hits_mod_keyboard(&direct_edit);
    assert(direct_edit == 23);
    shifted = 0;
    short direct_setting = params[46];
    assert(registered->page_turn(&visible, 1, 1));
    assert(unpack(params[46]).rate == unpack(direct_setting).rate + 1);
    params[46] = direct_setting;
    fluke_state = (1u << 31) | (1u << 28) | (1u << 23) | 5;
    shifted = 1;
    assert(!registered->page_key(&visible, 0x3b, 1));
    assert(!registered->page_turn(&visible, 1, 1));
    shifted = 0;
    assert(registered->page_key(&visible, 0x3b, 1));

    short other_pad = params[0];
    short same_pad_a = params[46];
    assert(registered->page_turn(&visible, 0, 2));
    assert(registered->page_turn(&visible, 1, 64));
    assert(registered->page_turn(&visible, 2, 32));
    assert(registered->page_turn(&visible, 3, 2));
    assert(params[0] == other_pad && params[46] == same_pad_a);
    struct setting b = read_setting(params, 47);
    assert(b.wave == RAMP_DOWN && b.rate == 63 && b.depth == 31 && b.target == TIMBRE);

    registered->page();
    assert(lines == 132 && lane_green >= 1 && lane_red == 1);
    assert(!strcmp(registered->name, "flux"));
    assert(!strcmp(text_slots[2], "edit e5") && !strcmp(text_slots[3], "a") &&
           !strcmp(text_slots[6], "b") && !text_slots[5][0] && !text_slots[8][0] &&
           !strcmp(text_slots[13], "ramp-") && !strcmp(text_slots[14], "10000") &&
           !strcmp(text_slots[15], "100%") && !strcmp(text_slots[16], "timb") &&
           !strcmp(text_slots[7], "timbre"));
    void *screen = svg_nodes;
    registered->screen_init(&screen);
    registered->screen_draw(&screen, 0);
    assert(native_draws == 1 && edit_labels == 1 && parameter_labels == 4 && parameter_values == 4);
    assert(!svg_nodes[svg_index("dk23")][0x50] && svg_nodes[svg_index("dk2")][0x50]);
    assert(svg_nodes[svg_index("red23")][0x50]);
    assert(!svg_nodes[svg_index("selectsound")][0x50]);
    assert(!svg_nodes[svg_index("dk1")][0x50] && svg_nodes[svg_index("mod23")][0x50]);
    assert(svg_nodes[svg_index("wave13")][0x50] && !svg_nodes[svg_index("wave11")][0x50]);
    assert(svg_nodes[svg_index("edit1")][0x50] && !svg_nodes[svg_index("edit0")][0x50]);
    /* FLUKE OFF hides the keyboard and edit prompt with a stale edited pad. */
    fluke_state &= ~(1u << 28);
    registered->screen_draw(&screen, 0);
    assert(!svg_nodes[svg_index("drumkeyboard")][0x50] &&
           !svg_nodes[svg_index("selectsound")][0x50]);
    memset(text_slots, 0, sizeof text_slots);
    registered->page();
    assert(!strcmp(text_slots[2], "f3") && !text_slots[18][0]);
    for (unsigned i = 9; i <= 16; ++i)
        assert(text_slots[i][0]);
    short old_rate = params[1], old_edited = params[47];
    assert(registered->page_turn(&visible, 1, 1));
    assert(params[1] != old_rate && params[47] == old_edited);
    shifted = 1;
    assert(!mod_key_event(0x0d, 1) && fluke_edited == 23);
    shifted = 0;
    for (unsigned pad = 0; pad < HITS_MOD_PADS; ++pad)
        assert(!svg_nodes[1 + pad][0x50]);

    static unsigned char hits_green[24][0x51], hits_red[24][0x51];
    for (unsigned pad = 0; pad < HITS_MOD_PADS; ++pad) {
        pad_node[pad] = hits_green[pad];
        edit_node[pad] = hits_red[pad];
    }
    show_fluke_keys(5, 23);
    assert(hits_green[0][0x50] && hits_green[2][0x50] && hits_red[23][0x50]);
    show_fluke_keys(0, 23);
    for (unsigned pad = 0; pad < HITS_MOD_PADS; ++pad) {
        assert(!hits_green[pad][0x50]);
        assert(hits_red[pad][0x50] == (pad == 23));
    }
    fluke_state |= 1u << 28;
    fluke_edited = -1;
    registered->screen_draw(&screen, 0);
    assert(svg_nodes[svg_index("selectsound")][0x50] && !svg_nodes[svg_index("wave13")][0x50]);
    int edited;
    fluke_state &= ~(1u << 31);
    assert(!hits_mod_keyboard(&edited) && edited == -1);
    selected = 0; flux_check_providers();
    assert(!registered->page_turn(&visible, 1, 1));
    registered->page();
    assert(!strcmp(text_slots[1], "needs hits / HITSMD"));
    registered->screen_draw(&screen, 0);
    assert(!svg_nodes[svg_index("fluxart")][0x50] && svg_nodes[svg_index("selectsound")][0x50]);
    /* HITS in the drum slot cannot serve a synth-slot FLUX instance. */
    selected = 1; flux_check_providers();
    visible.where = OPUS_FX_SYNTH;
    memset(text_slots, 0, sizeof text_slots);
    registered->page();
    assert(!strcmp(text_slots[1], "needs hits / HITSMD"));
    assert(!text_slots[9][0] && !text_slots[18][0]);
    registered->screen_draw(&screen, 0);
    assert(!svg_nodes[svg_index("drumkeyboard")][0x50]);
    assert(!registered->page_turn(&visible, 1, 1));
    /* Neither drawing path paints over the host OFF screen. */
    for (int where = OPUS_FX_SYNTH; where <= OPUS_FX_DRUM; ++where) {
        visible.where = where;
        visible.on = 0;
        unsigned drawn = native_draws;
        unsigned drawn_lines = lines;
        memset(text_slots, 0, sizeof text_slots);
        registered->page();
        registered->screen_draw(&screen, 0);
        assert(native_draws == drawn && lines == drawn_lines);
        for (unsigned i = 0; i < 32; ++i)
            assert(!text_slots[i][0]);
    }
    visible.where = OPUS_FX_DRUM;
    visible.on = 1;
    selected = 0; flux_check_providers();
}

static void test_musical_rate(void)
{
    short params[PARAM_COUNT];
    memcpy(params, defaults, sizeof params);
    unsigned slot = 2;
    active_lfo[slot] = 0;
    current_drum_pad = 0;
    fluke_state = 0;
    selected = 1; flux_check_providers();
    visible = (struct opus_page){.kind = OPUS_PAGE_LFO, .t = 4, .where = OPUS_FX_DRUM,
                                 .module = registered, .on = 1, .slot = slot,
                                 .par = params, .n = PARAM_COUNT};
    params[0] = WORD(41, 12, TRIANGLE, LEVEL); /* 750 ms at 120 BPM => dotted quarter. */
    short other = params[1];
    struct setting before = read_setting(params, 0);
    assert(!before.sync && periods[before.rate] == 750);
    void *screen = svg_nodes;
    registered->screen_init(&screen);
    registered->page();
    registered->screen_draw(&screen, 0);
    assert(!strcmp(text_slots[14], "750"));
    assert(text_colours[RATE_MS_LABEL] == FLUX_GREEN && text_colours[RATE_SYNC_LABEL] == FLUX_GREEN_DIM);
    assert(rate_label_rgb[0] == 0x00ed95 && rate_label_rgb[1] == 0x005f3c);

    assert(registered->page_key(&visible, 0x3c, 1));
    struct setting sync = read_setting(params, 0);
    assert(sync.sync && !strcmp(division_names[sync.rate], "1/4d") && division_ticks[sync.rate] == 144);
    assert(sync.wave == before.wave && sync.target == before.target && sync.depth == before.depth);
    short saved = params[0];
    assert(registered->page_key(&visible, 0x3c, 0) && params[0] == saved && params[1] == other);
    registered->page();
    registered->screen_draw(&screen, 0);
    assert(!strcmp(text_slots[14], "1/4d"));
    assert(!strcmp(text_slots[RATE_MS_LABEL], "ms") && !strcmp(text_slots[RATE_SYNC_LABEL], "sync"));
    assert(text_colours[RATE_MS_LABEL] == FLUX_GREEN_DIM && text_colours[RATE_SYNC_LABEL] == FLUX_GREEN);
    assert(rate_label_rgb[0] == 0x005f3c && rate_label_rgb[1] == 0x00ed95);

    assert(registered->page_turn(&visible, 1, 1) && unpack(params[0]).rate == sync.rate - 1);
    assert(registered->page_turn(&visible, 1, -1) && params[0] == saved);
    assert(registered->page_turn(&visible, 1, 100) && unpack(params[0]).rate == 0);
    assert(registered->page_turn(&visible, 1, -100) && unpack(params[0]).rate == DIV_COUNT - 1);
    params[0] = saved;
    assert(registered->page_turn(&visible, 2, 1) && unpack(params[0]).sync);
    assert(registered->page_turn(&visible, 3, 1) && read_setting(params, 0).target == PITCH);
    assert(registered->page_key(&visible, 0x3c, 1));
    assert(!unpack(params[0]).sync && periods[unpack(params[0]).rate] == 750);
    assert(read_setting(params, 0).target == PITCH && params[1] == other);

    /* Each division follows the transport once per block even across pads. */
    params[0] = params[2] = saved;
    struct clock_state clock = {0};
    struct opus_lfo lfo = {.instrument = OPUS_FX_DRUM, .slot = slot, .pass = 3,
                           .params = params, .state = &clock};
    tempo.ticks = 36;
    phase_calls = 0;
    registered->apply(&lfo);
    assert(clock.osc[0].phase == 0x40000000u && clock.osc[2].phase == clock.osc[0].phase);
    assert(mod_for_pad(0)->value[PITCH] > 0 && phase_calls == 1);
    unsigned free_phase = clock.osc[1].phase;
    registered->tick(&lfo);
    assert(phase_calls == 1);
    tempo.ticks = 0;
    end_block();
    registered->tick(&lfo);
    assert(phase_calls == 2 && clock.osc[0].phase == 0 && clock.osc[2].phase == 0);
    assert(clock.osc[1].phase == free_phase + lfo_phase_step(unpack(other).rate));
    end_block();
    puts("PASS FLUX tempo phase, green-push toggling, preset words, native and fallback MS/SYNC colours");
}

static void test_companion_activity(short params[PARAM_COUNT])
{
    end_block();
    assert(!flux_active(2));
    struct hits_mod_delta silent[HITS_MOD_PADS] = {0};
    hits_mod_publish_v2(2, silent);
    end_block();
    assert(flux_active(2) && !flux_active(3));
    end_block();
    assert(!flux_active(2));

    selected = 1; flux_check_providers();
    visible = (struct opus_page){.kind = OPUS_PAGE_LFO, .t = 4, .where = OPUS_FX_DRUM,
                                 .module = registered, .on = 1, .slot = 2,
                                 .par = params, .n = PARAM_COUNT};
    fluke_state = 1u << 31;
    fluke_edited = -1;
    assert(hits_fluke_hold_state() == -1);
    assert(!registered->page_key(&visible, 0x3e, 1));
    fluke_state |= 1u << 28;
    assert(hits_fluke_hold_state() == 0);
    registered->page();
    assert(!strcmp(text_slots[24], "hold"));
    assert(registered->page_key(&visible, 0x3e, 1));
    assert(registered->page_key(&visible, 0x3e, 0));
    assert(hits_fluke_hold_state() == 1);
    registered->page();
    assert(!strcmp(text_slots[23], "hold"));
    assert(registered->page_key(&visible, 0x3e, 1));
    assert(hits_fluke_hold_state() == 0);
    fluke_state = 0; /* Accepted press must own its release after disable. */
    assert(mod_key_event(0x3e,0) && !flux_hold_owner);
    assert(!mod_key_event(0x3e,0));
}

static void test_direct_hits_selection(short params[PARAM_COUNT])
{
    fluke_state = 0;
    fluke_edited = -1;
    assert(!fluke_link && hits_fluke_hold_state() == -1);
    visible = (struct opus_page){.kind = OPUS_PAGE_DRUM, .t = 1,
                                 .where = OPUS_FX_DRUM, .module = &engine};
    shifted = 1;
    assert(!hits_keyboard(0x35, 1));
    int edited;
    assert(!hits_mod_keyboard(&edited) && edited == -1);
    visible = (struct opus_page){.kind = OPUS_PAGE_LFO, .t = 4, .where = OPUS_FX_DRUM,
                                 .module = registered, .on = 1, .slot = 2,
                                 .par = params, .n = PARAM_COUNT};
    assert(!mod_key_event(0x35, 1) && control_pad() == 0);
    shifted = 0;
    short original = params[0];
    assert(registered->page_turn(&visible, 1, -1));
    assert(unpack(params[0]).rate == unpack(original).rate - 1);
    params[0] = original;
    registered->page();
    assert(!strcmp(text_slots[2], "f3") && !text_slots[18][0]);
    assert(lane_green == 0 && lane_red == 0);
    lines = 0;

}

static void test_edit_pad_retarget(void)
{
    selected = 1; flux_check_providers();
    fluke_state = (1u << 31) | (1u << 28);
    fluke_edited = 23;
    current_drum_pad = 0;  /* Simulate playback changing the OS pad. */
    visible = (struct opus_page){.kind = OPUS_PAGE_DRUM, .t = 1,
                                 .where = OPUS_FX_DRUM, .module = &engine};
    struct opus_page page;
    assert(opus_page_now(&page) && page.key == 0);
    assert(engine.page_turn(&page, 0, 1));
    assert(current_drum_pad == 23 && page.key == 23);
    assert(mock_pad_params[0][0] == 0 && mock_pad_params[23][0] == 512);
    current_drum_pad = 0;
    assert(opus_page_now(&page));
    assert(engine.page_key(&page, 0x3b, 1));
    assert(current_drum_pad == 23 && mock_pad_params[0][4] == 0 &&
           mock_pad_params[23][4] != 0);
    /* Native Hold shouldn't toggle twice or leak a release to another page. */
    assert(engine.page_key(&page,0x3e,1));
    assert(hits_fluke_hold_state()==1);
    assert(engine.page_key(&page,0x3e,1)&&hits_fluke_hold_state()==1);
    shifted=fn_held=1;fluke_state=0;
    visible.kind=OPUS_PAGE_LFO;
    assert(hits_keyboard(0x3e,0)&&!native_hold_owned);
    assert(!hits_keyboard(0x3e,0));
    shifted=fn_held=0;
}

static const struct hits_grip_link *grip_companion;
static int capture_grip_link(struct opus_page *page, int code, int pressed)
{
    assert(code == HITS_GRIP_CONNECT_KEY && !pressed);
    grip_companion = page->inst;
    return 1;
}

static void test_grip_connection(void)
{
    static const struct opus_effect grip = {
        .size = sizeof(struct opus_effect), .name = "grip", .page_key = capture_grip_link
    };
    visible = (struct opus_page){.kind = OPUS_PAGE_EFFECT, .where = OPUS_FX_MASTER,
                                 .module = &grip};
    connect_visible_grip();
    assert(grip_companion && grip_companion->kick_peak == hits_kick_peak &&
           grip_companion->connect_fluke == hits_connect_fluke &&
           grip_companion->hold_state == hits_fluke_hold_state);
}

static int defer_timer;
void opus_key_timer(struct opl_self *self, unsigned ms, void (*fn)(void))
{ (void)self; assert(ms == 120); if (!defer_timer) fn(); }
static void test_link_stems(void)
{
    short pcm[HITS_STEMS * HITS_STEM_FRAMES] = {0};
    short signal[128];
    struct voice hit = {0};
    const unsigned pads = 0u | (2u << 5) | (8u << 10);
    hits_stem_block(5, pads, pcm);
    finish_audio_block();
    init(&hit, 0);
    note_key(&hit, kit[0], 0, 100);
    render(&hit, signal, kit[0], NULL);
    assert(peak(signal) > 0);
    capture_stem(2, signal, 128); /* Not subscribed. */
    hits_stem_block(5, pads, pcm);
    for (unsigned i = 0; i < HITS_STEM_FRAMES; ++i) {
        assert(pcm[i] == signal[(i / 4) * 8]);
        assert(pcm[2 * HITS_STEM_FRAMES + i] == 0);
    }
    finish_audio_block();
    for (unsigned i = 0; i < 128; ++i) signal[i] = 22000;
    capture_stem(8, signal, 16);
    capture_stem(8, signal, 8);
    hits_stem_block(5, pads, pcm);
    assert(pcm[128] == 32767 && pcm[132] == 22000 && pcm[136] == 0);
    capture_stem(0, signal, 8);
    hits_stem_block(1, pads | 1u, pcm); /* Reassignment discards the old pad. */
    assert(pcm[0] == 0);
    finish_audio_block();
    finish_audio_block(); /* No consumer renewed the request. */
    assert(!stem_mask);
    const unsigned keys[HITS_STEMS] = {18, 0, 6, 3, 21, 11};
    unsigned six_pads = 0;
    for (unsigned lane = 0; lane < HITS_STEMS; ++lane)
        six_pads |= keys[lane] << (lane * HITS_STEM_PAD_BITS);
    hits_stem_block(HITS_STEM_MASK, six_pads, pcm);
    finish_audio_block();
    short expected[HITS_STEMS][HITS_STEM_FRAMES];
    for (unsigned lane = 0; lane < HITS_STEMS; ++lane) {
        struct voice voice = {0};
        unsigned pad = keys[lane];
        init(&voice, (int)lane);
        note_key(&voice, kit[pad], (int)pad, 100);
        render(&voice, signal, kit[pad], NULL);
        for (unsigned i = 0; i < HITS_STEM_FRAMES; ++i)
            expected[lane][i] = signal[(i / 4) * 8];
    }
    hits_stem_block(HITS_STEM_MASK, six_pads, pcm);
    assert(!memcmp(pcm, expected, sizeof pcm));
    hits_stem_block(0, HITS_STEM_EMPTY, NULL);
    finish_audio_block();
    puts("PASS HITS PCM stems: six simultaneous voices, subscription gate, summed tails, clipping, reassignment, disconnect");
}

static void test_dynamic_stems(void)
{
    const unsigned keys[HITS_STEMS] = {23, 3, 0, 7, 18, 12};
    short pcm[HITS_STEMS * HITS_STEM_FRAMES] = {0};
    short signal[128];
    struct voice voice = {0};
    init(&voice, 0);
    note_key(&voice, kit[4], 4, 100);
    assert(learned_pads == HITS_STEM_EMPTY);
    hits_learn.enable(1);
    note_key(&voice, kit[5], 5, 0);
    note_key(&voice, kit[0], 24, 100);
    assert((learned_pads & HITS_STEM_EMPTY) == HITS_STEM_EMPTY);
    hits_stem_block(HITS_STEM_MASK, HITS_STEM_DYNAMIC, pcm);
    finish_audio_block();
    short expected[HITS_STEMS][HITS_STEM_FRAMES];
    for (unsigned lane = 0; lane < HITS_STEMS; ++lane) {
        unsigned pad = keys[lane];
        note_key(&voice, kit[pad], (int)pad, 100);
        render(&voice, signal, kit[pad], NULL);
        for (unsigned i = 0; i < HITS_STEM_FRAMES; ++i)
            expected[lane][i] = signal[(i / 4) * 8];
        assert(peak(signal) > 0);
        note_key(&voice, kit[pad], (int)pad, 100);
    }
    note_key(&voice, kit[2], 2, 100);
    render(&voice, signal, kit[2], NULL);
    hits_stem_block(HITS_STEM_MASK, HITS_STEM_DYNAMIC, pcm);
    assert(!memcmp(pcm, expected, sizeof pcm));
    for (unsigned lane = 0; lane < HITS_STEMS; ++lane)
        assert(hits_stem_pad(learned_pads, lane) == keys[lane]);
    hits_stem_block(0, HITS_STEM_EMPTY, NULL); /* Live disconnect. */
    hits_learn.enable(1); /* Reapply without clearing the assignment. */
    hits_stem_block(4, HITS_STEM_DYNAMIC, pcm);
    capture_stem(keys[0], signal, 128);
    capture_stem(keys[2], signal, 128);
    assert(stem_written == 4);
    hits_learn.enable(0);
    hits_learn.enable(1);
    hits_stem_block(4, HITS_STEM_DYNAMIC, pcm);
    for (unsigned i = 0; i < HITS_STEM_FRAMES; ++i)
        assert(pcm[2 * HITS_STEM_FRAMES + i] == 0);
    hits_stem_block(0, HITS_STEM_EMPTY, NULL);
    note_key(&voice, kit[2], 2, 100); /* Learn with no subscribers. */
    assert(hits_stem_pad(learned_pads, 0) == 2);
    assert(hits_stem_pad(learned_pads, 1) == HITS_STEM_NO_PAD);
    hits_learn.enable(0);
    hits_stem_block(1, keys[0], pcm);
    capture_stem(keys[0], signal, 128);
    hits_stem_block(1, keys[0], pcm);
    for (unsigned i = 0; i < HITS_STEM_FRAMES; ++i)
        assert(pcm[i] == signal[(i / 4) * 8]);
    hits_stem_block(0, HITS_STEM_EMPTY, NULL);
    finish_audio_block();
    puts("PASS dynamic HITS: first-block audio, distinct pads, seventh ignored, subscriptions, reset, FLUKE handoff");
}

static unsigned direct_seen_mask;
static struct drum_param_pair direct_seen[HITS_MOD_PADS];
static int direct_model_seen=6;
static int direct_model_query(int slot,int pad,int select){
    assert(slot==2&&pad>=0&&pad<24);(void)select;return direct_model_seen;
}
static const char *direct_model_label(unsigned model,unsigned target){
    static const char *const hat[]={"GAP","DEC","HPF","LPF","MTAL","","",""};
    static const char *const bass[]={"PTCH","DEC","RAMP","HOLD","TICK","NOIS","DIRT","DIST"};
    const char *const *labels=model==6?hat:bass;
    if(target==LENGTH)return labels[1];
    if(target==TIMBRE)return labels[model==6?4:2];
    if(target==COLOR)return labels[model==6?2:5];
    if(target>=TARGET_COUNT&&target<DRUM_TARGET_COUNT)return labels[target-TARGET_COUNT];
    return "";
}
static void direct_mock_publish(int slot,unsigned mask,const struct drum_param_pair *pairs){
    assert(slot==2);direct_seen_mask=mask;
    for(unsigned i=0;i<HITS_MOD_PADS;i++)if(mask&(1u<<i))direct_seen[i]=pairs[i];
}
static void test_machine_targets(void){
    static const struct drum_params_v1 p={DRUM_PARAMS_TAG,direct_model_query,direct_model_label,direct_mock_publish};
    flux_hitsmd=flux_hits;flux_params_found=&p;flux_check_providers();assert(flux_params==&p);
    short params[PARAM_COUNT];memcpy(params,defaults,sizeof params);
    // Verify every new and old code and adjacent target preservation.
    for(unsigned i=0;i<OSC_COUNT;i++)edit_target(params,i,i%DRUM_TARGET_COUNT);
    for(unsigned i=0;i<OSC_COUNT;i++)assert(read_setting(params,i).target==i%DRUM_TARGET_COUNT);
    for(unsigned i=0;i<OSC_COUNT;i++)edit_target(params,i,DRUM_TARGET_COUNT-1-i%DRUM_TARGET_COUNT);
    for(unsigned i=0;i<OSC_COUNT;i++)assert(read_setting(params,i).target==DRUM_TARGET_COUNT-1-i%DRUM_TARGET_COUNT);
    memcpy(params,defaults,sizeof params);
    for(unsigned i=0;i<RATE_COUNT;i++){
        unsigned expected=(unsigned)((4294967296ULL*64000)/(44100*4))/periods[i]<<2;
        assert(lfo_phase_step(i)==expected);
    }
    struct clock_state clock={0};
    struct opus_lfo lfo={.instrument=OPUS_FX_DRUM,.slot=2,.params=params,.state=&clock};
    params[0]=WORD(63,31,SQUARE,LENGTH);edit_target(params,0,TARGET_COUNT+4);
    params[1]=WORD(63,31,SQUARE,LEVEL);edit_target(params,1,TARGET_COUNT+1);
    registered->tick(&lfo);
    assert(direct_seen_mask==1&&direct_seen[0].target[0]==TARGET_COUNT+4&&direct_seen[0].target[1]==TARGET_COUNT+1);
    assert(direct_seen[0].value[0]==32767&&direct_seen[0].value[1]==32767);
    end_block();params[0]=defaults[0];params[1]=defaults[1];registered->tick(&lfo);assert(!direct_seen_mask);
    /* Actual UI labels and selection skip the blank CH slots; B2 exposes DIST. */
    visible=(struct opus_page){.kind=OPUS_PAGE_LFO,.t=4,.where=OPUS_FX_DRUM,.module=registered,.on=1,.slot=2,.par=params,.n=PARAM_COUNT};
    fluke_state=0;current_drum_pad=0;active_lfo[2]=0;shifted=fn_held=0;
    edit_target(params,0,TARGET_COUNT+4);
    registered->page();assert(!strcmp(text_slots[16],"mtal")&&!strcmp(text_slots[4],"mtal"));
    void *screen=svg_nodes;registered->screen_init(&screen);registered->screen_draw(&screen,0);
    assert(!strcmp(native_target[0],"mtal")&&!strcmp(native_target[2],"mtal"));
    assert(registered->page_turn(&visible,3,1));assert(read_setting(params,0).target==TARGET_COUNT+4);
    for(unsigned m=6;m<=12;m+=6)for(unsigned t=0;t<DRUM_TARGET_COUNT;++t){
        char label[16];flux_target_text(label,t,(int)m,0);
        for(const char *q=label;*q;++q)assert(*q<'A'||*q>'Z');
    }
    direct_model_seen=12;
    registered->page();assert(!strcmp(text_slots[16],"tick"));
    assert(registered->page_turn(&visible,3,3));assert(read_setting(params,0).target==TARGET_COUNT+7);
    registered->page();assert(!strcmp(text_slots[16],"dist"));
    direct_model_seen=6;registered->page();assert(!strcmp(text_slots[16],"n/a"));
    flux_hitsmd=0;flux_params_found=0;flux_check_providers();assert(!flux_params);
    end_block();registered->tick(&lfo); /* new direct codes are inert with legacy HITS */
    puts("PASS FLUX 60-word legacy/direct target packing, sparse LFO publication, phase steps, dynamic CH/B2 labels and target range");
}
int main(void)
{
    struct opl_self self = {0};
    art_error = 1;
    assert(hits_mod_init(&self) == -1 && !registered);
    art_error = 0;
    assert(hits_mod_init(&self) == 0);
    static const struct drum_provider_v1 mock_provider={DRUM_PROVIDER_TAG,{hits_kick_peak,test_hits_is_selected,hits_fluke_hold_state,hits_fluke_hold_key,hits_connect_fluke},hits_mod_publish_v2,hits_mod_keyboard,hits_edit_key};
    flux_hits=&mock_provider;flux_check_providers();
    assert(registered->nparams == 60 && !registered->trigger);
    short params[PARAM_COUNT];
    memcpy(params, registered->defaults, sizeof params);
    test_waveforms();
    test_pad_decimate();
    test_link_stems();
    test_dynamic_stems();
    test_transport(params);
    test_relative_modulation();
    test_extended_targets(params);
    test_direct_hits_selection(params);
    static struct hits_fluke_link link = {
        .keys = fluke_drum_keys, .edit = fluke_hits_select_pad,
        .root = fluke_drum_root, .hold = fluke_hits_hold, .cut = fluke_hits_cut
    };
    struct opus_page hits_page = {.module = &engine, .inst = &link};
    struct opus_page flux_page = {.module = registered, .inst = &link};
    assert(engine.page_key(&hits_page, HITS_FLUKE_CONNECT_KEY, 0) && fluke_link == &link);
    fluke_link = 0;
    assert(registered->page_key(&flux_page, HITS_FLUKE_CONNECT_KEY, 0) && fluke_link == &link);
    assert(engine.page_key(&hits_page, HITS_FLUKE_CONNECT_KEY, 0));
    test_page(params);
    test_musical_rate();
    test_companion_activity(params);
    test_edit_pad_retarget();
    test_grip_connection();
    test_machine_targets();
    puts("PASS waveform, per-pad HITS audio, silent phase, bypass, slot isolation, controls and display state");
    return 0;
}
