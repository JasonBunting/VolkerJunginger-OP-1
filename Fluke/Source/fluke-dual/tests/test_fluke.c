#define FLUKE_HOST
#include <assert.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
/* The freestanding memory helpers have unsigned lengths; avoid libc aliases here. */
#define memcpy plugin_memcpy
#define memset plugin_memset
#include "../esc.fluke/fluke.c"
#undef memcpy
#undef memset
static void (*frame_fn)(unsigned short *);
static struct {int x,y,size,color,calls;char value[64];} header;
void opus_on_frame(struct opl_self *self,void (*fn)(unsigned short *)){(void)self;frame_fn=fn;}
void opus_page_text_right(struct opl_self *self,int slot,int x,int y,int size,int color,const char *value){(void)self;assert(slot==0);header.x=x;header.y=y;header.size=size;header.color=color;header.calls++;snprintf(header.value,sizeof header.value,"%s",value);}
void opus_page_stroke_line(int x0,int y0,int x1,int y1,int width,int color){assert(x0==x1&&y0<y1&&width>0);(void)color;}
static int last_drum_pitch_shift;
static FILE *note_trace;
static int ons,offs,held[2][128],max_held,shift,mode,art_result,clock_tick,first_on[32],first_n;
static unsigned char disk[4][4096] __attribute__((aligned(32)));
static int disk_size[4],disk_pos[4],flash_room=100000,write_fail_after=-1,max_read=256,max_write=2048,close_fail,write_calls,inject_new_lift,inject_drum_lift;
static void (*main_pass_fn)(void);
static int setting_global_key=1,setting_drum_keys=0,mock_note_base=53;
static int setting_autostart=1,mock_tape_playing,mock_fn;
static unsigned mock_mbpm=120000;
static int mock_external_clock;
void opus_on_block(struct opl_self *self,void (*fn)(void)){(void)self;assert(fn==record_block);}
void opus_on_post_master(struct opl_self *self,void (*fn)(short *,short *)){(void)self;assert(fn==record_click);}
int opus_fn_held(void){return mock_fn;}
void opus_tempo(struct opus_tempo *t){assert(t->size==sizeof *t);t->playing=(unsigned char)mock_tape_playing;t->mbpm=mock_mbpm;t->external=mock_external_clock;}
static int mock_selected_drum_key = -1;
int opus_drum_select_key(int key)
{
    assert(key >= 0 && key < 24);
    mock_selected_drum_key = key;
    return 1;
}
static const struct opus_engine *mock_drum_page_engine;
static const struct opus_lfo_type *mock_drum_page_lfo;
static const struct opus_effect *mock_grip_page;
static const struct opus_sequencer *mock_drum_page_sequencer;
static int mock_melody_page;
int opus_page_now(struct opus_page *page)
{
    *page = (struct opus_page){0};
    if (mock_grip_page) {
        page->kind = OPUS_PAGE_EFFECT;
        page->where = OPUS_FX_MASTER;
        page->module = mock_grip_page;
        return 1;
    }
    if (mock_drum_page_lfo) {
        page->kind = OPUS_PAGE_LFO;
        page->t = 4;
        page->where = 1;
        page->module = mock_drum_page_lfo;
        return 1;
    }
    if (mock_drum_page_sequencer) {
        page->kind = OPUS_PAGE_SEQ;
        page->where = mock_melody_page?0:1;
        page->module = mock_drum_page_sequencer;
        return 1;
    }
    if (!mock_drum_page_engine) return 0;
    page->kind = OPUS_PAGE_DRUM;
    page->where = 1;
    page->t = 1;
    page->module = mock_drum_page_engine;
    return 1;
}
static void (*setting_fn)(const char *,int);
int opus_setting(struct opl_self *self,const char *name){(void)self;if(!strcmp(name,"hitsoverlay"))return 1;if(!strcmp(name,"linkfollow"))return 0;if(!strcmp(name,"autostart"))return setting_autostart;if(!strcmp(name,"drumkeys"))return setting_drum_keys;assert(!strcmp(name,"globalkey"));return setting_global_key;}
void opus_on_setting(struct opl_self *self,void (*fn)(const char *,int)){(void)self;setting_fn=fn;assert(fn==global_key_setting);}
int opus_flash_headroom(void){return flash_room;}
void opus_on_main_pass(struct opl_self *self,void (*fn)(void)){(void)self;main_pass_fn=fn;assert(fn==fluke_main);}
int fw_yaffs_mkdir(const char *path,int mode){(void)mode;assert(strstr(path,"esc.fluke"));return 0;}
int fw_yaffs_open(const char *path,int flags,int mode){
 (void)mode;assert(strstr(path,"/esc.fluke/"));int slot=-1;const char *name=strstr(path,"/snapshot");if(name)sscanf(name,"/snapshot%i.dat",&slot);else {name=strstr(path,"/drum");assert(name);sscanf(name,"/drum%i.dat",&slot);slot+=2;}assert(slot>=0&&slot<4);disk_pos[slot]=0;
 if(flags){assert(flags==(2|0x40|0x200));disk_size[slot]=0;return slot;}
 return disk_size[slot]?slot:-1;
}
int fw_yaffs_close(int fd){assert(fd>=0&&fd<4);return close_fail?-1:0;}
int fw_yaffs_read(int fd,void *buf,unsigned n){
 assert(!((uintptr_t)buf&31));int remaining=disk_size[fd]-disk_pos[fd];if(remaining<0)remaining=0;
 if(n>(unsigned)remaining)n=(unsigned)remaining;if(n>(unsigned)max_read)n=(unsigned)max_read;
 memcpy(buf,disk[fd]+disk_pos[fd],n);disk_pos[fd]+=(int)n;return (int)n;
}
int fw_yaffs_write(int fd,const void *buf,unsigned n){
 write_calls++;
 if(write_fail_after>=0&&disk_pos[fd]>=write_fail_after)return -1;
 if(n>(unsigned)max_write)n=(unsigned)max_write;
 if(write_fail_after>=0&&disk_pos[fd]+(int)n>write_fail_after)n=(unsigned)(write_fail_after-disk_pos[fd]);
 assert(disk_pos[fd]+(int)n<=4096);memcpy(disk[fd]+disk_pos[fd],buf,n);disk_pos[fd]+=(int)n;disk_size[fd]=disk_pos[fd];
 if(inject_drum_lift){inject_drum_lift=0;drum_new(0x12345);drum_snapshot_save();}
 if(inject_new_lift){inject_new_lift=0;initialise(&pattern,98765);snapshot_save();}
 return (int)n;
}
static int (*transport_before_fn)(int,int);
static void (*transport_after_fn)(int,int);
void opus_on_key(struct opl_self *self,int (*fn)(int,int)){(void)self;transport_before_fn=fn;}
void opus_on_key_after(struct opl_self *self,void (*fn)(int,int)){(void)self;transport_after_fn=fn;}
static const struct opus_sequencer *registered;
static struct {unsigned char shown[84];int matrix[9];} mock_nodes[4][16];
static struct {int x,y,size,dx;int matrix[9];unsigned char color[4];char value[64];} mock_text[54];
static unsigned char mock_groups[4][84],mock_melody_lines[2][16][84];
static unsigned char mock_rec_group[84];
static struct {unsigned char shown[84];int matrix[9];} mock_rec_notes[16];
static unsigned char mock_keybeds[2][84],mock_keydots[2][12][84];
static struct {unsigned char shown[84];int matrix[9];} mock_dividers[2];
static struct {unsigned char shown[84];int matrix[9];unsigned char color[20];} mock_drum_nodes[29],mock_drum_glows[3],mock_drum_boxes[4],mock_drum_lits[4],mock_drum_whites[14],mock_drum_key_strokes[24];
static int shape_draws,play_draws,countin_draws;
static int play_trace[6][2];
static struct {int x,y,scale;unsigned char color[4];} plot_trace[96];
static int lit_draws;
static struct {int x,y;unsigned char color[4];} lit_trace[6];
static int box_draws;
static struct {int x,y;unsigned char color[4];} box_trace[96];
static int text_slot(void *p)
{
 for(int i=0;i<34;i++)if(p==texts[i])return i;
 for(int i=0;i<6;i++)if(p==drum_row_texts[i])return 34+i;
 if(p==drum_edit_text)return 40;
 if(p==drum_held_root_text)return 41;
 if(p==countin_text)return 42;
 for(int i=0;i<11;i++)if(p==rec_texts[i])return 43+i;
 return -1;
}
static void assert_rec_dim(void){
 assert(draw_recording&&!strcmp(mock_text[14].value,"rec")&&mock_text[14].color[0]==255&&mock_text[14].color[1]==66);
 for(int i=2;i<=12;i++){
  int n=43+i-2;
  if(!shift&&(i==5||i==9)){
   assert(mock_text[i].value[0]&&!mock_text[n].value[0]);
   assert(!memcmp(mock_text[i].color,rgba[3],4));
   if(i==5)assert(!strcmp(mock_text[i].value,"rate"));
   continue;
  }
  assert(!mock_text[i].value[0]);
  assert(mock_text[n].x==mock_text[i].x&&mock_text[n].y==mock_text[i].y&&mock_text[n].size==mock_text[i].size);
  for(int k=0;k<3;k++)assert(mock_text[n].color[k]==(mock_text[i].color[k]*55+50)/100);
 }
 assert(mock_text[43].value[0]&&mock_text[47].value[0]);
}
static void snapshot(int number){
 void *screen[4]={0};screen_init(screen);screen_draw(screen,0);frame_fn(0);
 char name[512];const char *dir=getenv("FLUKE_TEST_OUTPUT");snprintf(name,sizeof name,"%s/native-screen-%i.json",dir?dir:".",number);
 FILE *f=fopen(name,"w");assert(f);fprintf(f,"{\"texts\":[");
 fprintf(f," ");
 for(int i=0;i<17;i++){int n=rec_dim_slot(i)?43+i-2:draw_mono&&i<16?i+17:i;fprintf(f,"%s{\"x\":%i,\"y\":%i,\"size\":%i,\"value\":\"%s\",\"color\":\"#%02x%02x%02x\"}",i?",":"",mock_text[n].x+mock_text[n].dx,mock_text[n].y,mock_text[n].size,mock_text[n].value,mock_text[n].color[0],mock_text[n].color[1],mock_text[n].color[2]);}
 fprintf(f,"],\"nodes\":[");
 for(int k=0;k<4;k++)for(int i=0;i<16;i++)fprintf(f,"%s[%i,%i,%i,%i]",k||i?",":"",k,i,mock_nodes[k][i].shown[80],mock_nodes[k][i].matrix[7]/1024);
 fprintf(f,"],\"drumMode\":%i,\"drumEdit\":%i,\"drumKeys\":[",mode==1,drum_run.edit);
 for(int i=0;i<24;i++)fprintf(f,"%s{\"shown\":%i,\"color\":\"#%02x%02x%02x\"}",i?",":"",mock_drum_nodes[i].shown[80],mock_drum_nodes[i].color[0],mock_drum_nodes[i].color[1],mock_drum_nodes[i].color[2]);
 fprintf(f,"],\"plots\":[");
 for(int i=0;i<shape_draws;i++)fprintf(f,"%s[%i,%i,%i,\"#%02x%02x%02x\"]",i?",":"",plot_trace[i].x,plot_trace[i].y,plot_trace[i].scale,plot_trace[i].color[0],plot_trace[i].color[1],plot_trace[i].color[2]);
 fprintf(f,"],\"lits\":[");for(int i=0;i<lit_draws;i++)fprintf(f,"%s[%i,%i]",i?",":"",lit_trace[i].x,lit_trace[i].y);
 fprintf(f,"],\"plays\":[");for(int i=0;i<play_draws;i++)fprintf(f,"%s[%i,%i]",i?",":"",play_trace[i][0],play_trace[i][1]);
 fprintf(f,"],\"melodyLines\":[");for(int i=0;i<16;i++)fprintf(f,"%s%i",i?",":"",mock_melody_lines[0][i][80]);
 fprintf(f,"],\"rows\":[");for(int i=34;i<40;i++)fprintf(f,"%s{\"x\":%i,\"y\":%i,\"size\":%i,\"value\":\"%s\",\"color\":\"#b7b7b7\"}",i==34?"":",",mock_text[i].x,mock_text[i].y,mock_text[i].size,mock_text[i].value);
 fprintf(f,"],\"editHeader\":\"%s\",\"header\":{\"value\":\"%s\",\"x\":%i,\"y\":%i,\"size\":%i},\"noteMatrices\":[",mock_text[40].value,header.value,header.x,header.y,header.size);for(int i=0;i<16;i++){fprintf(f,"%s[",i?",":"");for(int j=0;j<9;j++)fprintf(f,"%s%i",j?",":"",mock_nodes[0][i].matrix[j]);fprintf(f,"]");}fprintf(f,"]}\n");fclose(f);
}
void fw_vc_note_on(void *p,int param){last_drum_pitch_shift=param;int *e=p;assert(e[0]>=0&&e[0]<128&&e[1]>0&&e[1]<128);assert(!held[mode][e[0]]);assert(mode==1||global_note_allowed(&pattern,e[0]));held[mode][e[0]]=1;if(note_trace)fprintf(note_trace,"%d,on,%d,%d\n",clock_tick,e[0],e[1]);ons++;int n=0;for(int i=0;i<128;i++)n+=held[mode][i];if(n>max_held)max_held=n;if(first_n<32)first_on[first_n++]=clock_tick;}
void fw_vc_note_off(void *p){int n=*(int *)p;assert(held[mode][n]);held[mode][n]=0;if(note_trace)fprintf(note_trace,"%d,off,%d,0\n",clock_tick,n);offs++;}
void fw_make_midinote(void *p,int k,int v){int *e=p;e[0]=mock_note_base+k;e[1]=v;e[2]=1;e[3]=0;}
int fw_shift_held(void){return shift;}
int opus_seq_mode(void){return mode;}
static int mock_instrument;
int opus_instrument_now(void){return mock_instrument;}
int opus_art_text(struct opl_self *s,const char *n,const char *t,unsigned len){(void)s;(void)n;assert(len==sizeof fluke_svg-1);assert(t==fluke_svg);return art_result;}
void opus_clock(struct opus_clock *c){c->year=2026;c->month=11;c->day=3;c->hour=20;c->minute=0;c->second=0;c->weekday=2;}
int opus_seq_register(struct opl_self *s,const struct opus_sequencer *q){(void)s;registered=q;return 1;}
int fw_snprintf(char *p,unsigned n,const char *f,...){va_list a;va_start(a,f);int r=vsnprintf(p,n,f,a);va_end(a);return r;}
void *fw_svg_node_find(void *d,const char *s,int warn){(void)d;assert(!warn);if(!strcmp(s,"recnotes"))return mock_rec_group;if(!strncmp(s,"rnote",5)){int i=atoi(s+5);assert(i>=0&&i<16);return &mock_rec_notes[i];}if(!strcmp(s,"keyboard"))return mock_keybeds[0];if(!strcmp(s,"mkeyboard"))return mock_keybeds[1];if(!strcmp(s,"drumkeyboard"))return &mock_drum_nodes[24];if(!strcmp(s,"drumdot"))return &mock_drum_nodes[25];if(!strcmp(s,"drumboxstroke"))return &mock_drum_nodes[27];if(!strcmp(s,"drumlit"))return &mock_drum_nodes[28];if(!strncmp(s,"dl",2)){int i=atoi(s+2);assert(i>=0&&i<4);return &mock_drum_lits[i];}if(!strcmp(s,"drumbox"))return &mock_drum_nodes[27];if(!strcmp(s,"drumplay"))return &mock_drum_nodes[26];if(!strncmp(s,"drumglow",8)){int i=atoi(s+8);assert(i>=0&&i<3);return &mock_drum_glows[i];}if(!strncmp(s,"db",2)){int i=atoi(s+2);assert(i>=0&&i<4);return &mock_drum_boxes[i];}if(!strncmp(s,"dw",2)){int i=atoi(s+2);assert(i>=0&&i<14);return &mock_drum_whites[i];}if(!strncmp(s,"dk",2)){int k=atoi(s+2);assert(k>=0&&k<24);return &mock_drum_nodes[k];}int kv=s[0]=='m';const char *ks=s+kv;if(!strncmp(ks,"line",4)){int i=atoi(ks+4);assert(i>=0&&i<16);return mock_melody_lines[kv][i];}if(!strncmp(ks,"keydot",6)){int pc=atoi(ks+6);assert(pc>=0&&pc<12);return mock_keydots[kv][pc];}if(!strcmp(s,"color"))return mock_groups[0];if(!strcmp(s,"mono"))return mock_groups[1];if(!strcmp(s,"popup"))return mock_groups[2];if(!strcmp(s,"countin"))return mock_groups[3];if(!strcmp(s,"keydivider"))return &mock_dividers[0];if(!strcmp(s,"mkeydivider"))return &mock_dividers[1];if(s[0]=='m')s++;int k=s[0]=='n'?0:s[0]=='a'?1:s[0]=='p'?2:3;int i=0;while(*s&&(*s<'0'||*s>'9'))s++;sscanf(s,"%i",&i);assert(i>=0&&i<16);return &mock_nodes[k][i];}
void fw_node_set_matrix(void *n,const int *m){for(int i=0;i<16;i++)if(n==&mock_rec_notes[i])memcpy(mock_rec_notes[i].matrix,m,9*sizeof(int));for(int i=0;i<29;i++)if(n==&mock_drum_nodes[i])memcpy(mock_drum_nodes[i].matrix,m,9*sizeof(int));for(int i=0;i<2;i++)if(n==&mock_dividers[i])memcpy(mock_dividers[i].matrix,m,9*sizeof(int));for(int k=0;k<4;k++)for(int i=0;i<16;i++)if(n==&mock_nodes[k][i])memcpy(mock_nodes[k][i].matrix,m,9*sizeof(int));}
void fw_group_draw(void *n,void *d,const int *m,void *r){(void)d;(void)m;(void)r;if(n==mock_groups[3]){assert(mock_groups[3][0x50]==1);countin_draws++;}if(n==&mock_drum_nodes[28]){assert(lit_draws<6);lit_trace[lit_draws].x=mock_drum_nodes[28].matrix[6]/1024;lit_trace[lit_draws].y=mock_drum_nodes[28].matrix[7]/1024;memcpy(lit_trace[lit_draws].color,mock_drum_lits[3].color,4);lit_draws++;}if(n==&mock_drum_nodes[27]){assert(box_draws<96);box_trace[box_draws].x=mock_drum_nodes[27].matrix[6]/1024;box_trace[box_draws].y=mock_drum_nodes[27].matrix[7]/1024;memcpy(box_trace[box_draws].color,mock_drum_boxes[0].color,4);box_draws++;}if(n==&mock_drum_nodes[26]){assert(play_draws<6);play_trace[play_draws][0]=mock_drum_nodes[26].matrix[6]/1024;play_trace[play_draws][1]=mock_drum_nodes[26].matrix[7]/1024;play_draws++;}}
void fw_shape_draw(void *n,void *d,const int *m,void *r){(void)d;(void)m;(void)r;assert(n==&mock_drum_nodes[25]);assert(shape_draws<96);plot_trace[shape_draws].x=mock_drum_nodes[25].matrix[6]/1024;plot_trace[shape_draws].y=mock_drum_nodes[25].matrix[7]/1024;plot_trace[shape_draws].scale=mock_drum_nodes[25].matrix[0];memcpy(plot_trace[shape_draws].color,mock_drum_nodes[25].color,4);shape_draws++;}
void *fw_screen_fill(void *scr,const char *id){(void)scr;void *n=fw_svg_node_find(0,id,0);for(int i=0;i<29;i++)if(n==&mock_drum_nodes[i])return mock_drum_nodes[i].color;for(int i=0;i<4;i++)if(n==&mock_drum_lits[i])return mock_drum_lits[i].color;for(int i=0;i<14;i++)if(n==&mock_drum_whites[i])return mock_drum_whites[i].color;assert(0);return 0;}
void *fw_screen_line_style(void *scr,const char *id){(void)scr;void *n=fw_svg_node_find(0,id,0);if(n==&mock_drum_nodes[27])return mock_drum_nodes[27].color;for(int i=0;i<24;i++)if(n==&mock_drum_nodes[i])return mock_drum_key_strokes[i].color;for(int i=0;i<4;i++)if(n==&mock_drum_boxes[i])return mock_drum_boxes[i].color;for(int i=0;i<3;i++)if(n==&mock_drum_glows[i])return mock_drum_glows[i].color;assert(0);return 0;}
void fw_screen_draw(void *s){(void)s;shape_draws=play_draws=box_draws=lit_draws=countin_draws=0;for(int k=0;k<54;k++)mock_text[k].value[0]=0;}
void *fw_screen_raster(void){return 0;}
void fw_set_text(void *p,const char *s){int k=text_slot(p);assert(k>=0&&k<54);snprintf(mock_text[k].value,64,"%s",s);}
void *fw_text_new(void *p,int x,int y,int z,const unsigned char *c,int a){(void)c;(void)a;int k=text_slot(p);assert(k>=0&&k<54);mock_text[k].x=x/1024;mock_text[k].dx=0;mock_text[k].y=y;mock_text[k].size=z;memcpy(mock_text[k].color,c,4);assert(y>=2&&y+z<=146);return p;}
void fw_text_draw(void *t,void *r,const int *m){(void)r;memcpy(mock_text[text_slot(t)].matrix,m,9*sizeof(int));mock_text[text_slot(t)].dx=m[6]/1024;}
static void ticks(int n){for(int i=0;i<n;i++,clock_tick++)tick(0,0);}
static void clear_events(void){stop(&run);assert(ons==offs);ons=offs=first_n=clock_tick=max_held=0;}
static void (*blue_timer_fn)(void);
static unsigned blue_timer_ms;
void opus_key_timer(struct opl_self *self, unsigned ms, void (*fn)(void))
{
 (void)self;
 if(fn==fluke_expire){assert(ms==120);blue_timer_fn=0;fn();return;}
 assert(fn==blue_timeout&&ms>0&&ms<=LOCK_PRESS_MS);
 blue_timer_fn=fn;blue_timer_ms=ms;
}
static void fire_blue_timer(void){assert(blue_timer_fn);void (*fn)(void)=blue_timer_fn;blue_timer_fn=0;fn();}
/* Unit-step checks model isolated detents with a pause between turns. */
static void slow_turn(int mode, int encoder, int detents)
{
 int direction=detents<0?-1:1;
 for(int remaining=detents*direction;remaining>0;--remaining)
  assert(turn(mode,encoder,direction*4096));
}
static void test_link_transport(void)
{
 host_sync_init();
 host_sync_clock(47);
 host_sync_clock(0);
 host_sync_clock(0);
 assert(host_sync.phase==48);
 host_sync_init();
 chosen(0,1);
 fluke_transport.set_playing(1);
 assert(!run.running && !run.latch);
 global_key_setting("linkfollow",1);
 fluke_transport.set_playing(1);
 assert(run.running && run.latch && host_sync.pending[0]);
 for(int pos=0;pos<48&&ons==0;pos++)tick(&players[0],pos);
 assert(ons>0);
 fluke_transport.set_playing(0);
 assert(!run.running && !run.latch && !host_sync.pending[0] && ons==offs);
 chosen(0,0);
 mode=1;chosen(1,1);
 fluke_transport.set_playing(1);
 assert(drum_run.running && drum_run.latch && host_sync.pending[1]);
 assert(!run.running);
 fluke_clock_transport.set_transport(FLUKE_LINK_PLAYING|FLUKE_LINK_REMOTE_START);
 assert(host_sync.pending[1]==LINK_ORIGIN);
 midi_start(1); /* Native MIDI start may be drained before the player tick. */
 assert(host_sync.pending[1]==LINK_ORIGIN);
 tick(&players[1],7); /* A position that the normal grid wait rejects. */
 assert(drum_run.ticks==1 && !host_sync.pending[1]);
 fluke_clock_transport.set_transport(0);
 assert(!drum_run.running && !drum_run.latch && ons==offs);
 fluke_clock_transport.set_transport(FLUKE_LINK_PLAYING);
 assert(host_sync.pending[1]==WAIT_GRID);
 global_key_setting("linkfollow",0);
 assert(!drum_run.running && !drum_run.latch && !host_sync.pending[1]);
 chosen(1,0);mode=0;
 clear_events();
}
static void test_link_boundary_step(void)
{
 chosen(0,1);
 mock_instrument=0;
 global_key_setting("linkfollow",1);
 pattern.p[RHYTHM]=1;pattern.p[PULSES]=pattern.p[LENGTH];
 int before=ons;
 fluke_block_transport.set_transport(FLUKE_LINK_PLAYING|FLUKE_LINK_REMOTE_START);
 assert(run.running && run.current>=0 && run.elapsed==1 && ons==before+1);
 tick(&players[0],37);
 assert(run.elapsed==2);
 int first=run.current, sent=ons;
 midi_start(0);
 assert(run.current==first && run.elapsed==2 && ons==sent);
 fluke_block_transport.set_transport(0);
 assert(link_block_mode==-1 && !run.running && ons==offs);
 chosen(0,0);

 mode=1;mock_instrument=1;chosen(1,1);
 fluke_block_transport.set_transport(FLUKE_LINK_PLAYING|FLUKE_LINK_REMOTE_START);
 assert(drum_run.running && drum_run.ticks==1);
 midi_start(1);
 assert(drum_run.ticks==1);
 tick(&players[1],19);
 assert(drum_run.ticks==2);
 fluke_block_transport.set_transport(FLUKE_LINK_PLAYING|FLUKE_LINK_REMOTE_START);
 assert(drum_run.ticks==2); /* A running sequence keeps its phase. */
 fluke_block_transport.set_transport(0);
 assert(!drum_run.running && ons==offs);
 chosen(1,0);mode=0;mock_instrument=0;
 global_key_setting("linkfollow",0);
 clear_events();
}
static void test_drum_stem_route(void)
{
    assert(fluke_stem_route() == 0);
    chosen(1, 1);
    assert(fluke_stem_route() == (FLUKE_STEM_ACTIVE | fluke_stem_pads()));
    assert(hits_stem_map(fluke_stem_route()) == fluke_stem_pads());
    chosen(1, 0);
    assert(hits_stem_map(fluke_stem_route()) == HITS_STEM_DYNAMIC);
}

/* Exhaustive phase/rate/length matrix, including the shortened last grid
 * interval at the seam (independent brute-force nearest-grid oracle). */
static void test_capture_matrix(void){
 unsigned long cases=0;
 for(int start=0;start<14;start++)for(int rate=0;rate<14;rate++)for(int len=1;len<=16;len++){
  int total=rate_ticks[start]*len,q=rate_ticks[rate];
  int lower=0,upper=q<total?q:total;
  for(int pos=0;pos<total;pos++){
   if(pos==upper){lower=upper;upper=lower+q<total?lower+q:total;}
   int target=capture_quantized(pos,q,total);
   assert(target==(pos-lower<upper-pos?lower:upper));
   assert(target>=0&&target<=total&&target%CAPTURE_UNIT==0);
   int wrapped=target%total;
   assert(wrapped/rate_ticks[start]<len&&wrapped%rate_ticks[start]/CAPTURE_UNIT<CAPTURE_SLOTS);
   cases++;
  }
 }
 printf("PASS capture matrix: %lu phases, 3136 Rate/Rate/Length combinations\n",cases);
}
static void test_melody_record(void){
 mode=mock_instrument=0;chosen(0,1);mock_drum_page_sequencer=&seq;mock_melody_page=1;
 mock_note_base=60;global_key=-1;set_length(&pattern,4);pattern.p[RATE]=2;
 assert(transport_before(0x21,1)&&transport_before(0x21,0));
 assert(melody_record.active&&melody_record.countdown==384&&!run.running&&!pattern.take);
 void *screen[4]={0};screen_init(screen);screen_draw(screen,0);
 assert(!strcmp(mock_text[14].value,"rec")&&!strcmp(mock_text[42].value,"4")&&countin_draws==1);
 assert_rec_dim();
 assert(mock_text[42].x==160&&mock_text[42].y==58&&mock_text[42].size==30&&mock_text[42].color[0]==255&&mock_text[42].color[1]==66);
 assert(down(&players[0],3,0));up(&players[0],3);assert(!pattern.take);
 int clicks=0,blocks=0,expected=384;
 while(melody_record.countdown){
  tick(&players[0],0);assert(melody_record.countdown==expected);
  record_block();int changed=expected!=melody_record.countdown;expected=melody_record.countdown;
  if(changed&&expected&&expected%96==0){screen_draw(screen,0);assert(mock_text[42].value[0]=='0'+expected/96&&countin_draws==1);}
  if(click_request){clicks++;short l[64]={0},r[64]={0};record_click(l,r);assert(l[0]&&l[0]==r[0]);}
  blocks++;assert(blocks<1500);
 }
 assert(clicks==4&&blocks==1379&&melody_record.active&&pattern.take&&pattern.take_none&&run.running&&run.latch);
 screen_draw(screen,0);assert(!strcmp(layout_scale,"none")&&!strcmp(mock_text[14].value,"rec")&&!countin_draws&&!mock_text[42].value[0]);assert_rec_dim();snapshot(93);
 shift=1;screen_draw(screen,0);assert_rec_dim();assert(!strcmp(mock_text[46].value,"swing"));snapshot(94);
 shift=0;screen_draw(screen,0);assert_rec_dim();
 assert(down(&players[0],0,0));up(&players[0],0);
 /* Tape resets/duplicate native ticks cannot consume or stop the recording grid. */
 native_stop(&players[0]);assert(melody_record.active&&run.running);
 for(int i=0;i<100;i++)tick(&players[0],0);
 assert((int)melody_record.cursor==1&&get_step(&pattern,0,0).pitch==60);
 for(int i=0;i<18;i++)record_tick();
 assert(down(&players[0],1,0));up(&players[0],1);
 for(int i=0;i<6;i++)record_tick();
 assert(get_step(&pattern,1,0).pitch==61&&get_step(&pattern,1,0).velocity);
 screen_draw(screen,0);assert(mock_rec_group[80]);
 int red_hits=0;for(int i=0;i<16;i++){
  int hit=i<pattern.p[LENGTH]&&get_step(&pattern,i,0).velocity&&!(run.running&&run.current==i);
  assert(!((unsigned char *)note_nodes[i])[80]);assert(mock_rec_notes[i].shown[80]==!!hit);red_hits+=!!hit;
 }
 assert(red_hits>0);
 int oldpos=(int)melody_record.cursor,oldons=ons;
 for(int i=0;i<96;i++)record_tick();
 assert(melody_record.active&&(int)melody_record.cursor==oldpos&&ons-oldons==2);
 assert(transport_before(0x21,1)&&transport_before(0x21,0));
 assert(!melody_record.active&&run.running&&run.latch&&run.current==1&&run.elapsed==1&&run.next_step==2);
 screen_draw(screen,0);assert(!strcmp(mock_text[14].value,"hold")&&!countin_draws&&!draw_recording&&mock_text[2].value[0]&&!mock_text[43].value[0]);
 assert(!mock_rec_group[80]);for(int i=0;i<16;i++){int hit=i<pattern.p[LENGTH]&&get_step(&pattern,i,0).velocity&&!(run.running&&run.current==i);assert(((unsigned char *)note_nodes[i])[80]==!!hit);}
 for(int i=0;i<24;i++)tick(&players[0],(i+1)%48);
 assert(run.current==2&&run.running);
 assert(key(0,0x3d,1));assert(!pattern.take_none&&pattern.p[SCALE]==1);
 assert(get_step(&pattern,1,0).pitch==62&&pattern.recorded_pitch[visible_note(&pattern,1)]==61);
 assert(key(0,0x3d,1));assert(pattern.p[SCALE]==2&&get_step(&pattern,1,0).pitch==62);
 snapshot_save();snapshot_main();assert(snapshot_valid(&snapshot_io));
 int active_slot=snapshot_slot,bytes_on_disk=disk_size[active_slot];
 disk[active_slot][bytes_on_disk]=0x42;disk_size[active_slot]++;
 assert(!snapshot_read_file(snapshot_paths[active_slot]));
 disk_size[active_slot]=bytes_on_disk;
 assert(snapshot_read_file(snapshot_paths[active_slot]));
 struct saved_pattern valid=snapshot_io;
 int idx=visible_note(&pattern,0);
 snapshot_io.data.recorded_pitch[idx]=127;
 snapshot_io.checksum=snapshot_hash(&snapshot_io);
 assert(!snapshot_valid(&snapshot_io));
 snapshot_io=valid;
 /* An interrupted write into the alternate slot cannot erase the last save. */
 Pattern saved_pattern=pattern;
 write_fail_after=100;pattern.seed++;snapshot_save();snapshot_main();write_fail_after=-1;
 assert(snapshot_notice==4&&snapshot_slot==active_slot);
 assert(snapshot_init(snapshot_owner)&&snapshot_slot==active_slot&&!memcmp(&snapshot_cache,&saved_pattern,sizeof saved_pattern));
 pattern=saved_pattern;
 snapshot_io=valid;
 /* A v1 Melody snapshot is the old prefix followed by an FNV checksum. */
 struct saved_pattern v1=snapshot_io;
 unsigned bytes=(unsigned)__builtin_offsetof(Pattern,take),size=16+bytes+4;
 v1.format=1;v1.bytes=bytes;uint32_t h=2166136261u;unsigned char *raw=(unsigned char *)&v1;
 for(unsigned i=0;i<size-4;i++)h=(h^raw[i])*16777619u;
 for(unsigned i=0;i<4;i++)raw[size-4+i]=(unsigned char)(h>>(8*i));
 memcpy(disk[0],raw,size);disk_size[0]=size;
 assert(snapshot_read_file(snapshot_paths[0])&&snapshot_valid(&snapshot_io)&&!snapshot_io.data.take);
 assert(key(0,0x3b,1)&&key(0,0x3b,0)&&!pattern.take);halt(&players[0]);snapshot_restore();assert(pattern.take);
 /* Cancellation of the count-in retains an existing take. */
 assert(transport_before(0x21,1)&&transport_before(0x21,0));assert(melody_record.countdown&&pattern.take);
 assert(transport_before(0x21,1)&&transport_before(0x21,0));assert(!melody_record.active&&!run.running&&pattern.take);
 start(&run);
 global_key=0;pattern.p[SCALE]=1;
 assert(transport_before(0x21,1)&&transport_before(0x21,0));
 assert(down(&players[0],1,0));up(&players[0],1);
 record_tick();assert(pattern.recorded_pitch[visible_note(&pattern,0)]==62&&!pattern.take_none);
 assert(transport_before(0x21,1)&&transport_before(0x21,0));assert(run.running&&run.latch&&!melody_record.active);
 assert(take_quantize(127,0,3)==127&&take_quantize(126,0,3)==127);
 chosen(0,0);mock_drum_page_sequencer=0;mock_melody_page=0;mock_note_base=53;
 /* Do not affect the rest of the snapshot/transport fixtures. */
 for(int i=0;i<4;i++)disk_size[i]=0;
 clear_events();
 puts("PASS Melody recording: independent clock, exact pitches, upward scale, snapshot and New");
}
static void blue_tap(int m){assert(key(m,0x3b,1)&&key(m,0x3b,0));}
static void blue_long(int m){
 assert(key(m,0x3b,1));assert(blue_timer_ms==LOCK_PRESS_MS);
 drum_record_test_cycles+=LOCK_PRESS_CYCLES;fire_blue_timer();assert(blue_press.armed==2);
 assert(key(m,0x3b,0)&&!blue_press.armed);
}
static void test_melody_lock(void){
 mode=mock_instrument=0;chosen(0,1);mock_drum_page_sequencer=&seq;mock_melody_page=1;
 mock_note_base=60;global_key=-1;set_length(&pattern,4);pattern.p[RATE]=2;
 pattern.p[RHYTHM]=1;pattern.p[PULSES]=2;pattern.p[SWING]=0;pattern.p[DIRECTION]=0;
 Step old[4];for(int i=0;i<4;i++)old[i]=get_step(&pattern,i,0);
 Pattern before=pattern;
 assert(key(0,0x3b,1));assert(!memcmp(&before,&pattern,sizeof pattern));
 drum_record_test_cycles+=LOCK_PRESS_CYCLES-LOCK_CYCLES_PER_MS;fire_blue_timer();
 assert(!pattern.reserved[1]&&blue_timer_ms==1);
 drum_record_test_cycles+=LOCK_CYCLES_PER_MS;fire_blue_timer();
 assert(pattern.reserved[1]&&blue_press.armed==2&&pattern.seed==before.seed&&!pattern.take);
 void *screen[4]={0};screen_init(screen);screen_draw(screen,0);assert(!strcmp(mock_text[10].value,"lock"));snapshot(96);
 assert(key(0,0x3b,1));assert(key(0,0x3b,0)&&pattern.reserved[1]&&!blue_press.armed);
 /* A second hold unlocks before release; release must not create NEW. */
 assert(key(0,0x3b,1));drum_record_test_cycles+=LOCK_PRESS_CYCLES;fire_blue_timer();
 screen_draw(screen,0);assert(!strcmp(mock_text[10].value,"new"));
 assert(key(0,0x3b,0)&&!pattern.reserved[1]&&pattern.seed==before.seed);
 blue_long(0);assert(pattern.reserved[1]);
 assert(key(0,0x3b,1));assert(turn(0,0,4096));assert(!blue_press.armed&&!blue_timer_fn);
 drum_record_test_cycles+=LOCK_PRESS_CYCLES;assert(key(0,0x3b,0)&&pattern.reserved[1]);
 /* Restore the test's four-step pattern before the recording checks. */
 set_length(&pattern,4);pattern.p[PULSES]=2;
 blue_tap(0);drum_record_test_cycles+=LOCK_PRESS_CYCLES;fire_blue_timer();assert(pattern.reserved[1]&&pattern.seed==before.seed&&!pattern.take);
 /* Cancelling a pending hold on a page change must not mutate the pattern. */
 assert(key(0,0x3b,1));mock_drum_page_sequencer=0;mock_melody_page=0;fluke_main();
 drum_record_test_cycles+=LOCK_PRESS_CYCLES;fire_blue_timer();
 mock_drum_page_sequencer=&seq;mock_melody_page=1;assert(key(0,0x3b,0)&&pattern.reserved[1]);
 start(&run);record_toggle(0);assert(melody_record.active&&pattern.take&&pattern.reserved[1]);
 for(int i=0;i<4;i++){Step st=melody_sub_step(&pattern,i,0);assert(st.velocity==old[i].velocity);if(st.velocity)assert(st.pitch==old[i].pitch);}
 /* Replace the occupied downbeat; add a substep on the finer grid. */
 assert(down(&players[0],7,0));up(&players[0],7);record_tick();
 assert(melody_sub_step(&pattern,0,0).pitch==67);
 assert(turn(0,3,8192)&&pattern.p[RATE]==0);for(int i=0;i<11;i++)record_tick();
 assert(down(&players[0],9,0));up(&players[0],9);record_tick();
 assert(melody_sub_step(&pattern,0,12).pitch==69);
 record_toggle(0);Pattern take=pattern;
 record_toggle(0);assert(melody_period(&pattern)==24&&pattern.p[RATE]==0&&!memcmp(&take,&pattern,sizeof take));
 record_toggle(0);
 halt(&players[0]);record_toggle(0);assert(melody_record.countdown==384);
 for(int i=0;i<380;i++)record_tick();assert(down(&players[0],10,0));up(&players[0],10);
 for(int i=0;i<4;i++)record_tick();assert(melody_sub_step(&pattern,0,0).pitch==70&&melody_sub_step(&pattern,0,12).pitch==69);
 record_toggle(0);snapshot_save();snapshot_main();assert(snapshot_valid(&snapshot_io));
 assert(snapshot_read_file(snapshot_paths[snapshot_slot])&&snapshot_io.data.reserved[1]);
 blue_long(0);assert(!pattern.reserved[1]&&pattern.take);blue_tap(0);assert(!pattern.take);
 halt(&players[0]);snapshot_restore();assert(pattern.reserved[1]&&pattern.take&&melody_sub_step(&pattern,0,12).pitch==69);
 chosen(0,0);mock_melody_page=0;mock_drum_page_sequencer=0;mock_note_base=53;
 for(int i=0;i<4;i++)disk_size[i]=0;clear_events();
 puts("PASS Melody LOCK: generated seed, same-slot replacement, mixed-grid overdub, recall, gesture cancellation, unlock/New");
}
static void test_melody_rec_monitor(void){
 mode=mock_instrument=0;chosen(0,1);mock_drum_page_sequencer=&seq;mock_melody_page=1;
 mock_note_base=60;global_key=-1;set_length(&pattern,4);pattern.p[RATE]=2;
 start(&run);record_toggle(0);
 assert(down(&players[0],0,0));up(&players[0],0);record_tick();
 record_toggle(0);pattern.reserved[1]=1;pattern.take_none=0;pattern.p[SCALE]=1;
 record_toggle(0);
 for(int i=0;i<5;i++)record_tick();
 assert(down(&players[0],1,0));up(&players[0],1);
 assert(melody_record.monitor==61&&melody_sub_step(&pattern,0,0).pitch==62);
 record_tick();assert(held[0][62]&&!held[0][61]);
 /* An actual external-clock Stop still ends REC and releases notes. */
 mock_external_clock=1;native_stop(&players[0]);mock_external_clock=0;
 assert(!melody_record.active&&!run.running&&ons==offs);
 chosen(0,0);mock_melody_page=0;mock_drum_page_sequencer=0;mock_note_base=53;
 clear_events();
 puts("PASS Melody locked local-scale late monitor and external Stop");
}
static void test_melody_live_rate_and_pickup(void){
 mode=mock_instrument=0;chosen(0,1);mock_drum_page_sequencer=&seq;mock_melody_page=1;
 mock_note_base=60;global_key=0;set_length(&pattern,4);pattern.p[RATE]=2;pattern.p[SCALE]=1;
 int before=ons;
 assert(transport_before(0x21,1)&&transport_before(0x21,0));
 for(int i=0;i<384-CAPTURE_EARLY_TICKS-1;i++)record_tick();
 assert(melody_record.countdown==13);
 assert(down(&players[0],3,0));up(&players[0],3);assert(melody_record.early_pitch==-1);
 record_tick();assert(melody_record.countdown==12);
 assert(down(&players[0],1,0));up(&players[0],1);assert(melody_record.early_pitch==62&&ons==before);
 /* Rate is editable even in the final count-in; countdown stays one bar. */
 assert(turn(0,3,-4096)&&pattern.p[RATE]==3&&melody_record.countdown==12);
 for(int i=0;i<12;i++)record_tick();
 assert(run.running&&run.latch&&melody_record.active&&get_step(&pattern,0,0).pitch==62&&ons==before+1);
 assert((int)melody_record.cursor==1);
 /* The 1/16 at arm fixed a 96-tick loop. 1/12 records at tick 32. */
 assert(melody_period(&pattern)==24);
 for(int i=0;i<31;i++)record_tick();
 assert(melody_record.cursor==32);assert(down(&players[0],4,0));up(&players[0],4);
 assert(melody_sub_step(&pattern,1,8).pitch==64);
 for(int i=0;i<16;i++)record_tick();
 assert(melody_record.cursor==48);
 assert(turn(0,3,4096)&&pattern.p[RATE]==2&&melody_record.cursor==48);
 assert(down(&players[0],5,0));up(&players[0],5);
 assert(melody_sub_step(&pattern,2,0).pitch==65&&melody_sub_step(&pattern,1,8).pitch==64);
 assert(turn(0,3,8192)&&pattern.p[RATE]==0);
 for(int i=0;i<12;i++)record_tick();assert(melody_record.cursor==60);
 assert(down(&players[0],7,0));up(&players[0],7);
 assert(melody_sub_step(&pattern,2,12).pitch==67&&melody_sub_step(&pattern,2,0).pitch==65);
 for(int i=0;i<36;i++)record_tick();assert(melody_record.cursor==0&&melody_record.active);
 int old=pattern.p[RATE];shift=1;turn(0,3,-4096);shift=0;assert(pattern.p[RATE]==old);
 assert(turn(0,3,-12288)&&pattern.p[RATE]==3);
 for(int i=0;i<49;i++)record_tick();
 int elapsed=melody_record.cursor%24;
 assert(transport_before(0x21,1)&&transport_before(0x21,0));
 assert(run.elapsed==elapsed&&run.latch&&run.running&&!melody_record.active&&melody_period(&pattern)==24);
 int n=ons;for(int i=0;i<96;i++){int oldons=ons;advance(&run,&pattern);int pos=(49+i)%96;assert(ons-oldons==(pos==0||pos==32||pos==48||pos==60));}assert(ons-n==4);
 halt(&players[0]);Pattern saved=pattern;
 assert(transport_before(0x21,1)&&transport_before(0x21,0));
 for(int i=0;i<380;i++)record_tick();
 assert(down(&players[0],5,0));up(&players[0],5);
 assert(transport_before(0x21,1)&&transport_before(0x21,0));
 assert(!memcmp(&saved,&pattern,sizeof saved)&&!melody_record.active&&melody_record.early_pitch==-1);
 chosen(0,0);mock_drum_page_sequencer=0;mock_melody_page=0;mock_note_base=53;
 clear_events();
 puts("PASS Melody live Rate and early step-one pickup (global scale, cancel, phase handoff)");
}
int main(void){
 struct opl_self self={sizeof self,"esc.fluke","/yaffs2/mod/esc.fluke",0};
 assert(opl_init(&self)==0);assert(pattern.p[OCTAVE]==1);assert(registered==&seq&&!strcmp(seq.name,"fluke"));
 test_capture_matrix();
 test_melody_record();
 test_melody_live_rate_and_pickup();
 test_melody_lock();
 test_melody_rec_monitor();
 test_drum_stem_route();
 test_link_transport();
 test_link_boundary_step();
 uint32_t seed=pattern.seed;assert(opl_init(&self)==0&&pattern.seed!=seed);
 for(int p=0;p<PARAMS;p++)pattern.p[p]=hi[p];
 for(int i=0;i<8;i++)turn_acc[i]=2048;
 run.latch=1;run.transpose=12;chosen(0,0);chosen(0,1);
 for(int p=0;p<PARAMS;p++)assert(pattern.p[p]==defaults[p]);
 for(int i=0;i<8;i++)assert(!turn_acc[i]);
 assert(!run.running&&!run.latch&&!run.transpose);
 /* Explicit scales catch incorrect bit masks independently of the quantizer. */
 const int degrees[6][13]={{0,1,2,3,4,5,6,7,8,9,10,11,-1},{0,2,4,5,7,9,11,-1},{0,2,3,5,7,8,10,-1},{0,2,4,7,9,-1},{0,2,3,5,7,9,10,-1},{0,2,4,5,7,9,10,-1}};
 for(int sc=0;sc<6;sc++){
  unsigned mask=0;for(int i=0;degrees[sc][i]>=0;i++)mask|=1u<<degrees[sc][i];assert(mask==scale_masks[sc]);
  for(int sd=1;sd<=300;sd++){
   Pattern a,b;initialise(&a,(uint32_t)sd);a.p[SCALE]=sc;generate(&a);b=a;generate(&b);assert(!memcmp(&a,&b,sizeof a));
   for(int t=0;t<10;t++)for(int i=0;i<16;i++){
    int note=a.pitch[t][i];assert(note>=0&&note<=24);assert(mask&(1u<<(note%12)));
    if(t<4)assert(scale_weights[sc][note%12]>=type_thresholds[t]);
    if(t==4)assert(note%12==0||note%12==7||note%12==((scale_masks[sc]&(1u<<4))?4:3));
    if(t==9&&!(i&1))assert(note==0);
    if(t==2)assert(note%12==0||note%12==7);if(t==3)assert(note%12==0);
   }
   /* Regression: Triad must choose the nearest chord tone, not fall back to root. */
   int third=(mask&(1u<<4))?4:3;
   const int triad[7]={0,third,7,12,12+third,19,24};
   uint32_t random=a.seed;
   for(int i=0;i<16;i++){
    int value=(int)(random_word(&random)>>16)*24,nearest=0;
    while(nearest<6&&value>=(triad[nearest]+triad[nearest+1])*32768)nearest++;
    assert(a.pitch[4][i]==triad[nearest]);
   }
   int scale_notes[25],note_count=0;
   for(int n=0;n<=24;n++)if(mask&(1u<<(n%12)))scale_notes[note_count++]=n;
   for(int i=1;i<16;i++){
    int prev=0,next=0;while(scale_notes[prev]!=a.pitch[5][i-1])prev++;while(scale_notes[next]!=a.pitch[5][i])next++;
    int delta=next-prev;if(delta<0)delta=-delta;assert(delta<=3);
    prev=next=0;while(scale_notes[prev]!=a.pitch[6][i-1])prev++;while(scale_notes[next]!=a.pitch[6][i])next++;
    delta=next-prev;if(delta<0)delta=-delta;assert(delta>=3);
   }
   for(int i=0;i<16;i++){
    if(!((i/4)&1)||i%4!=3)assert(a.pitch[7][i]==a.pitch[0][i%4]);
    if(i<8)assert(a.pitch[8][i]==a.pitch[0][i]);
    if((i&1))assert(a.pitch[9][i]%12!=0);
   }
   assert(a.pitch[8][15]==0);
   for(int d=0;d<16;d++){
    int count=0;for(int i=0;i<16;i++){assert(a.vel[d][i]<=1);count+=a.vel[d][i];if(d&&a.vel[d-1][i])assert(a.vel[d][i]);}assert(count==d+1);
   }
   a.p[DENSITY]=16;a.p[ROOT]=0;int c=get_step(&a,0,0).pitch;a.p[ROOT]=7;assert(get_step(&a,0,0).pitch==c+7);
  }
 }
 /* Quantizer picks nearest enabled bound, with exact midpoint ties upward. */
 assert(marbles_quantize(1<<16,0,0)==1);
 assert(marbles_quantize(1<<16,0,1)==2);
 assert(marbles_quantize((1<<16)-1,0,1)==0);
 assert(marbles_quantize(6<<16,3,1)==12);
 initialise(&pattern,123);pattern.p[DENSITY]=16;pattern.p[SWING]=100;start(&run);ticks(100);
 assert(first_on[0]==0&&first_on[1]==36&&first_on[2]==48&&first_on[3]==84);clear_events();
 for(int sc=0;sc<6;sc++)for(int rate=0;rate<14;rate++){
  initialise(&pattern,123);pattern.p[SCALE]=sc;pattern.p[RATE]=rate;pattern.p[SWING]=100;pattern.p[DENSITY]=16;generate(&pattern);
  start(&run);ticks(5000);assert(max_held<=2);clear_events();
 }
 const int expected[2][4]={{LENGTH,DENSITY,OFFSET,RATE},{OCTAVE,TYPE,DIRECTION,SWING}};
 for(int pg=0;pg<2;pg++)for(int k=0;k<4;k++){
  assert(map[pg][k]==expected[pg][k]);shift=pg;turn(0,k,1000000);if(map[pg][k]==OFFSET)assert(pattern.p[OFFSET]>=0&&pattern.p[OFFSET]<=15);else assert(pattern.p[map[pg][k]]==(map[pg][k]==RATE?lo[RATE]:hi[map[pg][k]]));
  turn(0,k,-1000000);if(map[pg][k]==OFFSET)assert(pattern.p[OFFSET]>=0&&pattern.p[OFFSET]<=15);else assert(pattern.p[map[pg][k]]==(map[pg][k]==RATE?hi[RATE]:lo[map[pg][k]]));
 }
 shift=0;down(&players[0],1,0);assert(pattern.p[ROOT]==6&&pattern.p[REGISTER]==3);ticks(50);up(&players[0],1);assert(!run.running);clear_events();
 initialise(&pattern,123);Pattern before=pattern;key(0,0x3b,0);assert(pattern.seed==before.seed);
 key(0,0x3b,1);assert(pattern.seed==before.seed);key(0,0x3b,0);assert(pattern.seed!=before.seed);before=pattern;
 for(int i=0;i<6;i++){
  shift=0;key(0,0x3d,1);assert(pattern.seed==before.seed);assert(pattern.p[SCALE]==(before.p[SCALE]+i+1)%6);
  assert(!memcmp(pattern.vel,before.vel,sizeof before.vel));
 }
 shift=0;assert(!memcmp(&pattern,&before,sizeof pattern));
 key(0,0x3e,1);assert(run.latch&&run.running);
 shift=1;seed=pattern.seed;int scale=pattern.p[SCALE];
 for(int c=0x3b;c<=0x3e;c++)key(0,c,1);
 assert(run.latch&&pattern.seed==seed&&pattern.p[SCALE]==scale);
 shift=0;key(0,0x3e,1);assert(!run.latch&&!run.running);clear_events();
 /* Pulse counts and cyclic gaps are balanced for every length, count and rotation. */
 for(int length=1;length<=16;length++)for(int pulses=0;pulses<=length;pulses++)for(int rotate=0;rotate<16;rotate++){
  initialise(&pattern,123);pattern.p[LENGTH]=length;pattern.p[RHYTHM]=1;pattern.p[PULSES]=pulses;pattern.p[OFFSET]=rotate;
  int count=0,positions[16];
  for(int i=0;i<length;i++)if(get_step(&pattern,i,0).velocity)positions[count++]=i;
  assert(count==pulses);
  if(count)for(int i=0;i<count;i++){
   int gap=(i+1<count?positions[i+1]:positions[0]+length)-positions[i];
   assert(gap==length/count||gap==(length+count-1)/count);
  }
 }
 initialise(&pattern,123);pattern.p[LENGTH]=5;key(0,0x3c,1);assert(pattern.p[RHYTHM]&&pattern.p[PULSES]==5);
 turn(0,1,1000000);assert(pattern.p[PULSES]==5);turn(0,1,-1000000);assert(pattern.p[PULSES]==0);
 pattern.p[PULSES]=5;turn(0,0,-1000000);assert(pattern.p[LENGTH]==1&&pattern.p[PULSES]==1);
 key(0,0x3c,1);assert(!pattern.p[RHYTHM]);
 /* Every direction, including odd/even jumps, at every length. */
 for(int len=1;len<=16;len++)for(int dir=0;dir<5;dir++){
  initialise(&pattern,123);pattern.p[LENGTH]=len;pattern.p[DIRECTION]=dir;pattern.p[DENSITY]=16;
  int order[32],n=0;
  if(dir==0)for(int i=0;i<len;i++)order[n++]=i;
  if(dir==1)for(int i=len-1;i>=0;i--)order[n++]=i;
  if(dir==2){for(int i=0;i<len;i++)order[n++]=i;for(int i=len-2;i>0;i--)order[n++]=i;}
  if(dir>=3){for(int i=0;i<len;i+=2)order[n++]=i;for(int i=1;i<len;i+=2)order[n++]=i;if(dir==4)for(int i=0;i<n/2;i++){int t=order[i];order[i]=order[n-1-i];order[n-1-i]=t;}}
  start(&run);for(int i=0;i<n*3;i++){ticks(i?rate_ticks[pattern.p[RATE]]:1);assert(run.current==order[i%n]);}clear_events();
 }
 initialise(&pattern,123);snapshot(0);shift=1;snapshot(1);
 for(int sc=0;sc<6;sc++){
  pattern.p[SCALE]=sc;generate(&pattern);
  for(int t=0;t<10;t++){pattern.p[TYPE]=t;snapshot(2+sc*10+t);assert(!strcmp(mock_text[7].value,type_names[t]));assert(!strcmp(mock_text[1].value,scale_names[sc]));assert(!mock_text[12].value[0]&&!mock_text[13].value[0]&&!mock_text[14].value[0]);}
 }
 shift=0;pattern.p[DIRECTION]=4;key(0,0x3e,1);ticks(1);snapshot(62);assert(!strcmp(mock_text[10].value,"new"));
 assert(mock_text[13].color[0]==102&&mock_text[14].color[0]==255&&mock_text[14].color[1]==66);
 assert(mock_text[10].color[0]==155&&mock_text[10].color[1]==174&&mock_text[11].color[0]==138&&mock_text[11].color[1]==203);
 assert(mock_text[12].color[0]==255&&mock_text[12].color[1]==255&&mock_text[12].color[2]==255);
 for(int i=2;i<6;i++)assert(!memcmp(mock_text[i].color,mock_text[i+4].color,4));
 assert(mock_text[7].color[0]==0&&mock_text[7].color[1]==237&&mock_text[7].color[2]==149);clear_events();run.latch=0;
 pattern.p[RHYTHM]=1;pattern.p[LENGTH]=13;pattern.p[PULSES]=5;generate(&pattern);snapshot(64);assert(!strcmp(mock_text[3].value,"pulses"));
 mode=1;snapshot(63);mode=0;
 initialise(&pattern,123);pattern.p[ROOT]=1;pattern.p[OCTAVE]=2;pattern.p[RATE]=0;snapshot(65);
 shift=1;pattern.p[TYPE]=9;pattern.p[SCALE]=5;generate(&pattern);snapshot(66);
 pattern.p[OCTAVE]=0;snapshot(67);shift=0;
 pattern.p[RHYTHM]=1;pattern.p[PULSES]=0;snapshot(68);
 /* Rotate has reachable zero and upper endpoints without wrapping. */
 initialise(&pattern,123);turn_acc[2]=0;shift=0;
 turn(0,2,-4096);assert(pattern.p[OFFSET]==16);turn(0,2,4096);assert(pattern.p[OFFSET]==0);
 slow_turn(0,2,15);assert(pattern.p[OFFSET]==15);turn(0,2,4096);assert(pattern.p[OFFSET]==16);turn(0,2,4096);assert(pattern.p[OFFSET]==0);
 /* Octave is root-relative range, not a transposition of the keyboard root. */
 for(int sc=0;sc<6;sc++)for(int range=-3;range<=3;range++)for(int type=0;type<10;type++){
  initialise(&pattern,123);pattern.p[SCALE]=sc;pattern.p[OCTAVE]=range;pattern.p[TYPE]=type;pattern.p[ROOT]=7;pattern.p[REGISTER]=2;generate(&pattern);
  for(int i=0;i<16;i++){
   Step step=get_step(&pattern,i,0);int interval=step.pitch-43;
   int lower=range<0?12*range:0,upper=range>0?12*(range+1):12;
   assert(interval>=lower&&interval<upper);assert(scale_masks[sc]&(1u<<((interval%12+12)%12)));
  }
 }
 pattern.p[OCTAVE]=2;down(&players[0],1,0);assert(pattern.p[REGISTER]==3&&pattern.p[ROOT]==6&&pattern.p[OCTAVE]==2);up(&players[0],1);clear_events();
 assert(!strcmp(type_names[8],"reply"));
 /* Rotating a shortened view preserves exactly its visible members. */
 for(int mode=0;mode<2;mode++)for(int length=1;length<=16;length++)for(int amount=-17;amount<=17;amount++){
  initialise(&pattern,123);pattern.p[RHYTHM]=mode;set_length(&pattern,length);
  rotate_visible(&pattern,amount);assert(visible_count(&pattern)==length);
  for(int i=0;i<length;i++){int expected=(i-amount)%length;if(expected<0)expected+=length;assert(visible_note(&pattern,i)==expected);}
  int first=pattern.first_note;set_length(&pattern,16);
  for(int i=0;i<16;i++)assert(visible_note(&pattern,i)==(first+i)%16);
 }
 /* 16 -> 13, rotate right: M A..L; expanding restores M N O P A..L. */
 initialise(&pattern,123);set_length(&pattern,13);rotate_visible(&pattern,1);
 assert(visible_note(&pattern,0)==12&&visible_note(&pattern,1)==0&&visible_note(&pattern,12)==11);
 set_length(&pattern,14);assert(visible_note(&pattern,0)==12&&visible_note(&pattern,1)==13&&visible_note(&pattern,2)==0);
 set_length(&pattern,16);for(int i=0;i<16;i++)assert(visible_note(&pattern,i)==(12+i)%16);assert(pattern.p[OFFSET]==4);
 /* Shrinking an already rotated sequence retains the prefix currently visible. */
 rotate_visible(&pattern,3);int prefix[13];for(int i=0;i<13;i++)prefix[i]=visible_note(&pattern,i);
 set_length(&pattern,13);for(int i=0;i<13;i++)assert(visible_note(&pattern,i)==prefix[i]);
 /* Length-aware encoder zero endpoint. */
 initialise(&pattern,123);set_length(&pattern,13);turn_acc[2]=0;turn(0,2,-4096);assert(pattern.p[OFFSET]==13);
 assert(opl_init(&self)==0);chosen(0,0);chosen(0,1);assert(pattern.visible_mask==0xffffu&&pattern.first_note==0);
 /* Right speeds up Rate; left slows it. Shift-white controls Direction. */
 initialise(&pattern,123);shift=0;turn_acc[3]=0;
 for(int rate=1;rate<14;rate++){
  pattern.p[RATE]=rate;turn(0,3,4096);assert(rate_ticks[pattern.p[RATE]]<rate_ticks[rate]);
  turn(0,3,-4096);assert(pattern.p[RATE]==rate);
 }
 pattern.p[RATE]=0;turn(0,3,4096);assert(pattern.p[RATE]==0);
 pattern.p[RATE]=13;turn(0,3,-4096);assert(pattern.p[RATE]==13);
 shift=1;turn_acc[6]=0;pattern.p[DIRECTION]=0;turn(0,2,4096);assert(pattern.p[DIRECTION]==1);shift=0;
 art_result=-1;assert(opl_init(&self)==-1);
 puts("PASS Fluke: six scale masks, 1800 seed/scale cases, named types, exact quantization, unchanged melody on scale cycle, new seed on New, reset, keyboard, all rates, note cleanup, five directions/lengths 1-16, native screens/colors; six additional profiles; Euclidean counts and balanced gaps for all lengths/counts/rotations; Main-only pushes");
 return 0;
}
