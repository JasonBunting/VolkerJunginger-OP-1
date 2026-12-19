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
 shift=1;key(1,0x3b,1);shift=0;assert(!drum_run.running&&!drum_run.latch);for(int i=0;i<3;i++)assert(seeds[i]!=drums.lanes[i].seed);
 note_gesture(2,1);assert(drum_run.edit==1);for(int i=0;i<3;i++)seeds[i]=drums.lanes[i].seed;
 drum_stop();key(1,0x3b,1);assert(!drum_run.running&&seeds[1]!=drums.lanes[1].seed&&seeds[0]==drums.lanes[0].seed&&seeds[2]==drums.lanes[2].seed);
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
 puts("PASS revised Drum controls: F/G/C# defaults, all rows/boxes in Edit, numeric averages, global swing timing, ALL restrictions, New without autostart in both views, Cut+edited note removal");
}
