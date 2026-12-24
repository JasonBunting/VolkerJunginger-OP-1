#define main base_test_main
#include "test_fluke.c"
#undef main
static const struct hits_fluke_link *registered_hits_link;
static int connect_request(struct opus_page *page, int key, int pressed)
{
    assert(!pressed && key == HITS_FLUKE_CONNECT_KEY);
    registered_hits_link = page->inst;
    return 1;
}
static void note_gesture(int k,int shifted){shift=shifted;down(&players[1],k,shifted);up(&players[1],k);shift=0;}
/* The physical note keys are not grabbed by either raw-key or page-key
 * callbacks. The SDK's registered player owns note dispatch for its mode. */
static void native_record_note(int k,int shifted){
 static const int codes[24]={0x0d,0x0e,0x0f,0x16,0x17,0x18,0x19,0x1a,0x1b,0x1c,0x1d,0x1e,0x1f,0x20,0x27,0x28,0x29,0x2a,0x30,0x31,0x32,0x33,0x34,0x35};
 assert(registered==&seq&&k>=0&&k<24);
 void *player=registered->player(1);
 const struct opus_os_vfn *vt=*(const struct opus_os_vfn **)player;
 int (*note_down)(void *,int,int)=(int (*)(void *,int,int))vt[2].fn;
 void (*note_up)(void *,int)=(void (*)(void *,int))vt[3].fn;
 shift=shifted;
 assert(!transport_before_fn(codes[k],1)&&!registered->key(1,codes[k],1));
 assert(note_down(player,k,shifted));
 assert(!transport_before_fn(codes[k],0)&&!registered->key(1,codes[k],0));
 note_up(player,k);shift=0;
}
static void rec_press(void){
 assert(transport_before(0x21,1));assert(transport_before(0x21,1));
 assert(transport_before(0x21,0));
}
static void rec_ticks(int n){for(int i=0;i<n;i++){tick(&players[1],(host_sync.last_pos+1)%48);if(drum_record_active())record_tick();}}
static void test_recording(void){
 struct opl_self self={sizeof self,"esc.fluke","/yaffs2/mod/esc.fluke",0};
 assert(!opl_init(&self));mode=1;mock_instrument=1;chosen(1,1);
 mock_drum_page_engine=0;mock_drum_page_lfo=0;mock_grip_page=0;mock_drum_page_sequencer=&seq;leave_drum_edit();
 assert(!transport_before(0x21,1)&&!transport_before(0x21,0));
 drum_pick(2,1);assert(drum_run.edit==1);
 DrumLane *b=&drums.lanes[1];drum_length(b,4);
 b->p[DS_RATE]=2;b->p[DS_DIRECTION]=0;b->p[DS_RANDOM]=0;b->p[DS_SWING]=0;
 drums.lanes[0].p[DS_RHYTHM]=1;drums.lanes[0].p[DS_PULSES]=0;
 drums.lanes[2].p[DS_RHYTHM]=1;drums.lanes[2].p[DS_PULSES]=0;
 shift=1;assert(!transport_before(0x21,1));shift=0;
 mock_fn=1;assert(!transport_before(0x21,1));mock_fn=0;
 rec_press();assert(drum_record.countdown==384&&!drum_run.running);
 void *screen[4]={0};screen_init(screen);screen_draw(screen,0);assert(!strcmp(mock_text[40].value,"edit g3")&&!strcmp(mock_text[42].value,"4")&&countin_draws==1&&!strcmp(mock_text[14].value,"rec"));assert_rec_dim();snapshot(90);
 int before=ons;for(int k=0;k<24;k++)native_record_note(k,k&1);assert(!drum_record.keys);
 int clicks=0,blocks=0,first_click=-1,last_click=-1,expected=384;
 while(drum_record.countdown){
  tick(&players[1],0);assert(drum_record.countdown==expected);
  record_block();int changed=expected!=drum_record.countdown;expected=drum_record.countdown;
  if(changed&&expected&&expected%96==0){screen_draw(screen,0);assert(mock_text[42].value[0]=='0'+expected/96&&countin_draws==1&&!strcmp(mock_text[40].value,"edit g3"));}
  if(click_request){if(first_click<0)first_click=blocks;last_click=blocks;clicks++;short l[64]={0},r[64]={0};record_click(l,r);assert(l[0]!=0&&l[0]==r[0]);}
  blocks++;
  assert(blocks<1500);
 }
 assert(clicks==4&&first_click==0&&last_click>=1033&&last_click<=1035&&blocks==1379);
 assert(!drum_record.countdown&&drum_run.running&&drum_run.latch&&b->recorded==(DRUM_TAKE|(8u<<17)|(4u<<22)));
 /* All keys are triggers, even shifted; nearest grid rounds tick 1 to 0 and tick 19 to 1. */
 assert(down(&players[1],22,1));assert(down(&players[1],22,1));up(&players[1],22);rec_ticks(1);
 assert(ons==before+1&&held[1][55]&&drum_run.edit==1&&drums.count==3);
 rec_ticks(17);native_record_note(0,0);rec_ticks(6);
 assert(ons==before+2&&(b->recorded&0xffffu)==3u);
 rec_ticks(25);native_record_note(11,0);rec_ticks(1);assert((b->recorded&0xffffu)==7u);
 int length=b->p[DS_LENGTH];turn(1,0,4096);assert(b->p[DS_LENGTH]==length);
 screen_draw(screen,0);assert(!strcmp(mock_text[40].value,"edit g3")&&!strcmp(mock_text[14].value,"rec")&&!countin_draws);assert(shape_draws+lit_draws==36);assert_rec_dim();snapshot(91);
 shift=1;screen_draw(screen,0);assert_rec_dim();assert(!strcmp(mock_text[46].value,"swing"));snapshot(95);
 shift=0;screen_draw(screen,0);assert_rec_dim();
 int take_pos=(int)drum_record.cursor;int rec_ons=ons;rec_ticks(96);assert(drum_record_active()&&(int)drum_record.cursor==take_pos&&ons-rec_ons==3);
 int elapsed=drum_run.voices[1].elapsed,next=drum_run.voices[1].next;
 rec_press();assert(!drum_record_active()&&drum_run.running&&drum_run.latch);
 assert(drum_run.voices[1].elapsed==elapsed&&drum_run.voices[1].next==next&&(int)drum_record.cursor==take_pos);
 screen_draw(screen,0);assert(!strcmp(mock_text[40].value,"edit g3")&&!strcmp(mock_text[14].value,"hold")&&!countin_draws);snapshot(92);
 assert(drum_base_hit(b,0)&&drum_base_hit(b,1)&&drum_base_hit(b,2)&&!drum_base_hit(b,3));
 b->p[DS_DENSITY]--;int hits=0;for(int i=0;i<4;i++)hits+=drum_base_hit(b,i);assert(hits==2);
 b->p[DS_DENSITY]+=2;for(int i=0;i<4;i++)assert(drum_base_hit(b,i));
 b->p[DS_DENSITY]--;int previous=ons;rec_ticks(96);assert(ons-previous==3&&drum_run.running);
 drum_rotate(b,1);assert(!drum_base_hit(b,0)&&drum_base_hit(b,1));drum_rotate(b,-1);
 /* Save and restore recorded material. Verify legacy v2 byte layout as well. */
 struct v2_saved_drums v2={0};v2.magic=0x464c4431u;v2.format=2;v2.bytes=sizeof v2.data;v2.generation=1;
 v2.data.count=drums.count;
 for(int i=0;i<7;i++){
  const DrumLane *src=i==6?&drums.master:&drums.lanes[i];
  struct v2_drum_lane *dst=i==6?&v2.data.master:&v2.data.lanes[i];
  dst->seed=src->seed;memcpy(dst->p,src->p,sizeof dst->p);dst->visible_mask=src->visible_mask;dst->first_note=src->first_note;memcpy(dst->rank,src->rank,sizeof dst->rank);
  if(i<6)v2.data.keys[i]=drums.keys[i];
 }
 uint32_t hash=2166136261u;for(unsigned i=0;i<sizeof v2-4;i++)hash=(hash^((unsigned char *)&v2)[i])*16777619u;v2.checksum=hash;
 memcpy(&drum_snapshot_io,&v2,sizeof v2);
 assert(drum_snapshot_upgrade(sizeof v2)&&drum_snapshot_valid(&drum_snapshot_io)&&!drum_snapshot_io.data.lanes[1].recorded);
 assert(!memcmp(drum_snapshot_io.data.lanes[1].rank,b->rank,sizeof b->rank));

 DrumPattern take=drums;drum_snapshot_save();drum_snapshot_main();assert(drum_snapshot_io.format==4&&drum_snapshot_valid(&drum_snapshot_io));
 int slot=drum_snapshot_slot+2,bytes_on_disk=disk_size[slot];
 disk[slot][bytes_on_disk]=0x42;disk_size[slot]++;
 assert(!drum_snapshot_read(drum_snapshot_paths[slot-2]));
 disk_size[slot]=bytes_on_disk;assert(drum_snapshot_read(drum_snapshot_paths[slot-2]));
 drum_snapshot_io.data.lanes[1].recorded^=1;
 drum_snapshot_io.checksum=drum_snapshot_hash(&drum_snapshot_io);
 assert(!drum_snapshot_valid(&drum_snapshot_io));
 assert(drum_snapshot_read(drum_snapshot_paths[slot-2]));
 write_fail_after=100;drums.lanes[1].seed++;drum_snapshot_save();drum_snapshot_main();write_fail_after=-1;
 assert(drum_notice==4&&drum_snapshot_slot==slot-2);
 assert(drum_snapshot_init(snapshot_owner)&&drum_snapshot_slot==slot-2&&!memcmp(&drum_snapshot_cache,&take,sizeof take));
 drums=take;
 drum_stop();drum_new(123);assert(!b->recorded);drum_snapshot_restore();assert(!memcmp(&take,&drums,sizeof take));
 /* Cancel countdown without destroying previous take. */
 rec_press();rec_ticks(10);rec_press();assert(!drum_record_active()&&!drum_run.running&&b->recorded==take.lanes[1].recorded);
 drum_start();rec_ticks(1);rec_press();assert(drum_record_active()&&!drum_record.countdown&&!((b->recorded)&0xffffu));
 for(int k=0;k<24;k++)native_record_note(k,k&1);rec_ticks(1);assert(b->recorded&1u);
 /* Page change ends the recording; paired Rec release is swallowed on the other page. */
 assert(transport_before(0x21,1));mock_drum_page_sequencer=0;assert(transport_before(0x21,0));assert(!drum_record_active());
 assert(!transport_before(0x21,1));mock_drum_page_sequencer=&seq;
 rec_press();mock_drum_page_sequencer=0;fluke_main();assert(!drum_record_active());
 mock_drum_page_sequencer=&seq;rec_press();assert(drum_record_active());assert(!transport_before(0x23,1));
 assert(!drum_record_active()&&!drum_run.running&&ons==offs);
 rec_press();fluke_main();drum_record_test_cycles+=800000001u;fluke_main();assert(!drum_record_active()&&!drum_run.running);
 rec_press();chosen(1,0);assert(!drum_record_active()&&ons==offs&&!drum_run.running);
 mock_drum_page_sequencer=0;
 puts("PASS Drum recording: modal Rec pairing, count-in, any-key trigger, nearest grid, take edit, recall, New, cancellation and ownership");
}
static void test_drum_autonomous_overdub(void){
 struct opl_self self={sizeof self,"esc.fluke","/yaffs2/mod/esc.fluke",0};
 assert(!opl_init(&self));mode=mock_instrument=1;mock_drum_page_sequencer=&seq;
 mock_drum_page_engine=0;mock_drum_page_lfo=0;mock_grip_page=0;
 mock_tape_playing=0;mock_external_clock=0;chosen(1,1);leave_drum_edit();
 drum_pick(2,1);assert(drum_run.edit==1);
 DrumLane *b=&drums.lanes[1];drum_length(b,16);b->p[DS_RATE]=2;b->p[DS_DIRECTION]=0;b->p[DS_SWING]=0;
 for(int lane=0;lane<drums.count;lane++)if(lane!=1){drums.lanes[lane].p[DS_RHYTHM]=1;drums.lanes[lane].p[DS_PULSES]=0;}
 /* Start already running so this exercises capture, not the count-in. */
 drum_start();rec_press();assert(drum_record_active()&&!drum_record.countdown);
 void *player=registered->player(1);const struct opus_os_vfn *vt=*(const struct opus_os_vfn **)player;
 void (*os_stop)(void *)=(void (*)(void *))vt[7].fn;
 native_record_note(0,0);
 int loops=0,blocks=0,prev=0;
 while(loops<4){
  drum_record_test_cycles+=580525u;
  tick(player,blocks%48);
  record_block();
  if((int)drum_record.cursor==0&&prev!=0){
   loops++;
   /* Native stop notification at loop boundary must not end manual capture. */
   os_stop(player);
   if(loops==1)native_record_note(5,0);
  }
  prev=(int)drum_record.cursor;
  if((blocks%17)==0)fluke_main();
  assert(drum_record_active()&&drum_run.running&&drum_run.latch);
  assert(++blocks<6000);
 }
 assert((b->recorded&1u)!=0);
 /* A note added after the first loop is still recorded, also beyond 2s. */
 while((int)drum_record.cursor<24){record_block();drum_record_test_cycles+=580525u;}
 native_record_note(7,0);assert((b->recorded&3u)==3u);
 rec_press();assert(!drum_record_active()&&drum_run.running&&drum_run.latch);
 /* Ordinary native Stop is still effective outside capture. */
 os_stop(player);assert(!drum_run.running&&!drum_run.latch&&ons==offs);
 /* An external MIDI-clock stop is still effective during capture. */
 drum_start();rec_press();mock_external_clock=1;os_stop(player);
 assert(!drum_record_active()&&!drum_run.running);mock_external_clock=0;
 chosen(1,0);mock_drum_page_sequencer=0;
 puts("PASS Drum autonomy: four real block-clock loops with native stop notifications, main-pass watchdog and late overdub");
}
static void test_drum_live_rate_and_pickup(void){
 struct opl_self self={sizeof self,"esc.fluke","/yaffs2/mod/esc.fluke",0};
 assert(!opl_init(&self));mode=mock_instrument=1;mock_drum_page_sequencer=&seq;
 mock_drum_page_engine=0;mock_drum_page_lfo=0;mock_grip_page=0;
 mock_tape_playing=0;mock_external_clock=0;chosen(1,1);leave_drum_edit();
 drum_pick(2,1);DrumLane *b=&drums.lanes[1];assert(drum_run.edit==1);
 drum_length(b,4);b->p[DS_RATE]=2;b->p[DS_DIRECTION]=0;b->p[DS_SWING]=0;
 for(int lane=0;lane<drums.count;lane++)if(lane!=1){drums.lanes[lane].p[DS_RHYTHM]=1;drums.lanes[lane].p[DS_PULSES]=0;}
 int before=ons;
 rec_press();rec_ticks(371);assert(drum_record.countdown==13);
 native_record_note(0,0);assert(!drum_record.early_hit&&ons==before);
 rec_ticks(1);native_record_note(23,1);assert(drum_record.early_hit&&ons==before);
 assert(turn(1,3,-4096)&&b->p[DS_RATE]==3&&drum_record.countdown==12);
 rec_ticks(12);assert(drum_run.running&&drum_record_active()&&ons==before+1&&held[1][55]&&(b->recorded&1u));
 assert(drum_period(b)==24);
 rec_ticks(31);assert(drum_record.cursor==32);native_record_note(4,0);
 assert(drum_sub_hit(b,drum_visible(b,1),8));
 rec_ticks(16);assert(drum_record.cursor==48);
 assert(turn(1,3,4096)&&b->p[DS_RATE]==2&&drum_record.cursor==48);
 native_record_note(4,0);
 assert(drum_sub_hit(b,drum_visible(b,2),0)&&drum_sub_hit(b,drum_visible(b,1),8));
 assert(turn(1,3,8192)&&b->p[DS_RATE]==0);
 rec_ticks(12);native_record_note(4,0);assert(drum_sub_hit(b,drum_visible(b,2),12));
 rec_ticks(36);assert(drum_record.cursor==0&&drum_record_active());
 int old=b->p[DS_RATE];shift=1;turn(1,3,-4096);shift=0;assert(b->p[DS_RATE]==old);
 int save_rate=drums.lanes[0].p[DS_RATE];turn(1,3,-12288);assert(b->p[DS_RATE]==3&&drums.lanes[0].p[DS_RATE]==save_rate);
 rec_ticks(49);int elapsed=drum_record.cursor%24;
 rec_press();assert(drum_run.running&&drum_run.latch&&!drum_record_active()&&drum_run.voices[1].elapsed==elapsed&&drum_period(b)==24);
 int n=ons;for(int i=0;i<96;i++){int oldons=ons;rec_ticks(1);int pos=(49+i)%96;assert(ons-oldons==(pos==0||pos==32||pos==48||pos==60));}assert(ons-n==4);
 halt(&players[1]);unsigned saved=b->recorded;
 rec_press();rec_ticks(380);native_record_note(4,0);rec_press();
 assert(b->recorded==saved&&!drum_record_active()&&!drum_record.early_hit);
 chosen(1,0);mock_drum_page_sequencer=0;assert(ons==offs);
 puts("PASS Drum live Rate and early step-one pickup (lane isolation, cancel, phase handoff)");
}
static void test_drum_lock(void){
 struct opl_self self={sizeof self,"esc.fluke","/yaffs2/mod/esc.fluke",0};
 assert(!opl_init(&self));mode=mock_instrument=1;mock_drum_page_sequencer=&seq;
 mock_drum_page_engine=0;mock_drum_page_lfo=0;mock_grip_page=0;
 mock_tape_playing=0;mock_external_clock=0;chosen(1,1);leave_drum_edit();
 drum_pick(2,1);DrumLane *b=&drums.lanes[1];assert(drum_run.edit==1);
 drum_length(b,4);b->p[DS_RATE]=2;b->p[DS_DIRECTION]=0;b->p[DS_SWING]=0;b->p[DS_RHYTHM]=1;b->p[DS_PULSES]=2;
 assert(key(1,0x3b,1));drum_record_test_cycles+=LOCK_PRESS_CYCLES;fire_blue_timer();
 assert(b->locked&&!b->recorded&&blue_press.armed==2);DrumLane saved=*b;
 void *screen[4]={0};screen_init(screen);screen_draw(screen,0);assert(!strcmp(mock_text[10].value,"lock"));
 assert(key(1,0x3b,0)&&!memcmp(&saved,b,sizeof saved));
 assert(key(1,0x3b,1));drum_record_test_cycles+=LOCK_PRESS_CYCLES;fire_blue_timer();
 screen_draw(screen,0);assert(!strcmp(mock_text[10].value,"new"));
 assert(key(1,0x3b,0)&&!b->locked&&!b->recorded&&b->seed==saved.seed);
 blue_long(1);assert(!memcmp(&saved,b,sizeof saved));
 blue_tap(1);assert(!memcmp(&saved,b,sizeof saved));
 leave_drum_edit();uint32_t seeds[2]={drums.lanes[0].seed,drums.lanes[2].seed};
 blue_tap(1);assert(!memcmp(&saved,b,sizeof saved)&&drums.lanes[0].seed!=seeds[0]&&drums.lanes[2].seed!=seeds[1]);
 /* ALL long push has no selected target and does not erase any lanes. */
 DrumPattern kit=drums;blue_long(1);assert(!memcmp(&kit,&drums,sizeof kit));
 drum_pick(2,1);assert(drum_run.edit==1&&b->locked);
 drum_rotate(b,1);assert(b->first_note!=saved.first_note&&b->locked);
 unsigned mask=0;for(int i=0;i<4;i++)if(drum_base_hit(b,i))mask|=1u<<drum_visible(b,i);
 drum_start();rec_press();assert(drum_record_active()&&b->locked&&(b->recorded&0xffffu)==mask);
 /* Add a hit at a new substep using live Rate. */
 assert(turn(1,3,8192)&&b->p[DS_RATE]==0);rec_ticks(12);native_record_note(3,0);
 assert(drum_sub_hit(b,drum_visible(b,0),12));
 rec_press();DrumLane take=*b;rec_press();assert(drum_period(b)==24&&!memcmp(&take,b,sizeof take));
 rec_press();drum_snapshot_save();drum_snapshot_main();assert(drum_snapshot_valid(&drum_snapshot_io));
 assert(drum_snapshot_read(drum_snapshot_paths[drum_snapshot_slot])&&drum_snapshot_io.data.lanes[1].locked);
 blue_long(1);assert(!b->locked&&b->recorded);blue_tap(1);assert(!b->recorded);
 drum_stop();drum_snapshot_restore();assert(!memcmp(&take,b,sizeof take)&&b->locked);
 chosen(1,0);mock_drum_page_sequencer=0;assert(ons==offs);
 puts("PASS Drum LOCK: generated hits, ALL/New protection, rotate, mixed-grid overdub, snapshot, unlock/New");
}
int main(void){
 struct opl_self self={sizeof self,"esc.fluke","/yaffs2/mod/esc.fluke",0};assert(!opl_init(&self));mode=1;
 assert(drums.count==3&&drums.keys[0]==0&&drums.keys[1]==2&&drums.keys[2]==8&&!drum_run.running&&drum_run.edit==-1);
 unsigned stem_map = fluke_stems.pads();
 assert(hits_stem_pad(stem_map,0)==0&&hits_stem_pad(stem_map,1)==2&&hits_stem_pad(stem_map,2)==8);
 DrumPattern saved_kit = drums;
 const int stem_keys[DRUM_LANES] = {18, 0, 6, 3, 21, 11};
 for (int lane = 0; lane < DRUM_LANES; ++lane)
     drums.keys[lane] = stem_keys[lane];
 drums.count = DRUM_LANES;
 stem_map = fluke_stems.pads();
 for (unsigned lane = 0; lane < HITS_STEMS; ++lane)
     assert(hits_stem_pad(stem_map,lane) == (unsigned)stem_keys[lane]);
 drums.count = 5;
 assert(hits_stem_pad(fluke_stems.pads(),5) == HITS_STEM_NO_PAD);
 drums = saved_kit;
 /* ALL has numeric averages, global Swing, no Pulses or hidden selectors. */
 void *screen[4]={0};screen_init(screen);drums.lanes[0].p[DS_DENSITY]=4;drums.lanes[1].p[DS_DENSITY]=8;drums.lanes[2].p[DS_DENSITY]=12;
 screen_draw(screen,0);assert(!strcmp(mock_text[7].value,"8")&&!strcmp(mock_text[5].value,"swing")&&!mock_text[11].value[0]);
 DrumPattern before=drums;key(1,0x3c,1);assert(!memcmp(&before,&drums,sizeof drums));
 shift=1;turn(1,4,4096);assert(drums.lanes[0].p[DS_LENGTH]==17-1);turn(1,6,4096);assert(drums.lanes[0].p[DS_ROTATE]==1);shift=0;
 slow_turn(1,3,60);assert(drums.master.p[DS_SWING]==60);for(int i=0;i<3;i++)assert(drums.lanes[i].p[DS_SWING]==0&&drums.lanes[i].p[DS_RATE]==2);
 shift=1;screen_draw(screen,0);assert(!strcmp(mock_text[2].value,"length")&&!strcmp(mock_text[3].value,"density")&&!strcmp(mock_text[4].value,"rotate")&&!strcmp(mock_text[10].value,"new"));assert(!mock_text[11].value[0]&&!mock_text[12].value[0]);assert(!strcmp(mock_text[9].value,"60"));shift=0;
 /* Global Swing affects every lane's offbeat, with clocks unchanged. */
 for(int i=0;i<3;i++){drums.lanes[i].p[DS_RHYTHM]=1;drums.lanes[i].p[DS_PULSES]=16;}
 drum_start();for(int i=0;i<25;i++)tick(&players[1],i);for(int i=0;i<3;i++)assert(drum_run.voices[i].current==1&&drum_run.voices[i].delay==7);drum_stop();
 /* New is available in both views; stopped New preserves playback and Hold. */
 unsigned seeds[3];for(int i=0;i<3;i++)seeds[i]=drums.lanes[i].seed;
 shift=1;blue_tap(1);shift=0;assert(!drum_run.running&&!drum_run.latch);for(int i=0;i<3;i++)assert(seeds[i]!=drums.lanes[i].seed);
 note_gesture(2,1);assert(drum_run.edit==1);for(int i=0;i<3;i++)seeds[i]=drums.lanes[i].seed;
 drum_stop();blue_tap(1);assert(!drum_run.running&&seeds[1]!=drums.lanes[1].seed&&seeds[0]==drums.lanes[0].seed&&seeds[2]==drums.lanes[2].seed);
 shape_draws=box_draws=0;screen_draw(screen,0);int total=0;for(int i=0;i<3;i++)total+=drums.lanes[i].p[DS_LENGTH];assert(shape_draws==total&&box_draws>0);for(int i=0;i<3;i++)assert(mock_text[34+i].value[0]);
 /* Cut + wrong note is harmless; Cut + edited note deletes and leaves Edit. */
 key(1,0x0c,1);note_gesture(0,0);assert(drums.count==3&&drum_run.edit==1);note_gesture(2,0);key(1,0x0c,0);assert(drums.count==2&&drum_find(2)<0&&drum_run.edit==-1);
 /* ALL cannot delete lanes with the chord. */
 key(1,0x0c,1);assert(drum_run.jump_pending);drum_run.jump_pending=0;
 key(1,0x0c,1);assert(!drum_run.jump_pending);key(1,0x0c,0);
 key(1,0x0c,1);note_gesture(0,0);key(1,0x0c,0);assert(drums.count==2);drum_stop();
 note_gesture(4,1);assert(drums.count==3&&!drum_run.running&&drums.lanes[2].p[DS_SWING]==0);
 /* Keep the same edited note when moving from FLUKE to HITS.
  * With Hold active, HITS still needs the stock drum key handler to pick the pad. */
 static const struct opus_engine hits_engine={.name="hits"};
 int direct=-1;
 assert(!(fluke_drum_keys(&direct)&(1u<<31)) && direct==-1);
 chosen(1,1);
 leave_drum_edit();
 mock_drum_page_sequencer=&seq;
 int played=ons;
 note_gesture(0,1);
 assert(mock_selected_drum_key==0 && ons==played);
 int edited=-1;
 assert((fluke_drum_keys(&edited)&(1u<<31)) && edited==0);
 mock_drum_page_sequencer=0;
 mock_drum_page_engine=&hits_engine;
 transport_after(0x06,1);
 fluke_drum_keys(&edited);assert(edited==0);
 drum_run.latch=1;mock_instrument=1;
 shift=1;assert(!down(&players[1],4,1));up(&players[1],4);
 fluke_drum_keys(&edited);assert(edited==4 && drum_run.latch);
 assert(transport_before(0x15,1));assert(transport_before(0x15,0));
 fluke_drum_keys(&edited);assert(edited==-1);
 assert(!hits_linked && !registered_hits_link);
 static const struct opus_engine link_engine={.size=sizeof(struct opus_engine),.name="hits",.page_key=connect_request};
 static const struct opus_lfo_type link_lfo={.size=sizeof(struct opus_lfo_type),.name="flux",.page_key=connect_request};
 mock_drum_page_engine=&link_engine;
 transport_before(0x26,1);
 assert(hits_linked && registered_hits_link && registered_hits_link->keys==fluke_drum_keys);
 static const struct opus_engine hitsmd_engine={.size=sizeof(struct opus_engine),.name="hitsmd",.page_key=connect_request};
 assert(!hitsmd_linked);
 mock_drum_page_engine=&hitsmd_engine;
 registered_hits_link=0;fluke_main();
 assert(hitsmd_linked && hits_linked && registered_hits_link && registered_hits_link->hold==fluke_hits_hold);
 int hold_before=drum_run.latch;assert(registered_hits_link->hold(1));assert(drum_run.latch!=hold_before);
 assert(registered_hits_link->hold(0));assert(drum_run.latch!=hold_before);
 assert(registered_hits_link->hold(1));assert(registered_hits_link->hold(0));assert(drum_run.latch==hold_before);
 mock_drum_page_engine=&link_engine;registered_hits_link=0;fluke_main();assert(!registered_hits_link);
 registered_hits_link=0;hitsmd_linked=0;hits_linked=0;
 mock_drum_page_engine=&hitsmd_engine;fluke_main();assert(hitsmd_linked&&!hits_linked);
 mock_drum_page_engine=&link_engine;fluke_main();assert(hitsmd_linked&&hits_linked);

 assert(registered_hits_link->edit==fluke_hits_select_pad && registered_hits_link->hold==fluke_hits_hold);
 hits_linked=0;registered_hits_link=0;
 mock_drum_page_engine=0;mock_drum_page_lfo=&link_lfo;
 fluke_main();
 assert(hits_linked && registered_hits_link && registered_hits_link->edit==fluke_hits_select_pad);
 hits_linked=0;registered_hits_link=0;mock_drum_page_lfo=0;
 static const struct opus_effect grip_link={.size=sizeof(struct opus_effect),.name="grip",.page_key=connect_request};
 mock_grip_page=&grip_link;
 fluke_main();
 assert(hits_linked && registered_hits_link && registered_hits_link->hold==fluke_hits_hold);
 mock_grip_page=0;mock_drum_page_engine=&link_engine;
 int lane_count=drums.count;
 fluke_hits_select_pad(23);
 assert(mock_selected_drum_key==23 && ons==played);
 assert(!down(&players[1],23,1));up(&players[1],23);
 fluke_drum_keys(&edited);assert(edited==23 && drums.count==lane_count+1 && drum_run.edit==drum_find(23));
 /* HITSMD's Split callback uses this same registered companion link.
  * Wrong note preserves the lane; the edited note deletes even with Shift. */
 mock_drum_page_engine=&hitsmd_engine;
 assert(registered_hits_link->cut(1));
 note_gesture(0,0);assert(drums.count==lane_count+1&&drum_find(23)>=0);
 note_gesture(23,1);assert(drums.count==lane_count&&drum_find(23)<0&&drum_run.edit==-1);
 assert(registered_hits_link->cut(0)&&!hits_cut_held);
 mock_drum_page_engine=&link_engine;
 fluke_hits_select_pad(23);
 assert(drums.count==lane_count+1&&drum_run.edit==drum_find(23));
 fluke_hits_select_pad(0);
 assert(!down(&players[1],0,1));up(&players[1],0);
 fluke_drum_keys(&edited);assert(edited==0 && drums.count==lane_count+1 && drum_run.edit==drum_find(0));
 chosen(1,0);
 assert(!(fluke_drum_keys(&edited)&(1u<<31)) && edited==0);
 shift=0;drum_run.latch=0;
 drum_stop();assert(ons==offs);
 test_recording();
 test_drum_autonomous_overdub();
 test_drum_live_rate_and_pickup();
 test_drum_lock();
 puts("PASS revised Drum controls: F/G/C# defaults, all rows/boxes in Edit, numeric averages, global swing timing, ALL restrictions, New without autostart in both views, Cut+edited note removal");
}
