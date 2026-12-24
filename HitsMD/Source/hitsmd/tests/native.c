#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include "../opus/hitsmd.c"
static int current,shifted,fn,foreign,select_fails,select_switch,sound_slot,rows=320;
static unsigned short pixels[400*256];
static int bar_calls,black_fallback;
static char hold_text[32];static int hold_color,hold_dot,hold_filled;
static unsigned dot_mask;
static int art[320][147],still_art[320][147];
static FILE *capture;
static unsigned rgb(int c){
    // Hardware page text/fill/dot accepts palette IDs, NOT OPUS_RGB literals.
    assert(c==OPUS_COLOR_BACK||c==OPUS_COLOR_OFF||c==OPUS_COLOR_DIM||c==OPUS_COLOR_TEXT||
           (c<=OPUS_COLOR_E1&&c>=OPUS_COLOR_E4));
    switch(c){case OPUS_COLOR_E1:return 0x698eff;case OPUS_COLOR_E2:return 0x00ed95;
    case OPUS_COLOR_E3:case OPUS_COLOR_TEXT:return 0xffffff;case OPUS_COLOR_E4:return 0xff423f;
    case OPUS_COLOR_DIM:return 0xb9b9c9;case OPUS_COLOR_OFF:return 0x282833;default:return 0;}
}
static short pads[24][8];
static int fast_allowed, fast_requests, slow_requests;
static unsigned still_key;static int still_ready,still_hits,still_enabled;
int opus_page_still(struct opl_self *self,unsigned key){
    (void)self;if(capture||!still_enabled)return 0;
    if(still_ready&&key==still_key){still_hits++;for(int x=0;x<320;x++)for(int y=0;y<147;y++)if(still_art[x][y]!=OPUS_COLOR_BACK)art[x][y]=still_art[x][y];return 1;}
    still_key=key;still_ready=1;return 0;
}
void opus_page_still_done(struct opl_self *self){(void)self;if(still_enabled&&!capture)memcpy(still_art,art,sizeof art);}
void *opus_fast(struct opl_self *self,unsigned bytes){(void)self;assert(bytes<=4608);fast_requests++;return fast_allowed?calloc(1,bytes):NULL;}
void *opus_alloc_audio(struct opl_self *self,unsigned bytes){(void)self;slow_requests++;return calloc(1,bytes);}
int opus_engine_add(struct opl_self *self,const struct opus_engine *e){(void)self;assert(e==&engine);memcpy(pads,e->keys,sizeof pads);return 1;}
void opus_on_key(struct opl_self *self,int(*fn)(int,int)){(void)self;assert(fn==keyboard);}
void opus_on_block_end(struct opl_self *self,void(*fn)(void)){(void)self;assert(fn==finish_companion_block);}
int opus_setting(struct opl_self *self,const char *name){assert(self==plugin&&!strcmp(name,"diagnostic"));return 0;}
void opus_on_setting(struct opl_self *self,void(*callback)(const char*,int)){assert(self==plugin&&callback==diag_setting);}
void opus_on_panel(struct opl_self *self,void(*callback)(void)){assert(self==plugin&&callback==diag_panel);}
void opus_panel_text(struct opl_self *self,int slot,int x,int y,int size,int color,const char *text){
    assert(self==plugin&&slot>=0&&slot<8&&x>=168&&y>=28&&y+size<=136&&text);(void)color;
}
static void (*speed_timer)(void);
static unsigned speed_timer_calls;
void opus_key_timer(struct opl_self *self,unsigned ms,void(*fn)(void)){
    assert(self==plugin&&ms==120&&fn==hitsmd_expire);speed_timer=fn;++speed_timer_calls;
}

static struct native_voice *choke_on_slot;
int opus_sound_slot(int instrument){
    assert(instrument==OPUS_FX_DRUM);
    if(choke_on_slot){struct native_voice *v=choke_on_slot;choke_on_slot=NULL;assert(v->pending);engine.choke(v);}
    return sound_slot;
}
int opus_fn_held(void){return fn;}
int fw_shift_held(void){return shifted;}
int fw_key_to_index(int key){return key-0x16;}
int fw_snprintf(char *dst,unsigned size,const char *fmt,...){va_list a;va_start(a,fmt);int n=vsnprintf(dst,size,fmt,a);va_end(a);return n;}
int opus_drum_key(short par[8]){memcpy(par,pads[current],sizeof pads[0]);return current;}
int opus_drum_select_key(int k){if(select_fails||(unsigned)k>=24)return 0;current=k;if(select_switch)sound_slot++;return 1;}
int opus_page_now(struct opus_page *pg){memset(pg,0,sizeof *pg);pg->kind=OPUS_PAGE_DRUM;pg->where=OPUS_FX_DRUM;pg->t=1;pg->slot=sound_slot;pg->key=current;pg->n=8;pg->par=pads[current];pg->module=foreign?NULL:&engine;return 1;}
void opus_page_bar(int x,int y,int xx,int yy,unsigned v,unsigned max,int c){(void)c;assert(x>=0&&y>=0&&xx<=319&&yy<=146&&v<=max);bar_calls++;}
unsigned short *opus_page_pixels(int *r){*r=rows;for(int x=0;x<320;x++)for(int y=0;y<147;y++)art[x][y]=OPUS_COLOR_BACK;return rows?pixels:NULL;}
void opus_page_fill(int x,int y,int xx,int yy,int c){assert(x>=0&&y>=0&&xx<=319&&yy<=146);if(x==0&&y==0&&xx==319&&yy==146){assert(c==OPUS_COLOR_BACK);black_fallback++;}(void)rgb(c);for(int a=x;a<=xx;a++)for(int b=y;b<=yy;b++)art[a][b]=c;if(capture)fprintf(capture,"<rect x=\"%d\" y=\"%d\" width=\"%d\" height=\"%d\" fill=\"#%06x\"/>\n",x,y,xx-x+1,yy-y+1,rgb(c));}
void opus_page_dot(int x,int y,int r,int filled,int c){
    assert(y==138&&r==2&&x>=10&&x<=244&&(x-10)%78==0);
    int column=(x-10)/78;dot_mask|=1u<<column;
    static const unsigned expected[]={0x698eff,0x00ed95,0xffffff};
    if(column==3){hold_dot=c;hold_filled=filled;}else assert(filled&&rgb(c)==expected[column]);(void)rgb(c);
    if(capture){
        if(filled)fprintf(capture,"<ellipse cx=\"%d\" cy=\"%d\" rx=\"%d\" ry=\"%d\" fill=\"#%06x\"/>\n",x,y,r,r,rgb(c));
        else fprintf(capture,"<ellipse cx=\"%d\" cy=\"%d\" rx=\"%d\" ry=\"%d\" fill=\"none\" stroke=\"#%06x\" stroke-width=\"1\"/>\n",x,y,r,r,rgb(c));
    }
}
static void mock_text(int slot,int x,int y,int size,int c,const char *text,int right){
    assert(x>=0&&y>=0&&x<=319&&y<=146);
    if(slot==12){snprintf(hold_text,sizeof hold_text,"%s",text);hold_color=c;}
    if(slot==2){assert(x==160&&y==48&&size==32&&right==2&&rgb(c)==0xffffff);assert(strlen(text)<=7);}
    if(slot==0||slot==3||slot==14||slot==12)assert(y==133&&size==9&&c==OPUS_COLOR_DIM);
    if(slot>=4&&slot<=7)assert(c==OPUS_COLOR_DIM);
    if(slot>=8&&slot<=11){static const unsigned color[]={0x698eff,0x00ed95,0xffffff,0xff423f};assert(rgb(c)==color[slot-8]);}
    if(capture&&*text)fprintf(capture,"<text x=\"%d\" y=\"%d\" font-family=\"monospace\" font-size=\"%d\" text-anchor=\"%s\" fill=\"#%06x\">%s</text>\n",x,y+size,size,right==2?"middle":right?"end":"start",rgb(c),text);
}
void opus_page_text(struct opl_self *self,int slot,int x,int y,int size,int c,const char *text){(void)self;mock_text(slot,x,y,size,c,text,0);}
void opus_page_text_right(struct opl_self *self,int slot,int x,int y,int size,int c,const char *text){(void)self;mock_text(slot,x,y,size,c,text,1);}
void opus_page_text_centre(struct opl_self *self,int slot,int x,int y,int size,int c,const char *text){(void)self;mock_text(slot,x,y,size,c,text,2);}
static void capture_ui(const char *state){
    const char *dir=getenv("HITSMD_UI_CAPTURE_DIR");if(!dir)return;
    char path[1024];snprintf(path,sizeof path,"%s/%s.svg",dir,state);
    capture=fopen(path,"w");assert(capture);
    fputs("<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"320\" height=\"160\" viewBox=\"0 0 320 160\"><rect width=\"320\" height=\"160\" fill=\"#000000\"/>\n",capture);
    page();fputs("</svg>\n",capture);fclose(capture);capture=NULL;
}

static unsigned fluke_bits;
static int fluke_edited=-1, hold_down,hold_up,cut_down,cut_up;
static unsigned mock_fluke_keys(int *edited){*edited=fluke_edited;return fluke_bits;}
static void mock_fluke_edit(int pad){fluke_edited=pad;}
static int mock_fluke_root(void){return 60;}
static int mock_fluke_hold(int pressed){if(pressed){hold_down++;fluke_bits^=1u<<30;}else hold_up++;return 1;}
static int mock_fluke_cut(int pressed){
    if(pressed){if(!(fluke_bits&(1u<<31)))return 0;cut_down++;}
    else cut_up++;
    return 1;
}
static void ui_regression(void){
    struct opus_page pg;opus_page_now(&pg);
    for(int r=320;r<=400;r+=40){
        rows=r==360?376:r;
        memset(pixels,0xff,sizeof pixels);
        dot_mask=0;page();assert(dot_mask==15);
        for(int x=0;x<rows;x++){
            for(int y=0;y<rows/2;y++)assert(pixels[x*256+y]==0);
            assert(pixels[x*256+rows/2]==0xffff);
        }
        assert(!bar_calls);
    }
    rows=0;page();assert(black_fallback==1);rows=320;
    int saved_edit=edit_pad,saved_slot=edit_slot,saved_current=current;
    edit_pad=edit_slot=-1;current=0;page();
    assert(art[112][25]==OPUS_COLOR_E2&&art[116][15]==OPUS_COLOR_BACK&&art[119][25]==OPUS_COLOR_DIM&&art[117][25]==OPUS_COLOR_BACK);
    still_enabled=1;still_ready=0;page();page();assert(still_hits==1);
    assert(art[112][25]==OPUS_COLOR_E2&&art[119][25]==OPUS_COLOR_DIM&&art[115][8]==OPUS_COLOR_DIM);
    current=(current+1)%24;page();assert(still_hits==1);assert(art[112][25]==OPUS_COLOR_DIM&&art[116][15]==OPUS_COLOR_E2);
    still_enabled=0;edit_pad=saved_edit;edit_slot=saved_slot;current=saved_current;
    assert(!strcmp(hold_text,"hold")&&hold_color==OPUS_COLOR_DIM&&hold_dot==OPUS_COLOR_E4&&!hold_filled&&!page_key(&pg,0x3e,1));
    struct hits_fluke_link broken={0};
    pg.inst=&broken;assert(!page_key(&pg,HITS_FLUKE_CONNECT_KEY,0));
    static const struct hits_fluke_link link={mock_fluke_keys,mock_fluke_edit,mock_fluke_root,mock_fluke_hold,mock_fluke_cut};
    pg.inst=(void*)&link;assert(page_key(&pg,HITS_FLUKE_CONNECT_KEY,0));
    assert(page_key(&pg,HITS_FLUKE_CONNECT_KEY,0));
    assert(!page_key(&pg,0x3e,1));
    fluke_bits=(1u<<31)|(1u<<28)|(1u<<29)|5u;
    shifted=1;assert(!page_key(&pg,0x3e,1));shifted=0;
    fn=1;assert(!page_key(&pg,0x3e,1));fn=0;
    page();assert(!strcmp(hold_text,"hold")&&hold_color==OPUS_COLOR_DIM&&hold_dot==OPUS_COLOR_E4&&!hold_filled);capture_ui("hold-off");
    assert(page_key(&pg,0x3e,1));shifted=1;fn=1;assert(page_key(&pg,0x3e,1));shifted=0;fn=0;assert(hold_down==1);
    page();assert(!strcmp(hold_text,"hold")&&hold_color==OPUS_COLOR_DIM&&hold_dot==OPUS_COLOR_E4&&hold_filled);capture_ui("hold-on");
    foreign=1;assert(keyboard(0x3e,0));foreign=0;assert(hold_up==1);
    assert(page_key(&pg,0x3e,1));assert(page_key(&pg,0x3e,0));assert(hold_down==2&&hold_up==2);
    // A normal held note remains native through a Shift change or duplicate
    // callback. A swallowed edit's release stays swallowed outside the page.
    current=2;opus_page_now(&pg);
    assert(!keyboard(0x17,1));shifted=1;
    assert(!page_key(&pg,0x17,1));assert(!keyboard(0x17,0));
    assert(current==2&&fluke_edited==-1);
    select_fails=1;assert(!keyboard(0x18,1));assert(!keyboard(0x18,0));
    assert(fluke_edited==-1);select_fails=0;
    select_switch=1;assert(!keyboard(0x18,1));assert(!keyboard(0x18,0));assert(fluke_edited==-1);
    select_switch=0;sound_slot=0;
    assert(keyboard(0x17,1));assert(page_key(&pg,0x17,1));assert(fluke_edited==1);
    foreign=1;shifted=0;assert(keyboard(0x17,0));foreign=0;
    // Split is dispatched by the core to the native page, not as a pad
    // edit. Both kinds of note must reach FLUKE, including shifted Cut.
    opus_page_now(&pg);assert(!keyboard(0x0c,1));
    assert(page_key(&pg,0x0c,1)&&page_key(&pg,0x0c,1)&&cut_down==1);
    int saved_current_cut=current;
    for(int shift=0;shift<=1;shift++){
        shifted=shift;
        assert(!keyboard(0x18,1)&&!page_key(&pg,0x18,1));
        assert(!keyboard(0x18,0));
        assert(current==saved_current_cut&&fluke_edited==1);
    }
    fluke_edited=-1; /* FLUKE removed the lane. */
    shifted=0;fn=1;foreign=1;
    assert(keyboard(0x0c,0)&&!cut_owned&&cut_up==1&&edit_pad==-1&&edit_slot==-1);
    foreign=0;fn=0;assert(!keyboard(0x0c,0));
    assert(page_key(&pg,0x0c,1)&&page_key(&pg,0x0c,0));
    assert(cut_down==2&&cut_up==2);
    fn=1;assert(!page_key(&pg,0x0c,1));fn=0;
    fluke_bits=0;assert(!page_key(&pg,0x0c,1)&&!page_key(&pg,0x0c,0));
    assert(cut_down==2&&cut_up==2);
    fluke_bits=0; page();assert(!strcmp(hold_text,"hold")&&hold_dot==OPUS_COLOR_E4&&!hold_filled);capture_ui("standalone");assert(!page_key(&pg,0x3e,1));
    fluke_bits=(1u<<31)|(1u<<28)|(1u<<29)|5u;
    assert(external_hold_key(1));assert(!keyboard(0x3e,0));assert(hold_external);
    assert(external_hold_key(0));assert(!hold_pressed&&!hold_external);
    // A companion edit that changes while the native selection fails must
    // not publish the previous pad's cached controls under the new pad.
    current=0;opus_page_now(&pg);fluke_edited=0;
    assert(retarget(&pg)&&edit_pad==0);
    fluke_edited=1;select_fails=1;
    assert(!retarget(&pg)&&edit_pad==-1&&edit_slot==-1);
    select_fails=0;
    assert(retarget(&pg)&&pg.key==1&&edit_pad==1);
    fluke_edited=-1;
    fluke_bits=0;edit_pad=edit_slot=-1;pad_bank=0;current=0;
    hm_pad display;hm_default(0,&display);
    static const unsigned models[]={6,12,2};
    static const char *names[]={"trx-ch","trx-b2","trx-xt"};
    for(unsigned i=0;i<3;i++){
        display.model=models[i];for(unsigned j=0;j<8;j++)display.param[j]=64;
        write_pad(pads[0],&display);capture_ui(names[i]);
    }
    shifted=1;capture_ui("shift-trx-xt");shifted=0;
    pad_bank=1;bank_slot=0;capture_ui("pad-trx-xt");pad_bank=0;
    for(unsigned m=0;m<HM_MODELS;m++){
        unsigned used=0;for(unsigned i=0;i<8;i++)if(i!=5){unsigned slot=ui_param(m,i);assert(slot<8&&!(used&(1u<<slot)));used|=1u<<slot;}
        display.model=m;display.level=127;display.filter=31;display.choke=15;display.srr=15;
        for(unsigned j=0;j<8;j++)display.param[j]=127;
        char filename[64];
        write_pad(pads[0],&display);
        snprintf(filename,sizeof filename,"%02u-main-max",m);page();capture_ui(filename);
        shifted=1;
        snprintf(filename,sizeof filename,"%02u-shift-max",m);page();capture_ui(filename);
        shifted=0;pad_bank=1;
        snprintf(filename,sizeof filename,"%02u-pad-max",m);page();capture_ui(filename);
        pad_bank=0;
        display.level=display.filter=display.choke=display.srr=0;
        memset(display.param,0,sizeof display.param);write_pad(pads[0],&display);
        snprintf(filename,sizeof filename,"%02u-main-min",m);page();capture_ui(filename);
        shifted=1;
        snprintf(filename,sizeof filename,"%02u-shift-min",m);page();capture_ui(filename);
        shifted=0;pad_bank=1;
        snprintf(filename,sizeof filename,"%02u-pad-min",m);page();capture_ui(filename);
        pad_bank=0;
    }
    // All models: Shift+green edits level only, preserves all eight stored parameters.
    for(unsigned m=0;m<HM_MODELS;m++){
        hm_default(0,&display);display.model=m;display.level=100;display.choke=15;display.srr=15;
        for(unsigned j=0;j<8;j++)display.param[j]=(unsigned char)(j*9);
        write_pad(pads[0],&display);opus_page_now(&pg);hm_pad got;
        assert(page_turn(&pg,5,1));assert(read_pad(pads[0],&got));
        assert(got.level==101&&!memcmp(got.param,display.param,8));
        assert(page_key(&pg,0x3c,1)&&page_key(&pg,0x3c,0));
        assert(page_key(&pg,0x3d,1)&&page_key(&pg,0x3d,0));
        assert(read_pad(pads[0],&got)&&!got.choke&&!got.srr&&got.model==m);
        assert(group(pads[0],0)==0);
    }
    display.model=12;display.level=100;display.filter=16;display.srr=display.choke=0;
    for(unsigned j=0;j<8;j++)display.param[j]=64;
    write_pad(pads[0],&display);pad_bank=1;capture_ui("pad-trx-b2");pad_bank=0;
    puts("Native UI: black RGB565 on 320/376/400, grey keyboard, still restore, palette-only fallback; FLUKE Hold, duplicate pushes, Shift/FN, page exit, slot-invalidated edit and 33-model level/choke/SRR wrap passed.");
}

// Compare cached native render with the original per-block decode contract,
// including repeated values, malformed words, null params, model changes,
// muted gain and pitch endpoints. Both pools receive the identical triggers.
static void cache_regression(void){
    hm_pool *reference=hm_init(calloc(1,hm_size()));assert(reference);
    struct native_voice voice;
    int32_t block[HM_BLOCK];short actual[128], expected[128], words[8];
    for(unsigned m=0;m<HM_MODELS;m++){
        assert(hm_init(pool));assert(hm_init(reference));
        hm_pad p,live;
        hm_default(0,&p);p.model=m;p.level=100;
        for(unsigned j=0;j<8;j++)p.param[j]=(unsigned char)((m*17+j*31)%128);
        memset(words,0,sizeof words);write_pad(words,&p);
        engine.init(&voice,0);engine.note_key(&voice,words,0,127);
        p.choke=0;assert(hm_trigger(reference,0,0,&p,127));
        int previous=0;
        for(unsigned b=0;b<160;b++){
            if(b==12){p.level=0;write_pad(words,&p);}
            if(b==17){p.param[1]=(p.param[1]+35)%128;write_pad(words,&p);}
            if(b==23){p.level=127;write_pad(words,&p);}
            if(b==36)words[7]=7;
            if(b==40)words[7]=1;
            if(b==60){p.filter=0;p.srr=15;write_pad(words,&p);}
            if(b==75){p.model=(m+1)%HM_MODELS;write_pad(words,&p);}
            if(b==80){p.model=m;p.level=33;write_pad(words,&p);}
            if(b==110){p.level=0;write_pad(words,&p);engine.choke(&voice);hm_choke(reference,0);}
            const short *par=(b==31||b==32)?NULL:words;
            const unsigned ratio=b<60?65536:b<75?8192:524288;
            assert(engine.finished(&voice)==hm_finished(reference,0));
            engine.render(&voice,actual,par,&ratio);
            if(hm_finished(reference,0))memset(expected,0,sizeof expected);
            else {
                int valid=read_pad(par,&live);if(valid)live.choke=0;
                hm_render_pitch(reference,0,valid?&live:NULL,ratio,block);
                for(unsigned j=0;j<HM_BLOCK;j++){
                    int next=block[j]>>16;
                    expected[2*j]=(short)((previous+next)>>1);
                    expected[2*j+1]=(short)next;previous=next;
                }
            }
            assert(!memcmp(expected,actual,sizeof actual));
        }
        assert(engine.finished(&voice));
    }
    free(reference);
    puts("Native cache regression: 33 models x 160 blocks, null/invalid words, live level/filter/SRR, pitch limits, muted choke: bit-identical.");
}
static void companion_regression(void){
    short signal[128], pcm[6*64];
    for(int i=0;i<128;i++)signal[i]=20000;
    stem_enable(1);
    for(unsigned i=0;i<8;i++){stem_learn(i);stem_learn(i);}
    for(unsigned i=0;i<6;i++)assert(hits_stem_pad(learned_map,i)==i);
    assert(!stem_block(3,HITS_STEM_DYNAMIC,pcm));
    stem_capture(0,0,signal);stem_capture(0,0,signal);stem_capture(0,1,signal);
    assert(stem_block(3,HITS_STEM_DYNAMIC,pcm));
    for(unsigned i=0;i<64;i++){assert(pcm[i]==32767);assert(pcm[64+i]==20000);}
    assert(!stem_block(HITS_STEM_MASK,HITS_STEM_DYNAMIC,pcm));
    for(unsigned lane=0;lane<6;lane++){
        for(unsigned i=0;i<128;i++)signal[i]=(short)(1000*(lane+1));
        stem_capture(0,lane,signal);
    }
    assert(stem_block(HITS_STEM_MASK,HITS_STEM_DYNAMIC,pcm));
    for(unsigned lane=0;lane<6;lane++)for(unsigned i=0;i<64;i++)assert(pcm[lane*64+i]==(short)(1000*(lane+1)));
    for(unsigned i=0;i<128;i++)signal[i]=20000;
    stem_capture(0,0,signal);stem_enable(0);stem_enable(1);stem_learn(3);
    assert(!stem_block(3,HITS_STEM_DYNAMIC,pcm));
    stem_capture(0,3,signal);assert(stem_block(1,HITS_STEM_DYNAMIC,pcm));
    assert(!stem_block(1,2,pcm));stem_capture(0,2,signal);assert(stem_block(1,2,pcm));
    // Switch slot between capture and drain: do not publish earlier sound's lanes.
    stem_capture(0,2,signal);sound_slot=1;pcm[0]=123;
    assert(!stem_block(1,2,pcm)&&pcm[0]==123);
    stem_capture(0,2,signal);assert(!stem_block(1,2,pcm));
    stem_capture(1,2,signal);assert(stem_block(1,2,pcm)&&pcm[0]==20000);
    sound_slot=0;stem_finish();stem_finish();assert(!stem_mask&&!stem_written);
    stem_enable(0);
    struct native_voice voice;engine.init(&voice,0);hm_pad p;hm_default(0,&p);
    uint16_t words[8];assert(hm_encode(&p,words));engine.note_key(&voice,(short*)words,0,127);
    assert(!stem_block(1,0,pcm));engine.render(&voice,signal,(short*)words,0);
    assert(stem_block(1,0,pcm));for(unsigned i=0;i<64;i++)assert(pcm[i]==signal[2*i+1]);
    struct hits_mod_delta mod[24]={0};mod[0].value[LEVEL]=-32767;
    mod_publish(0,mod);engine.render(&voice,signal,(short*)words,0);
    for(unsigned i=1;i<128;i++)assert(signal[i]==0);
    finish_companion_block();engine.render(&voice,signal,(short*)words,0);
    int heard=0;for(unsigned i=0;i<128;i++)heard|=signal[i]!=0;assert(heard);
    assert(mod_pitch(65536,-32767)==32768&&mod_pitch(65536,32767)==131072);
    hitsmd_kick_peak();engine.render(&voice,signal,(short*)words,0);assert(hitsmd_kick_peak()>0);
    finish_companion_block();assert(hitsmd_kick_peak()>0);finish_companion_block();assert(!hitsmd_kick_peak());
    sound_slot=1;hitsmd_kick_peak();engine.render(&voice,signal,(short*)words,0);
    assert(!hitsmd_kick_peak());sound_slot=0;
    mod_publish(-1,mod);assert(!mod_table);mod_publish(8,mod);assert(!mod_table);
    engine.init(&voice,0);stem_block(0,0,0);finish_companion_block();
    puts("HITSMD companion: six independent PCM lanes, reset, clipping, route/slot change, watchdog, FLUX mute/restore, invalid slots, pitch endpoints, slot-scoped GRIP peak passed.");
}
static void test_direct_params(void){
    // Compare the old dense and new sparse paths for every machine and pair
    // of legacy targets, including two LFOs on the same target and bipolar filter.
    struct drum_param_pair pair={{0,0},{0,0}};
    for(unsigned m=0;m<HM_MODELS;m++){
        hm_pad base;hm_default(0,&base);base.model=m;
        for(unsigned i=0;i<8;i++)base.param[i]=64;
        for(unsigned i=0;i<8;i++){
            const char *name=hm_parameter(m,i);
            assert(!strcmp(provider_label(m,TARGET_COUNT+i),name));
            hm_pad p=base;unsigned ratio=65536;
            pair=(struct drum_param_pair){{TARGET_COUNT+i,0},{32767,0}};
            direct_apply(&p,&ratio,&pair);
            assert(p.param[i]==(*name?127:64));
            for(unsigned j=0;j<8;j++)if(j!=i)assert(p.param[j]==64);
            assert(ratio==65536&&p.level==base.level&&p.filter==base.filter);
            // Both directional extremes on the stored endpoints must remain bounded.
            for(unsigned endpoint=0;endpoint<=127;endpoint+=127){
                for(int sign=-1;sign<=1;sign+=2){
                    p=base;p.param[i]=(unsigned char)endpoint;ratio=65536;
                    pair=(struct drum_param_pair){{TARGET_COUNT+i,0},{sign*32767,0}};
                    direct_apply(&p,&ratio,&pair);
                    assert(p.param[i]==(*name?(sign>0?127:0):endpoint));
                    for(unsigned j=0;j<8;j++)if(j!=i)assert(p.param[j]==64);
                }
            }
        }
        for(unsigned i=0;i<8;i++){
            const int active=*hm_parameter(m,i)!=0;
            hm_pad p=base;unsigned r=65536;
            pair=(struct drum_param_pair){{TARGET_COUNT+i,TARGET_COUNT+i},{8192,8192}};
            direct_apply(&p,&r,&pair);assert(p.param[i]==(active?96:64));
            p=base;pair=(struct drum_param_pair){{TARGET_COUNT+i,0},{-16384,0}};
            direct_apply(&p,&r,&pair);assert(p.param[i]==(active?32:64));
        }
        base.filter=16;
        hm_pad p=base;unsigned r=65536;
        pair=(struct drum_param_pair){{LOW_CUT,HIGH_CUT},{16384,16384}};
        direct_apply(&p,&r,&pair);assert(p.filter==16);
        pair=(struct drum_param_pair){{LOW_CUT,HIGH_CUT},{16384,-16384}};
        direct_apply(&p,&r,&pair);assert(p.filter==31);
        p=base;pair=(struct drum_param_pair){{LOW_CUT,0},{16384,0}};
        direct_apply(&p,&r,&pair);assert(p.filter==24);
        p=base;pair=(struct drum_param_pair){{HIGH_CUT,0},{16384,0}};
        direct_apply(&p,&r,&pair);assert(p.filter==8);
        p=base;pair=(struct drum_param_pair){{LOW_CUT,0},{-32767,0}};
        direct_apply(&p,&r,&pair);assert(p.filter==0);
        for(unsigned a=0;a<TARGET_COUNT;a++)for(unsigned b=0;b<TARGET_COUNT;b++)for(unsigned sign=0;sign<4;sign++){
            int av=(sign&1)?-24000:24000,bv=(sign&2)?-27000:27000;
            struct hits_mod_delta dense={{0}};
            dense.value[a]=(short)av;dense.value[b]=(short)clamp(dense.value[b]+bv,-32767,32767);
            pair=(struct drum_param_pair){{a,b},{av,bv}};
            hm_pad p=base,q=base;unsigned r=65536,expected=mod_pitch(r,dense.value[PITCH]);
            apply_mod(&q,&dense);direct_apply(&p,&r,&pair);
            assert(!memcmp(&p,&q,sizeof p)&&r==expected);
        }
    }
    sound_slot=0;foreign=0;current=0;hm_pad patch,original;hm_default(0,&patch);
    assert(read_pad(pads[0],&original));patch.model=12;write_pad(pads[0],&patch);
    assert(provider_model(0,0,0)==12);
    assert(provider_model(0,1,0)==-1&&current==0);
    assert(provider_model(0,1,1)>=0&&current==1);
    assert(provider_model(1,1,0)==-1);
    current=0;select_switch=1;assert(provider_model(0,1,1)==-1);select_switch=0;sound_slot=0;
    current=0;foreign=1;assert(provider_model(0,0,0)==-1);foreign=0;
    // Real native callback: direct mask, mute, restore, wrong slot and old v1 fallback.
    struct native_voice voice;short out[128];engine.init(&voice,0);
    engine.note_key(&voice,pads[0],0,127);
    struct drum_param_pair table[HM_PADS]={0};
    table[0]=(struct drum_param_pair){{LEVEL,TARGET_COUNT+3},{-32767,32767}};
    direct_publish(0,1,table);engine.render(&voice,out,pads[0],0);
    for(unsigned i=1;i<128;i++)assert(!out[i]);
    assert(voice.modded);
    finish_companion_block();engine.render(&voice,out,pads[0],0);
    assert(!voice.modded);int heard=0;for(unsigned i=0;i<128;i++)heard|=out[i]!=0;assert(heard);
    direct_publish(1,1,table);engine.render(&voice,out,pads[0],0);assert(!voice.modded);
    direct_publish(0,0,table);engine.render(&voice,out,pads[0],0);assert(!voice.modded);
    direct_publish(-1,1,table);assert(!direct_table&&!direct_mask);
    engine.init(&voice,0);finish_companion_block();write_pad(pads[0],&original);
    puts("PASS all 33 model labels, raw controls, legacy pair equivalence, slot-safe query, sparse publish and restore");
}
static void acceleration_regression(void){
    // Establish a reproducible stand-alone B2 pad with all controls in range.
    int old_current=current;hm_pad old0,old1,p,got;read_pad(pads[0],&old0);read_pad(pads[1],&old1);
    current=0;sound_slot=0;edit_pad=edit_slot=-1;pad_bank=0;bank_slot=0;shifted=fn=0;foreign=0;
    hm_default(0,&p);p.model=12;p.level=40;p.filter=16;p.srr=p.choke=0;
    for(unsigned i=0;i<8;i++)p.param[i]=40;
    write_pad(pads[0],&p);write_pad(pads[1],&p);
    struct opus_page pg;opus_page_now(&pg);hitsmd_expire();
    unsigned base_calls=speed_timer_calls;
    // Increasing burst: 1,1,2,2,2,4,4,4,4,8.
    const unsigned expected[]={41,42,44,46,48,52,56,60,64,72};
    for(unsigned n=0;n<10;n++){assert(page_turn(&pg,0,1));assert(read_pad(pads[0],&got)&&got.param[0]==expected[n]);}
    assert(speed_timer_calls==base_calls+10&&speed_timer);
    // Timeout and reversal each reset the factor.
    speed_timer();assert(page_turn(&pg,0,1));assert(read_pad(pads[0],&got)&&got.param[0]==73);
    assert(page_turn(&pg,0,-1));assert(read_pad(pads[0],&got)&&got.param[0]==72);
    // Shift+green, pad bank, model, pad and slot isolate the burst owner.
    for(unsigned n=0;n<4;n++)assert(page_turn(&pg,5,1));
    assert(read_pad(pads[0],&got)&&got.level==46&&got.param[0]==72);
    assert(page_key(&pg,0x3d,1)&&page_key(&pg,0x3d,0)); // normal white push changes SRR, not bank
    shifted=1;assert(page_key(&pg,0x3d,1)&&page_key(&pg,0x3d,0));shifted=0;
    assert(pad_bank);
    assert(page_turn(&pg,0,1));assert(read_pad(pads[0],&got)&&got.level==47);
    base_calls=speed_timer_calls;
    for(unsigned n=0;n<10;n++){assert(page_turn(&pg,2,1));assert(page_turn(&pg,3,1));}
    assert(speed_timer_calls==base_calls&&read_pad(pads[0],&got)&&got.srr==11&&got.choke==10);
    assert(page_turn(&pg,1,1));assert(read_pad(pads[0],&got)&&got.filter==17);
    for(unsigned n=0;n<4;n++)assert(page_turn(&pg,1,1));
    assert(read_pad(pads[0],&got)&&got.filter==24);
    shifted=1;assert(page_key(&pg,0x3d,1)&&page_key(&pg,0x3d,0));shifted=0;assert(!pad_bank);
    for(unsigned n=0;n<4;n++)assert(page_turn(&pg,0,1));
    current=1;opus_page_now(&pg);assert(page_turn(&pg,0,1));assert(read_pad(pads[1],&got)&&got.param[0]==41);
    // Same backing pointer but different slot must reset.
    for(unsigned n=0;n<3;n++)assert(page_turn(&pg,0,1));
    sound_slot=1;opus_page_now(&pg);assert(page_turn(&pg,0,1));assert(read_pad(pads[1],&got)&&got.param[0]==47);
    for(unsigned n=0;n<3;n++)assert(page_turn(&pg,0,1));
    read_pad(pads[1],&got);got.model=2;unsigned old_value=got.param[0];write_pad(pads[1],&got);
    assert(page_turn(&pg,0,1));assert(read_pad(pads[1],&got)&&got.param[0]==old_value+1);
    // Bounds and unassigned parameter slots are safe.
    sound_slot=0;current=0;opus_page_now(&pg);p.model=6;write_pad(pads[0],&p);
    hitsmd_expire();base_calls=speed_timer_calls;
    assert(page_turn(&pg,7,5));assert(speed_timer_calls==base_calls&&read_pad(pads[0],&got)&&got.param[7]==40);
    assert(page_turn(&pg,0,100000));assert(read_pad(pads[0],&got)&&got.param[0]==104);
    assert(page_turn(&pg,0,100000));assert(read_pad(pads[0],&got)&&got.param[0]==127);
    assert(page_turn(&pg,0,-100000));assert(read_pad(pads[0],&got)&&got.param[0]==63);
    assert(page_turn(&pg,0,-100000));assert(read_pad(pads[0],&got)&&got.param[0]==0);
    write_pad(pads[0],&old0);write_pad(pads[1],&old1);current=old_current;hitsmd_expire();
    puts("PASS encoder acceleration: burst factors, timeout, reversal, bank/pad/slot isolation, discrete controls, empty controls and bounds");
}
int main(void){
    struct opl_self self={0};assert(!opl_init(&self));
    struct native_voice voice[12];short out[128];hm_pad p;
    for(unsigned i=0;i<12;i++)engine.init(&voice[i],(int)i);
    for(unsigned i=0;i<12;i++)engine.note_key(&voice[i],pads[i],(int)i,127);
    assert(hm_active(pool)==6);
    assert(!diag_on&&!diag_l1);
    diag_setting("diagnostic",1);
    engine.render(&voice[6],out,pads[6],0);
    finish_companion_block();
    assert(diag_voices==6&&diag_voice_peak==100&&diag_block_peak==100);
    diag_panel();diag_setting("diagnostic",0);diag_panel();
    assert(!diag_on&&!diag_voice_peak&&!diag_block_peak);
    // Reset the diagnostic trial voice so the existing regressions keep their initial state.
    engine.note_key(&voice[6],pads[6],6,127);
    for(unsigned i=0;i<6;i++)assert(engine.finished(&voice[i]));
    for(unsigned i=6;i<12;i++)assert(!engine.finished(&voice[i]));
    for(unsigned i=0;i<6;i++){engine.render(&voice[i],out,pads[i],0);for(unsigned j=0;j<128;j++)assert(out[j]==0);}
    unsigned ratio=131072;int heard=0;
    for(unsigned b=0;b<10;b++){engine.render(&voice[6],out,pads[6],&ratio);for(unsigned j=0;j<128;j++)heard|=out[j]!=0;}
    assert(heard);engine.choke(&voice[6]);engine.render(&voice[6],out,pads[6],0);engine.render(&voice[6],out,pads[6],0);assert(engine.finished(&voice[6]));
    shifted=1;assert(keyboard(0x17,1));assert(current==1);assert(keyboard(0x17,0));
    current=9;shifted=0;
    struct opus_page pg;opus_page_now(&pg);short old[8];memcpy(old,pads[9],sizeof old);
    assert(engine.page_turn(&pg,0,1));assert(current==1);assert(!memcmp(old,pads[9],sizeof old));
    assert(read_pad(pads[1],&p));engine.page();
    unsigned before_level=p.level;unsigned old_model=p.model,old_choke=p.choke,old_srr=p.srr;
    assert(!keyboard(0x3c,1));assert(engine.page_key(&pg,0x3c,1));assert(engine.page_key(&pg,0x3c,1));
    shifted=1;fn=1;foreign=1;assert(keyboard(0x3c,0));foreign=0;fn=0;shifted=0;
    assert(!push_owned);assert(read_pad(pads[1],&p));assert(p.choke==((old_choke+1)&15)&&p.model==old_model&&p.srr==old_srr);
    assert(engine.page_key(&pg,0x3d,1));assert(engine.page_key(&pg,0x3d,0));assert(read_pad(pads[1],&p));assert(p.srr==((old_srr+1)&15)&&p.model==old_model&&!pad_bank);
    shifted=1;assert(engine.page_turn(&pg,5,-1));assert(read_pad(pads[1],&p));assert(p.level==before_level-1);before_level=p.level;
    assert(engine.page_key(&pg,0x3d,1));assert(engine.page_key(&pg,0x3d,0));assert(pad_bank);shifted=0;
    assert(engine.page_turn(&pg,0,-1));assert(read_pad(pads[1],&p));
    assert(p.level==before_level-1);engine.page();assert(!keyboard(0x18,1));
    assert(!keyboard(0x18,0));
    shifted=1;opus_page_now(&pg);assert(engine.page_key(&pg,0x18,1));assert(current==2);
    assert(engine.page_key(&pg,0x18,0));shifted=0;
    voice[7].pending=1;assert(!engine.finished(&voice[7]));
    engine.render(&voice[7],out,pads[7],NULL);for(unsigned j=0;j<128;j++)assert(out[j]==0);
    voice[7].pending=0;
    engine.note_key(&voice[7],NULL,7,127);assert(engine.finished(&voice[7]));
    puts("Native mock: kit/init, 12 handles / 6 active, stale silence, pending silence, render, choke, edit retarget, page bounds passed.");
    // Choke can arrive before hm_trigger publishes the native note.
    engine.init(&voice[0],0);choke_on_slot=&voice[0];
    engine.note_key(&voice[0],pads[0],0,127);
    assert(!choke_on_slot&&!engine.finished(&voice[0]));
    engine.render(&voice[0],out,pads[0],0);engine.render(&voice[0],out,pads[0],0);
    assert(engine.finished(&voice[0]));
    cache_regression();
    companion_regression();
    test_direct_params();
    ui_regression();
    acceleration_regression();
    free(pool);
    assert(fast_requests==1&&slow_requests==1);
    fast_allowed=1;assert(!opl_init(&self));assert(fast_requests==2&&slow_requests==1&&diag_l1);free(pool);
    puts("Fast pool: bounded L1 success and SDRAM fallback passed.");
}
