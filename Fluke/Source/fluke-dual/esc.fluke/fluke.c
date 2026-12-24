/* Fluke global-key variation. Original OP-1 firmware #246 / Opus 2.8+. */
#include "opus_plugin.h"
#include "op1fw.h"
#include "core.h"
#include "../../shared/fluke_transport.h"
#include "../../grip-release/Hits/encoder_speed.h"
static struct encoder_speed fluke_speed;
static void fluke_expire(void) { fluke_speed.burst = 0; }

static struct opl_self *encoder_plugin;
#include "drum.h"
#include "art.h"
#include "../../grip-release/Hits/fluke_link.h"
static Pattern banks[2];
static Pattern *current_pattern=&banks[0],*previous_pattern=&banks[1];
#define pattern (*current_pattern)
static int turn_acc[8];
static Player run;
static struct {int active,monitor,rate;volatile int countdown,early_pitch;volatile unsigned cursor;unsigned keys;} melody_record;
static unsigned record_phase,record_mbpm=120000;
static volatile unsigned click_request;
static int recording(int m){return m==0?melody_record.active:drum_record_active();}
static void melody_record_end(void){melody_record.active=0;melody_record.countdown=0;melody_record.keys=0;melody_record.monitor=-1;melody_record.early_pitch=-1;}

static unsigned key_gestures;
static char art_path[256];
static unsigned texts[34][41],countin_text[41],rec_texts[11][41];
static unsigned char rec_colors[11][4];
static int text_ready;
static int draw_mono,draw_recording,draw_global_key=-1;
static int drum_keyboard_transpose=1;
static volatile unsigned hits_overlay_on;
static volatile unsigned drum_fx_on;
static struct opus_sequencer seq;
/* Opus choices: Play & Rec, Rec (default), Off. */
static int autostart=1,tape_playing;
static int link_follow,link_hold_mode=-1,link_block_mode=-1;
static int link_step_owner=-1;
static unsigned char mono_colors[16][4];
static void *color_art,*mono_art,*popup,*countin_box;
static void *header_dividers[2];
static void *keyboard_beds[2],*keyboard_dots[2][12];
static void snapshot_tick(void);
static void drum_snapshot_tick(void);
static int player_owner(void *p);
static void *get_player(int m);
static uint32_t entropy(void);
static void connect_visible_hits(void);
static const int identity[9]={1024,0,0,0,1024,0,0,0,1024};
static void *note_nodes[16],*active_nodes[16],*rest_nodes[16];
static void *rec_note_art,*rec_note_nodes[16];
static void *mono_notes[16],*mono_active[16],*mono_rests[16],*melody_lines[2][16];
static unsigned char rgba[5][4]={{105,142,255,255},{0,237,149,255},{205,205,255,255},{255,66,63,255},{150,150,150,255}};
static const unsigned char hold_dim[4]={102,26,25,255};
static const unsigned char page_color[4]={111,113,115,255};
static const unsigned char root_color[4]={255,240,207,255};
static const unsigned char soft_blue[4]={155,174,224,255};
static const unsigned char key_selected_green[4]={8,204,131,255};
static const unsigned char soft_green[4]={138,203,177,255};
static const unsigned char caption_white[4]={255,255,255,255};
static void note_on(int pitch, int velocity)
{
 int event[4] = {pitch, velocity, 1, 0};
 int mode = link_step_owner < 0 ? opus_seq_mode() : link_step_owner;
 fw_vc_note_on(event, mode == 1 ? drum_run.transpose : 0);
}
static void note_off(int pitch){int ev[4]={pitch,0,1,0};fw_vc_note_off(ev);}
static int mode_ok(int mode){return mode==0||mode==1;}
static int active_mode(void){int m=opus_seq_mode();return m<0?opus_instrument_now():m;}
static int noop(void *p){(void)p;return 0;}
#include "host_sync.h"
static void halt(void *p)
{
 int owner=player_owner(p);
 if(!mode_ok(owner))return;
 host_sync.pending[owner]=host_sync.auto_hold[owner]=0;
 if(owner==1){drum_stop();drum_run.latch=0;}
 else {melody_record_end();stop(&run);run.latch=0;}
 click_request=0;
}
static int hits_cut_held;
static int drum_edit_exit_key_held,drum_rec_key_held;
#define LOCK_PRESS_MS 500u
#define LOCK_CYCLES_PER_MS 400000u
#define LOCK_PRESS_CYCLES (LOCK_PRESS_MS*LOCK_CYCLES_PER_MS)
/* armed: 0 idle, 1 pending, 2 long action consumed until release. */
static struct {int armed,mode,pad;unsigned start;} blue_press;
static void blue_cancel(void){blue_press.armed=0;}
static int blue_target(int m){return m==1&&drum_run.edit>=0&&drum_run.edit<drums.count?drums.keys[drum_run.edit]:-1;}
static int blue_context(int m){return !recording(m)&&!(fw_shift_held()&&(m==0||drum_run.edit>=0));}
/* Only the main thread compares its own cycle timestamps. The block thread
 * publishes progress, not a timestamp that might race the main pass. */
static volatile unsigned record_heartbeat;
static volatile unsigned record_watch_reset;
static unsigned record_watch_seen,record_watch_generation,record_watch_cycles;
#ifdef FLUKE_HOST
static unsigned drum_record_test_cycles;
#endif
static int record_page(int owner){
 struct opus_page page;
 return host_sync.selected[owner]&&opus_page_now(&page)&&page.kind==OPUS_PAGE_SEQ&&page.where==owner&&page.module==&seq;
}
static int drum_record_page(void){return record_page(1);}
static unsigned record_cycles(void){
#ifdef FLUKE_HOST
 return drum_record_test_cycles;
#else
 unsigned cycles;__asm__ volatile ("%0 = CYCLES;" : "=d"(cycles));return cycles;
#endif
}
static void record_toggle(int owner);
static int companion_edit_pad = -1;
static volatile int hits_linked, hitsmd_linked, hits_engine_linked, flux_linked, grip_linked;

static void leave_drum_edit(void)
{
    blue_cancel();
    if(drum_record_active())halt(get_player(1));
    companion_edit_pad = -1;
    if (drum_run.edit >= 0 && drum_run.edit < drums.count)
        drum_pick(drums.keys[drum_run.edit], 0);
}

static void fluke_hits_select_pad(int pad)
{
    if ((unsigned)pad >= 24) {
        /* Keep lane Edit until the normal FLUKE key path handles the press. */
        companion_edit_pad = -1;
        return;
    }
    if (hits_cut_held || drum_run.cut_held)
        return;
    if(drum_record_active())halt(get_player(1));
    opus_drum_select_key(pad);
    if (host_sync.selected[1] && (drum_run.edit < 0 || drums.keys[drum_run.edit] != pad))
        drum_pick(pad, entropy());
    if (host_sync.selected[1] && drum_run.edit >= 0 && drums.keys[drum_run.edit] == pad) {
        companion_edit_pad = -1;
    } else {
        leave_drum_edit();
        companion_edit_pad = pad;
    }
}

static void drum_cut(int *held, int pressed)
{
    if (pressed && !*held && !fw_shift_held() && drum_run.edit < 0)
        drum_run.jump_pending = 1;
    *held = !!pressed;
}

static int fluke_hits_cut(int pressed)
{
    if (!host_sync.selected[1]) {
        hits_cut_held = 0;
        return 0;
    }
    drum_cut(&hits_cut_held, pressed);
    return 1;
}

static int named_module(const char *name, const char *wanted);

enum companion_page { COMPANION_NONE, COMPANION_HITS, COMPANION_FLUX, COMPANION_HITSMD };

static enum companion_page drum_companion(const struct opus_page *page)
{
    if (page->where != 1 || !page->module)
        return COMPANION_NONE;
    if (page->kind == OPUS_PAGE_DRUM && page->t == 1) {
        const struct opus_engine *engine = page->module;
        if (named_module(engine->name, "hits"))
            return COMPANION_HITS;
        if (named_module(engine->name, "hitsmd"))
            return COMPANION_HITSMD;
    }
    if (page->kind == OPUS_PAGE_LFO && page->t == 4) {
        const struct opus_lfo_type *lfo = page->module;
        if (named_module(lfo->name, "flux"))
            return COMPANION_FLUX;
    }
    return COMPANION_NONE;
}

static int companion_connected(enum companion_page page){
    if(page==COMPANION_HITSMD)return hitsmd_linked;
    if(page==COMPANION_HITS)return hits_linked&&hits_engine_linked;
    if(page==COMPANION_FLUX)return hits_linked&&flux_linked;
    return 0;
}

static void melody_capture_pitch(int pitch,int tick){
 int first=1;for(int i=0;i<16;i++)if(pattern.recorded_pitch[i]<=127)first=0;
 if(first){pattern.p[ROOT]=pitch%12;pattern.p[REGISTER]=bounded(pitch/12-1,lo[REGISTER],hi[REGISTER]);}
 int period=melody_period(&pattern),i=visible_note(&pattern,(tick/period)%pattern.p[LENGTH]);
 pattern.sub_pitch[i][(tick%period)/CAPTURE_UNIT]=(unsigned char)(pitch+1);
 for(int j=0;j<period/CAPTURE_UNIT;j++)if(pattern.sub_pitch[i][j]){pattern.recorded_pitch[i]=pattern.sub_pitch[i][j]-1;break;}
}
static int down(void *p,int key,int shift){
 blue_cancel();
 int owner=player_owner(p);if(!mode_ok(owner)||key<0||key>23)return 0;
 if(owner==1){
  unsigned bit=1u<<key;if((drum_run.gestures|(unsigned)drum_run.held|drum_record.keys)&bit)return 1;
  if(drum_record_active()){
   if(drum_record_page()){drum_record_press(key);return 1;}
   halt(p);
  }
  int shifted = shift || fw_shift_held();
  int edited_key = drum_run.edit >= 0 && drum_run.edit < drums.count &&
                   drums.keys[drum_run.edit] == key;
  if (hits_cut_held || drum_run.cut_held) {
   drum_run.gestures |= bit;
   if (edited_key) drum_remove(key);
   return 1;
  }
  struct opus_page page;
  enum companion_page companion = opus_page_now(&page) ? drum_companion(&page) : COMPANION_NONE;
  if (shifted) {
   /* The companion key callback already selected the pad. The stock drum
    * handler still receives it, while the FLUKE pattern keeps its lanes. */
   if (companion != COMPANION_NONE && companion_connected(companion))
    return 0;
   if (!edited_key)
    drum_pick(key, entropy());
   if (drum_run.edit >= 0 && drums.keys[drum_run.edit] == key) {
    companion_edit_pad = -1;
    opus_drum_select_key(key);
   }
   if (drum_run.latch && companion == COMPANION_NONE) {
    drum_run.gestures |= bit;
    return 1;
   }
   return 0;
  }
  int leaving_edit = drum_run.edit >= 0 && drum_run.edit < drums.count;
  companion_edit_pad = -1;
  if (leaving_edit)
   leave_drum_edit();
  if(!leaving_edit&&drum_run.edit<0&&!drum_keyboard_transpose&&companion!=COMPANION_HITS&&companion!=COMPANION_HITSMD)return 0;
  if(drum_run.edit<0){int ev[4];fw_make_midinote(ev,key,100);drum_run.transpose=ev[0]-60;}
  drum_run.held|=(int)bit;if(!drum_run.running)host_sync_start(1);return 1;
 }
 unsigned bit=1u<<key;
 if((key_gestures|(unsigned)run.held)&bit)return 1;
 int ev[4];fw_make_midinote(ev,key,100);
 if(melody_record.active){
  if(!record_page(0)){halt(p);return 1;}
  if(melody_record.keys&bit)return 1;
  melody_record.keys|=bit;
  int pitch=bounded(ev[0],0,127),tonic=global_key_tonic();
  if(tonic>=0)pitch=take_quantize(pitch,tonic,pattern.p[SCALE]);
  int count=melody_record.countdown;
  if(count){
   if(count<=CAPTURE_EARLY_TICKS)melody_record.early_pitch=pitch;
   return 1;
  }
  int period=melody_period(&pattern),pos=(int)melody_record.cursor,target=capture_quantized(pos,rate_ticks[pattern.p[RATE]],period*pattern.p[LENGTH]);
  melody_capture_pitch(pitch,target);
  if(target<pos)melody_record.monitor=pitch;
  return 1;
 }
 int root=bounded(ev[0],0,127)%12;
 if(global_key_enabled&&(shift||fw_shift_held())){
  key_gestures|=bit;
  global_key=global_key==root?-1:root;
  return 1;
 }
 if(pattern.take){run.held|=(int)bit;if(!run.running)host_sync_start(0);return 1;}
 /* Out-of-key notes sustain playback but do not select a new root. */
 if(global_key_active()&&!global_note_allowed(&pattern,root)){
  run.held|=(int)bit;
  if(!run.running)start(&run);
  return 1;
 }
 int octave=bounded(ev[0]/12-1,lo[REGISTER],hi[REGISTER]);
 pattern.p[ROOT]=root;pattern.p[REGISTER]=octave;
 run.transpose=0;run.held|=1<<key;
 if(!run.running)start(&run);
 return 1;
}
static void up(void *p,int key){
 if(key<0||key>23)return;
 int owner=player_owner(p);
 if(!mode_ok(owner))return;
 if(owner==1){unsigned bit=1u<<key;if(drum_record.keys&bit){drum_record.keys&=~bit;return;}if(drum_run.gestures&bit){drum_run.gestures&=~bit;return;}if(!((unsigned)drum_run.held&bit))return;drum_run.held&=~(int)bit;if(!drum_run.held&&!drum_run.latch)drum_stop();return;}
 unsigned bit=1u<<key;
 if(melody_record.keys&bit){melody_record.keys&=~bit;return;}
 if(key_gestures&bit){key_gestures&=~bit;return;}
 if(!((unsigned)run.held&bit))return;
 run.held&=~(int)bit;if(!run.held&&!run.latch)stop(&run);
}
static void run_step(int owner)
{
 if(owner==0){snapshot_tick();advance(&run,&pattern);}else {drum_snapshot_tick();drum_tick();}
}
static void tick(void *p,int pos){
 int owner=player_owner(p);if(!mode_ok(owner))return;
 host_sync_clock(pos);
 if(recording(owner))return;
 int running=owner==0?run.running:drum_run.running;
 if(!running){host_sync.pending[owner]=0;if(owner==0)snapshot_tick();else drum_snapshot_tick();return;}
 /* Also cover automatically started held Drum lanes/New. */
 if(!host_sync.pending[owner] &&
    (owner==0?(run.latch&&run.current<0):(drum_run.latch&&drum_run.ticks==0)))
  host_sync.pending[owner]=WAIT_GRID;
 if(!host_sync_ready(owner))return;
 run_step(owner);
}
/* The native player can be stopped/restarted by its transport independently
 * of the private capture clock. Do not lose an armed manual take merely
 * because the native grid stops while the same sequencer remains open.
 * Actual Stop, page/owner change and Link Stop still use halt(). A real
 * external MIDI-clock stop is also respected; a tape-only stop is not
 * allowed to terminate an independent manual take. */
static void native_stop(void *p){
 int owner=player_owner(p);
 if(mode_ok(owner)&&recording(owner)&&record_page(owner)){
  struct opus_tempo t={.size=sizeof t};opus_tempo(&t);
  if(!t.external)return;
 }
 halt(p);
}
static const struct opus_os_vfn vtable[8]={{0,0,0},{0,0,noop},{0,0,down},{0,0,up},{0,0,halt},{0,0,tick},{0,0,noop},{0,0,native_stop}};
static struct {const struct opus_os_vfn *vt;unsigned pad[7];} players[2]={{vtable,{0}},{vtable,{0}}};
#ifndef FLUKE_HOST
_Static_assert(sizeof(struct opus_os_vfn)==8,"OS function entry");
_Static_assert(sizeof players[0]==32,"OS player object");
#endif
static int player_owner(void *p){if(p==&players[0])return 0;if(p==&players[1])return 1;return active_mode();}
static void *get_player(int m){return m>=0&&m<2?&players[m]:0;}
static uint32_t entropy(void){
 unsigned cycles;
#ifdef FLUKE_HOST
 static unsigned counter;cycles=++counter*7919u;
#else
 __asm__ volatile ("%0 = CYCLES;" : "=d"(cycles));
#endif
 struct opus_clock c;opus_clock(&c);
 return cycles^(unsigned)c.year*3661u^(unsigned)c.month*2678400u^
  (unsigned)c.day*86400u^(unsigned)c.hour*3600u^(unsigned)c.minute*60u^c.second;
}
static void fresh_pattern(void){
 if(pattern.reserved[1])return;
 *previous_pattern=pattern;
 uint32_t s=pattern.seed^entropy();previous_pattern->seed=random_word(&s);
 if(previous_pattern->seed==pattern.seed)previous_pattern->seed++;
 previous_pattern->take=previous_pattern->take_none=previous_pattern->reserved[0]=0;
 rotate_visible(previous_pattern,-previous_pattern->p[OFFSET]);
 generate(previous_pattern);
 Pattern *old=current_pattern;current_pattern=previous_pattern;previous_pattern=old;
}
#include "snapshot.h"
#include "drum_snapshot.h"
/* Independent 96 PPQN capture clock: 64 frames at 44100 Hz.
 * 96*64/(60000*44100) reduces to 128/55125000 per milli-BPM.
 * Tape position/reset and tape-derived step are deliberately not used. */
#define RECORD_CLOCK_DENOM 55125000u
static void melody_record_begin(void){
 int locked=pattern.reserved[1],was_take=pattern.take;
 if(!(locked&&melody_sub_take(&pattern))){
  unsigned char saved[16];for(int i=0;i<16;i++)saved[i]=255;
  if(locked){
   if(was_take)for(int i=0;i<16;i++)saved[i]=pattern.recorded_pitch[i];
   else for(int i=0;i<pattern.p[LENGTH];i++){Step st=get_step(&pattern,i,run.transpose);if(st.velocity)saved[visible_note(&pattern,i)]=(unsigned char)st.pitch;}
  }
  pattern.take=1;
  if(!(locked&&was_take))pattern.take_none=!global_key_active();
  pattern.reserved[0]=melody_record.rate+1;
  for(int i=0;i<16;i++){pattern.recorded_pitch[i]=saved[i];for(int j=0;j<CAPTURE_SLOTS;j++)pattern.sub_pitch[i][j]=0;
   if(saved[i]<=127)pattern.sub_pitch[i][0]=saved[i]+1;
  }
 }
 start(&run);run.latch=1;run.transpose=0;
 melody_record.cursor=(unsigned)0;melody_record.monitor=-1;
 /* Commit the buffered pickup before opening the initialized take to
  * on-grid input; in LOCK mode it may replace the old downbeat. */
 int early=melody_record.early_pitch;melody_record.early_pitch=-1;
 if(early>=0)melody_capture_pitch(early,0);
 melody_record.countdown=0;
}
static int record_countdown(int owner){return owner==0?melody_record.countdown:drum_record.countdown;}
static void record_tick(void){
 int owner=melody_record.active?0:drum_record_active()?1:-1;
 if(owner<0)return;
 volatile int *count=owner==0?&melody_record.countdown:&drum_record.countdown;
 if(*count){
  if(*count>1){
   --*count;
   if(*count%96==0)click_request=1;
   return;
  }
  if(owner==0)melody_record_begin();else {drum_start();drum_record_begin();}
  host_sync.pending[owner]=0;
 }
 int old=link_step_owner;link_step_owner=owner;
 if(owner==1)run_step(1);
 else {
  for(int i=0;i<4;i++)if(run.notes[i].left>0&&!--run.notes[i].left)emit_off(run.notes[i].note);
  int period=melody_period(&pattern),pos=(int)melody_record.cursor;
  /* A pickup published during the count-in transition is still eligible. */
  int early=melody_record.early_pitch;
  if(early>=0){
   melody_record.early_pitch=-1;
   melody_capture_pitch(early,0);if(pos)melody_record.monitor=early;
  }
  if(pos%period==0)run.current=pos/period;
  if(pos%CAPTURE_UNIT==0)sound_note(&run,melody_sub_step(&pattern,pos/period,pos%period),period/2);
  if(melody_record.monitor>=0){sound_note(&run,take_pitch(&pattern,melody_record.monitor),period/2);melody_record.monitor=-1;}
  int next=(pos+1)%(period*pattern.p[LENGTH]);
  melody_record.cursor=(unsigned)next;
  run.elapsed=next%period;
  run.next_step=(pos/period+1)%pattern.p[LENGTH];
  run.last_length=pattern.p[LENGTH];run.last_direction=0;
 }
 link_step_owner=old;
}
static void record_block(void){
 if(!melody_record.active&&!drum_record_active())return;
 record_heartbeat++;
 struct opus_tempo t={.size=sizeof t};opus_tempo(&t);
 if(t.mbpm>=10000&&t.mbpm<=400000)record_mbpm=t.mbpm;
 record_phase+=record_mbpm*128u;
 if(record_phase>=RECORD_CLOCK_DENOM){record_phase-=RECORD_CLOCK_DENOM;record_tick();}
}
/* Short fixed-point click mixed after master; does not change stock settings. */
static void record_click(short *l,short *r){
 static unsigned remaining,phase,increment;
 unsigned kind=click_request;
 if(kind){click_request=0;remaining=512;phase=0;increment=kind==2?1486:1115;}
 if(!melody_record.active&&!drum_record_active()){remaining=0;return;}
 if(!remaining)return;
 for(int i=0;i<64&&remaining;i++,remaining--){
  int amp=(int)remaining*8;
  int sample=(phase&32768u)?-amp:amp;phase+=increment;
  l[i]=(short)bounded(l[i]+sample,-32768,32767);r[i]=(short)bounded(r[i]+sample,-32768,32767);
 }
}
/* A finished take retains the player, note-off timers and current step.
 * Adopt the configured traversal from the current physical step. */
static int record_next_phase(int current,int length,int direction){
 if(current<0)return 0;
 int n=traversal_length(length,direction);
 for(int phase=0;phase<n;phase++)if(traversal_step(phase,length,direction)==current)return (phase+1)%n;
 return 0;
}
static void record_finish(int owner){
 if(record_countdown(owner)){halt(&players[owner]);return;} /* cancel before the take begins */
 click_request=0;host_sync.pending[owner]=host_sync.auto_hold[owner]=0;
 if(owner==0){
  int period=melody_period(&pattern);run.elapsed=(int)melody_record.cursor%period;run.take_delay=0;
  key_gestures|=melody_record.keys;
  melody_record_end();
  run.last_length=pattern.p[LENGTH];run.last_direction=pattern.p[DIRECTION];
  run.next_step=record_next_phase(run.current,run.last_length,run.last_direction);
  run.latch=1;
 }else{
  int lane=drum_record.lane;
  DrumLane *b=&drums.lanes[lane];DrumVoice *v=&drum_run.voices[lane];
  int period=drum_period(b);v->elapsed=(int)drum_record.cursor%period;v->take_delay=0;
  v->last_length=b->p[DS_LENGTH];v->last_direction=b->p[DS_DIRECTION];
  v->next=record_next_phase(v->current,v->last_length,v->last_direction);
  if(v->current>=0)v->last_hit=drum_base_hit(b,v->current);
  drum_record_end();drum_run.latch=1;
 }
}
static void record_toggle(int owner){
 blue_cancel();
 if(recording(owner)){record_finish(owner);return;}
 if(recording(1-owner))halt(&players[1-owner]);
 click_request=0;
 record_phase=RECORD_CLOCK_DENOM-record_mbpm*128u;
 record_watch_reset++;host_sync.auto_hold[owner]=host_sync.pending[owner]=0;
 if(owner==0){
  if(recall_pending)snapshot_apply();
  melody_record.rate=pattern.p[RATE];melody_record.active=1;melody_record.cursor=(unsigned)0;melody_record.monitor=-1;melody_record.early_pitch=-1;melody_record.keys=0;
  if(run.running)melody_record_begin();else melody_record.countdown=DRUM_COUNT_IN;
 }else{
  if(drum_recall_pending)drum_snapshot_apply();
  if(drum_run.edit<0||drum_run.edit>=drums.count)return;
  drum_record.lane=drum_run.edit;drum_record.rate=drums.lanes[drum_record.lane].p[DS_RATE];drum_record.early_hit=0;
  if(drum_run.running)drum_record_begin();else drum_record.countdown=DRUM_COUNT_IN;
 }
 if(record_countdown(owner)){record_phase=0;click_request=2;}
}
static void tape_autostart(void){
 struct opus_tempo t={.size=sizeof t};opus_tempo(&t);
 int previous=tape_playing;tape_playing=t.playing;
 if(previous!=tape_playing&&!tape_playing){
  for(int m=0;m<2;m++)if(host_sync.auto_hold[m]){
   host_sync.auto_hold[m]=host_sync.pending[m]=0;
   if(m==0){stop(&run);run.latch=0;}else {drum_stop();drum_run.latch=0;}
  }
 }
 if(previous==tape_playing||autostart==2||!tape_playing)return;
 if(autostart==1&&tape_playing!=1)return;
 int m=active_mode();if(!mode_ok(m)||!host_sync.selected[m]||recording(m))return;
 if(m==0){if(!run.latch)host_sync.auto_hold[0]=1;run.latch=1;if(!run.running)host_sync_start(0);}
 else {if(!drum_run.latch)host_sync.auto_hold[1]=1;drum_run.latch=1;if(!drum_run.running&&drums.count)host_sync_start(1);}
}
enum link_start_mode { LINK_JOIN, LINK_RESTART_ON_TICK, LINK_START_IN_BLOCK };

static void fluke_link_set_playing(unsigned playing, int mode, enum link_start_mode start_mode)
{
 if (!playing) {
  int previous_owner = link_hold_mode;
  link_hold_mode = link_block_mode = -1;
  if (mode_ok(previous_owner))
   halt(&players[previous_owner]);
  return;
 }

 if (!link_follow || !mode_ok(mode) || !host_sync.selected[mode] ||
     (mode == 1 && !drums.count))
  return;

 int running = mode == 0 ? run.running : drum_run.running;
 link_hold_mode = mode;
 host_sync.auto_hold[mode] = 0;
 if (mode == 0)
  run.latch = 1;
 else
  drum_run.latch = 1;
 if(recording(mode))return;
 if (!running || start_mode == LINK_RESTART_ON_TICK)
  host_sync_start(mode);

 if (start_mode == LINK_RESTART_ON_TICK)
  host_sync.pending[mode] = LINK_ORIGIN;
 if (start_mode != LINK_START_IN_BLOCK)
  return;

 // Preserve the phase of a running player. The native MIDI Start owns Tape.
 link_block_mode = mode;
 if (running)
  return;
 host_sync.pending[mode] = 0;
 link_step_owner = mode;
 run_step(mode);
 link_step_owner = -1;
}
static void fluke_link_playing(unsigned playing)
{
 fluke_link_set_playing(playing, active_mode(), LINK_JOIN);
}
static const struct fluke_transport_v1 fluke_transport __attribute__((used)) = {
 .tag = FLUKE_TRANSPORT_TAG, .set_playing = fluke_link_playing
};
static void fluke_link_clock_transport(unsigned flags)
{
 fluke_link_set_playing(flags & FLUKE_LINK_PLAYING, active_mode(),
                       flags & FLUKE_LINK_REMOTE_START ? LINK_RESTART_ON_TICK : LINK_JOIN);
}
static const struct fluke_transport_v2 fluke_clock_transport __attribute__((used)) = {
 .tag = FLUKE_CLOCK_TRANSPORT_TAG, .set_transport = fluke_link_clock_transport
};
static void fluke_link_block_transport(unsigned flags)
{
 if (flags & FLUKE_LINK_REMOTE_START)
  fluke_link_set_playing(1, opus_instrument_now(), LINK_START_IN_BLOCK);
 else
  fluke_link_playing(flags & FLUKE_LINK_PLAYING);
}
static const struct fluke_transport_v3 fluke_block_transport __attribute__((used)) = {
 .tag = FLUKE_BLOCK_TRANSPORT_TAG, .set_transport = fluke_link_block_transport
};
static int record_watch_expired(void){
 unsigned generation=record_watch_reset,beat=record_heartbeat,now=record_cycles();
 if(record_watch_generation!=generation||record_watch_seen!=beat){
  record_watch_generation=generation;record_watch_seen=beat;record_watch_cycles=now;return 0;
 }
 /* Recheck the heartbeat before declaring a stall. Cycle differences are
  * taken on this same thread and subtraction tolerates one counter wrap. */
 return (int32_t)(now-record_watch_cycles)>800000000&&
        beat==record_heartbeat&&generation==record_watch_reset;
}
static void fluke_main(void){
 if(blue_press.armed&&(!record_page(blue_press.mode)||!blue_context(blue_press.mode)||blue_target(blue_press.mode)!=blue_press.pad))blue_cancel();
 for(int m=0;m<2;m++)if(recording(m)&&(!record_page(m)||record_watch_expired()))halt(&players[m]);
 connect_visible_hits();tape_autostart();snapshot_main();drum_snapshot_main();
}
static void chosen(int m,int on){
 blue_cancel();
 if(link_hold_mode==m)link_hold_mode=-1;
 if(link_block_mode==m)link_block_mode=-1;
 if(mode_ok(m)){host_sync.selected[m]=!!on;host_sync.pending[m]=host_sync.auto_hold[m]=0;}
 if(m==1){
  int pad=companion_edit_pad;
  if((hits_linked||hitsmd_linked)&&pad<0&&drum_run.edit>=0&&drum_run.edit<drums.count)
   pad=drums.keys[drum_run.edit];
  if(!on)leave_drum_edit();
  companion_edit_pad=(hits_linked||hitsmd_linked)?pad:-1;
  drum_fx_on=!!on;
  hits_cut_held=0;
  drum_stop();drum_run.latch=0;drum_recall_pending=0;
  if(on){
   drum_init(entropy());drum_notice=0;drum_notice_frames=0;
   if((hits_linked||hitsmd_linked)&&pad>=0)fluke_hits_select_pad(pad);
  }
  return;
 }
 if(m!=0)return;
 melody_record_end();stop(&run);run.latch=0;recall_pending=0;
 if(on){
  run.latch=0;run.transpose=0;global_key=-1;key_gestures=0;
  for(int i=0;i<8;i++)turn_acc[i]=0;
  initialise(&pattern,entropy());snapshot_notice=0;snapshot_notice_frames=0;
 }
}
static void midi_start(int m){
 if(!mode_ok(m)||link_block_mode==m||recording(m))return;
 host_sync.reset=1;
 if(host_sync.pending[m]!=LINK_ORIGIN &&
    ((m==0&&(run.running||run.latch))||(m==1&&(drum_run.running||drum_run.latch))))
  host_sync_start(m);
}
/* Observe transport without consuming its stock action, including off-page Play.
 * Remember Hold before the OS can call its stop callback during transport work. */
static int transport_before(int code,int pressed){
 if(code==0x21){
  if(drum_rec_key_held){if(!pressed)drum_rec_key_held=0;return 1;}
  if(pressed&&!fw_shift_held()&&!opus_fn_held()){
   int m=active_mode();
   if(mode_ok(m)&&record_page(m)&&(m==0||(drum_run.edit>=0&&drum_run.edit<drums.count))){drum_rec_key_held=1;record_toggle(m);return 1;}
  }
 }
 if(pressed&&code==0x23)for(int m=0;m<2;m++)if(recording(m))halt(&players[m]);
 if(pressed)connect_visible_hits();
 if(code==0x15&&!pressed&&drum_edit_exit_key_held){
  drum_edit_exit_key_held=0;
  return 1;
 }
 if(code==0x15&&pressed&&opus_instrument_now()==1&&(host_sync.selected[1]||companion_edit_pad>=0)){
  if(drum_edit_exit_key_held)return 1;
  if(fw_shift_held()){
   if(drum_run.edit<0&&companion_edit_pad<0)return 0;
   leave_drum_edit();
   drum_edit_exit_key_held=1;
   return 1;
  }
  struct opus_page page;
  int visible=opus_page_now(&page)&&page.kind==OPUS_PAGE_SEQ&&page.where==1&&page.module==&seq;
  drum_fx_on=visible?!drum_fx_on:1;
  if(!drum_fx_on)leave_drum_edit();
 }
 if(code==0x0c&&!pressed)hits_cut_held=0;
 if(pressed&&code==0x22){for(int i=0;i<2;i++)if(recording(i))halt(&players[i]);int m=active_mode();host_sync.play_mode=mode_ok(m)&&host_sync.selected[m]?m:-1;host_sync.play_hold=host_sync.play_mode>=0&&(m==0?run.latch:drum_run.latch)?m:-1;host_sync.play_auto=host_sync.play_hold>=0?host_sync.auto_hold[m]:0;}
 return 0;
}
/* The OS handles the arrows before notifying Fluke. Shifted arrows
 * belong to other controls and do not transpose the running sequence. */
static void transpose_running_octave(int direction)
{
 int mode=opus_instrument_now();
 if(!mode_ok(mode)||!host_sync.selected[mode])return;
 if(mode==1&&drum_run.edit>=0)leave_drum_edit();
 if(mode==0&&run.running){
  int old_register=pattern.p[REGISTER];
  int new_register=old_register+direction;
  int root=12*(new_register+1)+pattern.p[ROOT];
  if(new_register<lo[REGISTER]||new_register>hi[REGISTER]||root>127)return;
  pattern.p[REGISTER]=new_register;
  if(run.delay>0)run.pending.pitch+=12*direction;
 }else if(mode==1&&drum_run.running){
  int transpose=drum_run.transpose+12*direction;
  if(transpose>=-60&&transpose<=67)drum_run.transpose=transpose;
 }
}

static void transport_after(int code,int pressed){
 tape_autostart();
 if(pressed&&(code==0x24||code==0x25)&&!fw_shift_held())
  transpose_running_octave(code==0x24?-1:1);
 if(!pressed||code!=0x22)return;
 int m=host_sync.play_mode,held=host_sync.play_hold,automatic=host_sync.play_auto;host_sync.play_mode=host_sync.play_hold=-1;host_sync.play_auto=0;
 if(!mode_ok(m)||!host_sync.selected[m])return;
 host_sync.reset=1;
 if(held!=m)return;
 if(automatic&&!tape_playing)return;
 host_sync.auto_hold[m]=automatic;
 if(m==0)run.latch=1;else drum_run.latch=1;
 host_sync_start(m);
}
static void toggle_drum_hold(void)
{
    if(drum_record_active()){record_finish(1);return;}
    host_sync.auto_hold[1] = 0;
    drum_run.latch = !drum_run.latch;
    if (drum_run.latch)
        host_sync_start(1);
    else if (!drum_run.held) {
        drum_stop();
        host_sync.pending[1] = 0;
    }
}

static int fluke_hits_hold(int pressed)
{
    if (!host_sync.selected[1])
        return 0;
    if (pressed)
        toggle_drum_hold();
    return 1;
}

/* Use the SDK key-thread timer so the display reflects LOCK while held.
 * NEW is still a release action; a consumed long press cannot trigger it.
 * The plugin has one timer: starting a hold ends the acceleration burst;
 * turning an encoder before the timeout cancels the pending hold. */
static void blue_lock_toggle(int m){
 if(m==0)pattern.reserved[1]^=1;
 else if(drum_run.edit>=0&&drum_run.edit<drums.count)drums.lanes[drum_run.edit].locked^=1;
}
static void blue_timeout(void){
 if(blue_press.armed!=1)return;
 int m=blue_press.mode;
 if(!record_page(m)||!blue_context(m)||blue_target(m)!=blue_press.pad){blue_cancel();return;}
 unsigned elapsed=record_cycles()-blue_press.start;
 /* A queued callback from an earlier gesture must not toggle this one early. */
 if(elapsed<LOCK_PRESS_CYCLES){
  unsigned remaining=LOCK_PRESS_CYCLES-elapsed;
  opus_key_timer(encoder_plugin,(remaining+LOCK_CYCLES_PER_MS-1)/LOCK_CYCLES_PER_MS,blue_timeout);
  return;
 }
 blue_press.armed=2;blue_lock_toggle(m);
}
static int blue_key(int m,int pressed){
 if(pressed){
  if(blue_press.armed)return 1;
  if(!blue_context(m))return 1;
  blue_press.armed=1;blue_press.mode=m;blue_press.pad=blue_target(m);blue_press.start=record_cycles();
  fluke_expire();
  opus_key_timer(encoder_plugin,LOCK_PRESS_MS,blue_timeout);
  return 1;
 }
 if(!blue_press.armed)return 1;
 int pending=blue_press.armed==1;
 int valid=blue_press.mode==m&&blue_context(m)&&blue_press.pad==blue_target(m);
 unsigned elapsed=record_cycles()-blue_press.start;
 blue_cancel();
 if(!pending||!valid)return 1;
 /* Fallback if the physical release arrives before the queued timer. */
 if(elapsed>=LOCK_PRESS_CYCLES)blue_lock_toggle(m);
 else if(m==0)fresh_pattern();else drum_new(entropy());
 return 1;
}
static int key(int m,int code,int pressed){
 if(!mode_ok(m))return 0;
 if(code==0x3b)return blue_key(m,pressed);
 if(pressed)blue_cancel();
 if(m==1){
  if(drum_record_active()&&code==0x3e){if(pressed)record_finish(1);return 1;}
  if(drum_record_active()&&(code==0x3b||code==0x0a||code==0x0b||code==0x0c||code==0x3c||code==0x3d))return 1;
  if(code==0x0c){drum_cut(&drum_run.cut_held,pressed);return 1;}
  if(code==0x0a||code==0x0b){if(pressed&&!fw_shift_held()){if(code==0x0a)drum_snapshot_save();else drum_snapshot_restore();}return 1;}
  if(code<0x3b||code>0x3e)return 0;
  if((fw_shift_held()&&drum_run.edit>=0)||!pressed)return 1;
  if(code==0x3c)drum_pulses();
  else if(code==0x3e)toggle_drum_hold();
  return 1;
 }
 if(melody_record.active){if(code==0x3e&&pressed)record_finish(0);return code==0x0a||code==0x0b||code==0x0c||(code>=0x3b&&code<=0x3e);}
 if(code==0x0c){if(pressed&&run.running)run.jump_pending=1;return 1;}
 if(code==0x0a||code==0x0b){
  if(pressed&&!fw_shift_held()){if(code==0x0a)snapshot_save();else snapshot_restore();}
  return 1;
 }
 if(code<0x3b||code>0x3e)return 0;
 /* Encoder pushes are Main-page actions. Shifted pushes have no action. */
 if(fw_shift_held())return 1;
 if(!pressed)return 1;
 if(code==0x3c){pattern.p[RHYTHM]^=1;pattern.p[PULSES]=bounded(pattern.p[PULSES],0,pattern.p[LENGTH]);}
 else if(code==0x3d){
  *previous_pattern=pattern;
  if(pattern.take){
   if(pattern.take_none&&!global_key_active()){previous_pattern->take_none=0;previous_pattern->p[SCALE]=1;}
   else if(pattern.p[SCALE]==0&&!global_key_active()){previous_pattern->take_none=1;}
   else {previous_pattern->take_none=0;previous_pattern->p[SCALE]=(pattern.p[SCALE]+1)%6;}
  }else{previous_pattern->p[SCALE]=(pattern.p[SCALE]+1)%6;generate(previous_pattern);}
  Pattern *old=current_pattern;current_pattern=previous_pattern;previous_pattern=old;
 }
 else {host_sync.auto_hold[0]=0;run.latch=!run.latch;if(run.latch)host_sync_start(0);else if(!run.held){stop(&run);host_sync.pending[0]=0;}}
 return 1;
}
static const int map[2][4]={{LENGTH,DENSITY,OFFSET,RATE},{OCTAVE,TYPE,DIRECTION,SWING}};
static int turn(int m,int enc,int delta){
 if(!mode_ok(m)||enc<0||enc>7)return 0;
 if(delta&&blue_press.armed==1)blue_cancel();
 int live_rate=enc==3&&!fw_shift_held();
 if(m==1){if(!drum_record_active()||live_rate)drum_turn(enc,delta,fw_shift_held());return 1;}
 if(melody_record.active&&!live_rate)return 1;
 int sh=enc>=4||fw_shift_held(),lane=enc&3,pg=sh?1:0;
 int *a=&turn_acc[sh*4+lane];if((*a>0&&delta<0)||(*a<0&&delta>0))*a=0;
 /* OS native turns use Q10; four units per detent, as existing sequencer adapters. */
 *a+=delta;int n=*a/4096;*a-=n*4096;if(!n)return 1;
 int k=map[pg][lane];if(!pg&&lane==1&&pattern.p[RHYTHM])k=PULSES;
 if(k==RATE||k==TYPE||k==DIRECTION)fluke_expire();
 else n=encoder_speed_turn(&fluke_speed, encoder_plugin, fluke_expire, current_pattern, k, n);
 if(k==RATE)n=-n;
 int maximum=k==PULSES?pattern.p[LENGTH]:hi[k];
 int v=bounded(pattern.p[k]+n,lo[k],maximum);
 if(k==OFFSET){int target=(pattern.p[OFFSET]+n)%(pattern.p[LENGTH]+1);if(target<0)target+=pattern.p[LENGTH]+1;rotate_visible(&pattern,target-pattern.p[OFFSET]);pattern.p[OFFSET]=target;return 1;}
 if(k==LENGTH){set_length(&pattern,v);return 1;}
 pattern.p[k]=v;
 if(k==OCTAVE)shape_phrases(&pattern);
 return 1;
}
#include "layout.h"
static void show(void *n,int on){if(n)((unsigned char *)n)[0x50]=(unsigned char)!!on;}
/* Rate remains editable on REC's main page; the Shift-page Swing
 * in the same encoder column is still locked and dim. */
static int rec_dim_slot(int slot){
 return draw_recording&&slot>=2&&slot<=12&&
        ((slot!=5&&slot!=9)||fw_shift_held());
}
static void text(int slot,const char *s){
 int n=slot<16?slot+draw_mono*17:slot;
 void *obj=rec_dim_slot(slot)?(void *)rec_texts[slot-2]:(void *)texts[n];
 fw_set_text(obj,s);
 if(slot==0){fw_snprintf(layout_root,sizeof layout_root,"%s",s);return;}
 if(slot==1){fw_snprintf(layout_scale,sizeof layout_scale,"%s",s);return;}
 int m[9]={1024,0,0,0,1024,0,0,0,1024};
 if(slot>=2&&slot<=14){
  int x=slot<6?8+(slot-2)*78:slot<10?8+(slot-6)*78:slot<14?8+(slot-10)*78:242;
  m[0]=m[4]=FLUKE_LOWER_SCALE;m[6]=x*(1024-m[0]);m[7]=146*(1024-m[4]);
 }
 if(slot==15){m[4]=1044;m[7]=-40;}
 fw_text_draw(obj,fw_screen_raster(),m);
}
static int fluke_drum_root(void)
{
    return bounded(60 + drum_run.transpose, 0, 127);
}

#include "../../shared/hits_stems.h"
_Static_assert(HITS_STEMS == DRUM_LANES, "Link Audio has one channel per FLUKE Drum lane");

static unsigned fluke_stem_pads(void)
{
    unsigned pads = 0;
    int count = drums.count;
    for (unsigned lane = 0; lane < HITS_STEMS; ++lane) {
        unsigned pad = (int)lane < count ? (unsigned)drums.keys[lane] : HITS_STEM_NO_PAD;
        pads |= (pad < 24 ? pad : HITS_STEM_NO_PAD) << (lane * HITS_STEM_PAD_BITS);
    }
    return pads;
}

static const volatile struct fluke_stems_v2 fluke_stems __attribute__((used)) = {
    FLUKE_STEMS_TAG, fluke_stem_pads
};

static unsigned fluke_stem_route(void)
{
    return host_sync.selected[1] ? FLUKE_STEM_ACTIVE | fluke_stem_pads() : 0;
}

static const volatile struct fluke_stem_route_v3 fluke_route __attribute__((used)) = {
    FLUKE_STEM_ROUTE_TAG, fluke_stem_route
};

/* Read-only drum selection for companion screens, called on the display thread. */
static unsigned fluke_drum_keys(int *edited)
{
    unsigned keys = 0;
    int count = bounded(drums.count, 0, DRUM_LANES);
    int edit = drum_run.edit;
    *edited = companion_edit_pad;
    for (int lane = 0; lane < count; ++lane) {
        unsigned key = (unsigned)drums.keys[lane];
        if (key < 24) {
            keys |= 1u << key;
            if (*edited < 0 && host_sync.selected[1] && lane == edit)
                *edited = (int)key;
        }
    }
    return keys | (host_sync.selected[1] ? 1u << 31 : 0) | (drum_run.latch ? 1u << 30 : 0) |
           (hits_overlay_on && drum_fx_on ? 1u << 29 : 0) |
           (drum_fx_on ? 1u << 28 : 0);
}

static void countin_draw(void *scr,int owner){
 int count=record_countdown(owner);if(!count||!countin_box)return;
 char digit[2]={(char)('0'+(count+95)/96),0};
 show(countin_box,1);fw_group_draw(countin_box,*(void **)scr,identity,fw_screen_raster());show(countin_box,0);
 fw_set_text(countin_text,digit);fw_text_draw(countin_text,fw_screen_raster(),identity);
}
#include "drum_screen.h"
static void screen_init(void *scr){
 void *doc=*(void **)scr;char id[20];
 drum_screen_init(scr);
 for(int i=0;i<16;i++){
  for(int v=0;v<2;v++){fw_snprintf(id,sizeof id,"%sline%i",v?"m":"",i);melody_lines[v][i]=fw_svg_node_find(doc,id,0);}
  fw_snprintf(id,sizeof id,"note%i",i);note_nodes[i]=fw_svg_node_find(doc,id,0);
  fw_snprintf(id,sizeof id,"rnote%i",i);rec_note_nodes[i]=fw_svg_node_find(doc,id,0);
  fw_snprintf(id,sizeof id,"play%i",i);active_nodes[i]=fw_svg_node_find(doc,id,0);
  fw_snprintf(id,sizeof id,"rest%i",i);rest_nodes[i]=fw_svg_node_find(doc,id,0);
  fw_snprintf(id,sizeof id,"mnote%i",i);mono_notes[i]=fw_svg_node_find(doc,id,0);
  fw_snprintf(id,sizeof id,"mplay%i",i);mono_active[i]=fw_svg_node_find(doc,id,0);
  fw_snprintf(id,sizeof id,"mrest%i",i);mono_rests[i]=fw_svg_node_find(doc,id,0);
 }
 rec_note_art=fw_svg_node_find(doc,"recnotes",0);show(rec_note_art,0);
 color_art=fw_svg_node_find(doc,"color",0);mono_art=fw_svg_node_find(doc,"mono",0);popup=fw_svg_node_find(doc,"popup",0);countin_box=fw_svg_node_find(doc,"countin",0);show(countin_box,0);
 keyboard_beds[0]=fw_svg_node_find(doc,"keyboard",0);keyboard_beds[1]=fw_svg_node_find(doc,"mkeyboard",0);
 for(int i=0;i<12;i++){
  fw_snprintf(id,sizeof id,"keydot%i",i);keyboard_dots[0][i]=fw_svg_node_find(doc,id,0);
  fw_snprintf(id,sizeof id,"mkeydot%i",i);keyboard_dots[1][i]=fw_svg_node_find(doc,id,0);
 }
 header_dividers[0]=fw_svg_node_find(doc,"keydivider",0);
 header_dividers[1]=fw_svg_node_find(doc,"mkeydivider",0);
 if(text_ready)return;
 text_ready=1;
 fw_text_new(texts[0],230*1024,9,11,root_color,0);
 fw_text_new(texts[1],266*1024,9,11,root_color,0);
 for(int k=0;k<4;k++){
  fw_text_new(texts[2+k],(8+k*78)*1024,93,11,rgba[k],0);
  fw_text_new(texts[6+k],(8+k*78)*1024,107,18,rgba[k],0);
  fw_text_new(texts[10+k],(8+k*78)*1024,128,9,k==0?soft_blue:k==1?soft_green:k==3?hold_dim:caption_white,0);
 }
 fw_text_new(texts[14],242*1024,128,9,rgba[3],0);
 fw_text_new(texts[15],160*1024,9,11,page_color,1);
 fw_text_new(texts[16],160*1024,48,16,caption_white,1);
 fw_text_new(countin_text,160*1024,58,30,rgba[3],1);
 /* Retain native objects with moderately dimmed parameter colors (55%).
  * Rate on the main page, REC and the countdown use the original red text objects. */
 for(int i=2;i<=12;i++){
  int x=8+((i<6?i-2:i<10?i-6:i-10)*78),y=i<6?93:i<10?107:128,size=i<6?11:i<10?18:9;
  const unsigned char *c=i<10?rgba[(i-2)%4]:i==10?soft_blue:i==11?soft_green:caption_white;
  unsigned char *d=rec_colors[i-2];for(int k=0;k<3;k++)d[k]=(unsigned char)((c[k]*55+50)/100);d[3]=255;
  fw_text_new(rec_texts[i-2],x*1024,y,size,d,0);
 }
 /* Native text objects keep independent monochrome colors. */
 for(int i=0;i<16;i++){
  int x=i==0?230:i==1?266:i==15?160:8+((i<6?i-2:i<10?i-6:i<14?i-10:3)*78);
  int y=i<2||i==15?9:i<6?93:
        i<10?107:128;
  int size=i<6||i==15?11:i<10?18:9;
  const unsigned char *c=i==13?hold_dim:i==15?page_color:i<2?root_color:i<10?rgba[(i-2)%4]:i==10?soft_blue:i==11?soft_green:caption_white;
  unsigned char *grey=mono_colors[i];grey[0]=grey[1]=grey[2]=(c[0]*77+c[1]*150+c[2]*29)/256;grey[3]=255;
  fw_text_new(texts[17+i],x*1024,y,size,grey,i==15);
 }
}
static void screen_draw(void *scr,int dt){
 layout_header_mode=active_mode();layout_header_ready=1;draw_recording=mode_ok(layout_header_mode)&&recording(layout_header_mode);show(countin_box,0);show(rec_note_art,0);
 if(active_mode()==1){drum_screen_draw(scr,dt);countin_draw(scr,1);return;}
 show(drum_keyboard_node,0);show(drum_dot_node,0);show(drum_play_node,0);show(drum_lit_node,0);
 for(int i=0;i<2;i++)show(header_dividers[i],0);
 draw_global_key=global_key_tonic();
 (void)dt;if(active_mode()!=0){
  show(keyboard_beds[0],0);show(keyboard_beds[1],0);
  for(int i=0;i<16;i++){show(note_nodes[i],0);show(active_nodes[i],0);show(rest_nodes[i],0);}
  fw_screen_draw(scr);text(0,"synth only");return;
 }
 int pg=!!fw_shift_held();
 draw_mono=snapshot_notice_frames>0&&!melody_record.active;layout_header_mono=draw_mono;
 for(int variant=0;variant<2;variant++){
  show(keyboard_beds[variant],draw_global_key>=0);
  for(int pc=0;pc<12;pc++)show(keyboard_dots[variant][pc],draw_global_key>=0&&key_scale_allows(draw_global_key,pattern.p[SCALE],pc));
 }
 show(color_art,!draw_mono);show(mono_art,draw_mono);show(popup,0);show(rec_note_art,draw_recording);
 int header_matrix[9]={1024,0,0,0,1024,0,draw_global_key>=0?-27*1024:0,0,1024};
 for(int i=0;i<2;i++)if(header_dividers[i])fw_node_set_matrix(header_dividers[i],header_matrix);
 int take_low=127,take_high=0;
 if(pattern.take)for(int i=0;i<pattern.p[LENGTH];i++){
  Step st=get_step(&pattern,i,0);
  if(st.velocity){if(st.pitch<take_low)take_low=st.pitch;if(st.pitch>take_high)take_high=st.pitch;}
 }
 for(int i=0;i<16;i++){
  Step st=get_step(&pattern,i,0);int active=i<pattern.p[LENGTH],v=st.velocity;
  int base=12*(pattern.p[REGISTER]+1)+pattern.p[ROOT];
  int range=pattern.p[OCTAVE],span=12*((range<0?-range:range)+1)-1;
  int bottom=base+(range<0?12*range:0);
  if(pattern.take&&take_high>=take_low){bottom=take_low;span=take_high-take_low;if(span<12){bottom-= (12-span)/2;span=12;}}
  int note_y=bounded(79-(st.pitch-bottom)*39/span,40,79);
  int m[9];layout_note_matrix(i,note_y,m);
  void *trigger=draw_recording?rec_note_nodes[i]:note_nodes[i];
  if(trigger)fw_node_set_matrix(trigger,m);
  if(mono_notes[i])fw_node_set_matrix(mono_notes[i],m);
  if(active_nodes[i])fw_node_set_matrix(active_nodes[i],m);
  if(mono_active[i])fw_node_set_matrix(mono_active[i],m);
  int playing=active&&v&&run.running&&run.current==i;
  for(int variant=0;variant<2;variant++)show(melody_lines[variant][i],active&&run.running&&run.current==i);
  show(mono_notes[i],active&&v&&!playing);show(mono_rests[i],active&&!v);show(mono_active[i],playing);
  show(note_nodes[i],!draw_recording&&active&&v&&!playing);
  if(draw_recording)show(rec_note_nodes[i],active&&v&&!playing);
  show(rest_nodes[i],active&&!v);show(active_nodes[i],playing);
 }
 fw_screen_draw(scr);
 static const char *const roots[13]={"c","c#","d","d#","e","f","f#","g","g#","a","a#","b","c+12"};
 int root_note=12*(pattern.p[REGISTER]+1)+pattern.p[ROOT];
 char title[24];fw_snprintf(title,sizeof title,"%s%i",roots[root_note%12],root_note/12-1);text(0,title);
 if(draw_global_key>=0){
  char key_name[24];fw_snprintf(key_name,sizeof key_name,"%s-%s",roots[draw_global_key],scale_names[pattern.p[SCALE]]);text(1,key_name);
 }else text(1,pattern.take&&pattern.take_none?"none":scale_names[pattern.p[SCALE]]);
 text(15,draw_global_key>=0?"":pg?"2/2":"1/2");
 static const char *const labels[PARAMS]={"style","density","length","root","rate","swing","rotate","range","dir","scale","rhythm","pulses","register"};
 char value[24];
 for(int k=0;k<4;k++){
  int p=map[pg][k];if(!pg&&k==1&&pattern.p[RHYTHM])p=PULSES;text(2+k,labels[p]);
  if(p==DIRECTION){static const char *const dirs[5]={"fwd","rev","f+r","jump","rjump"};fw_snprintf(value,sizeof value,"%s",dirs[pattern.p[p]]);}
  else if(p==RATE)fw_snprintf(value,sizeof value,"%s",rate_names[pattern.p[p]]);
  else if(p==ROOT)fw_snprintf(value,sizeof value,"%s",roots[pattern.p[p]]);
  else if(p==TYPE)fw_snprintf(value,sizeof value,"%s",type_names[pattern.p[p]]);
  else if(p==OCTAVE&&pattern.p[p]>0)fw_snprintf(value,sizeof value,"+%i",pattern.p[p]);
  else fw_snprintf(value,sizeof value,"%i",pattern.p[p]);
  text(6+k,value);
 }
 text(10,pg?"":pattern.reserved[1]?"lock":"new");text(11,pg?"":pattern.p[RHYTHM]?"density":"pulses");
 text(12,pg?"":"scale");
 if(!pg||melody_record.active)text(run.latch||melody_record.active?14:13,melody_record.active?"rec":"hold");
 if(draw_mono){
  static const char *const messages[6]={"","saved","recalled","no save","save fail","saving"};
  show(popup,1);fw_group_draw(popup,*(void **)scr,identity,fw_screen_raster());show(popup,0);
  /* Draw the popup subtree last without clearing the background. */
  text(16,messages[snapshot_notice]);snapshot_notice_frames--;
 }
 countin_draw(scr,0);
}
static struct opus_sequencer seq={.size=sizeof seq,.name="fluke",.player=get_player,.key=key,.turn=turn,
 .midi_start=midi_start,.chosen=chosen,.screen_init=screen_init,.screen_draw=screen_draw};
static void global_key_setting(const char *name,int value){
 static const char link[]="linkfollow";int l=0;while(link[l]&&name[l]==link[l])l++;
 if(!link[l]&&!name[l]){link_follow=!!value;if(!link_follow)fluke_link_playing(0);return;}
 static const char overlay[]="hitsoverlay";int h=0;while(overlay[h]&&name[h]==overlay[h])h++;
 if(!overlay[h]&&!name[h]){hits_overlay_on=!!value;return;}
 static const char automatic[]="autostart";int a=0;while(automatic[a]&&name[a]==automatic[a])a++;
 if(!automatic[a]&&!name[a]){autostart=bounded(value,0,2);return;}
 static const char keyboard[]="drumkeys";int j=0;while(keyboard[j]&&name[j]==keyboard[j])j++;
 if(!keyboard[j]&&!name[j]){drum_keyboard_transpose=!!value;drum_stop();drum_run.latch=0;drum_run.transpose=0;host_sync.pending[1]=host_sync.auto_hold[1]=0;return;}
 static const char expected[]="globalkey";int i=0;
 while(expected[i]&&name[i]==expected[i])i++;
 if(expected[i]||name[i])return;
 global_key_enabled=!!value;
 if(!global_key_enabled)global_key=-1;
}
static int named_module(const char *name, const char *wanted)
{
    if (!name)
        return 0;
    while (*wanted && *name == *wanted) {
        ++name;
        ++wanted;
    }
    return !*name && !*wanted;
}

static void connect_visible_hits(void)
{
    struct opus_page page;
    if (!opus_page_now(&page) || !page.module)
        return;

    int (*connect)(struct opus_page *, int, int) = 0;
    enum companion_page companion = drum_companion(&page);
    if (companion_connected(companion))
        return;
    if (companion == COMPANION_HITS || companion == COMPANION_HITSMD) {
        const struct opus_engine *engine = page.module;
        if (engine->size >= sizeof(*engine))
            connect = engine->page_key;
    } else if (companion == COMPANION_FLUX) {
        const struct opus_lfo_type *lfo = page.module;
        if (lfo->size >= sizeof(*lfo))
            connect = lfo->page_key;
    } else if (page.kind == OPUS_PAGE_EFFECT && !(hits_linked && grip_linked)) {
        const struct opus_effect *effect = page.module;
        if (effect->size >= sizeof(*effect) && named_module(effect->name, "grip"))
            connect = effect->page_key;
    }
    if (!connect)
        return;

    static struct hits_fluke_link link = {
        .keys = fluke_drum_keys,
        .edit = fluke_hits_select_pad,
        .root = fluke_drum_root,
        .hold = fluke_hits_hold,
        .cut = fluke_hits_cut,
    };
    page.inst = &link;
    if (connect(&page, HITS_FLUKE_CONNECT_KEY, 0)) {
        if (companion == COMPANION_HITSMD) hitsmd_linked = 1;
        else {
            hits_linked = 1;
            if(companion==COMPANION_HITS)hits_engine_linked=1;
            else if(companion==COMPANION_FLUX)flux_linked=1;
            else if(page.kind==OPUS_PAGE_EFFECT)grip_linked=1;
        }
    }
}

int opl_init(struct opl_self *self){
 encoder_plugin=self;blue_cancel();
 host_sync_init();
 layout_owner=self;layout_header_ready=0;opus_on_frame(self,layout_header_frame);
 opus_on_key(self,transport_before);opus_on_key_after(self,transport_after);
 emit_on=note_on;emit_off=note_off;
 hits_overlay_on=!!opus_setting(self,"hitsoverlay");
 drum_keyboard_transpose=!!opus_setting(self,"drumkeys");
 autostart=bounded(opus_setting(self,"autostart"),0,2);
 link_follow=!!opus_setting(self,"linkfollow");link_hold_mode=link_block_mode=-1;
 {struct opus_tempo t={.size=sizeof t};opus_tempo(&t);tape_playing=t.playing;}
 global_key_enabled=!!opus_setting(self,"globalkey");global_key=-1;key_gestures=0;
 opus_on_setting(self,global_key_setting);
 initialise(&pattern,entropy());stop(&run);drum_init(entropy());
 fw_snprintf(art_path,sizeof art_path,"%s/screen.svg",self->folder);
 /* opus_art_text writes only missing/changed art with headroom checks. */
 if(opus_art_text(self,"screen.svg",fluke_svg,sizeof fluke_svg-1)<0)return -1;
 if(!snapshot_init(self)||!drum_snapshot_init(self))return -3;
 opus_on_main_pass(self,fluke_main);
 opus_on_block(self,record_block);opus_on_post_master(self,record_click);
 seq.svg=art_path;
 return opus_seq_register(self,&seq)<0?-2:0;
}
void *memcpy(void *d,const void *s,unsigned n){unsigned char *a=d;const unsigned char *b=s;for(unsigned i=0;i<n;i++)a[i]=b[i];return d;}
void *memset(void *d,int c,unsigned n){unsigned char *a=d;for(unsigned i=0;i<n;i++)a[i]=(unsigned char)c;return d;}
