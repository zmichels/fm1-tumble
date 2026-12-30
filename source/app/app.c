/* Tumble's display and input adapter. The panel and audio engine are the same
 * application on the board, the scripted host, and the WebAssembly simulator. */
#include "tumble.h"
#define TK_INK RGB(14,19,24)
#define TK_MUTED RGB(152,172,183)
#define TK_EDGE RGB(41,54,62)
#define TK_DARK RGB(23,31,37)
#define TK_REC RGB(255,105,78)
static const uint16_t color4[]={RGB(255,128,92),RGB(246,202,108),RGB(124,220,193),RGB(188,166,255)};
static const char *const bank_names[]={"UNDERTOW","FIVE OVER FOUR","AFTER RAIN","LOOSE CHANGE","LOW TIDE","NIGHT BUS","DRIFTWOOD","BLANK","SNAPSHOT"};
static const char *const tone_names[]={"ROUND","FELT","SUB","KNOCK","RIM","BRUSH","CLAP","BLOCK","MIST","TICK","SAND","OPEN","GLASS","PLUCK","REED","DROP"};
static const char *const rhythm_names[]={"HAND","FOUR","BACKBEAT","OFFBEAT","POCKET","SKIP","EUCLID","WANDER","CHANCE","REPLY"};
static const char *const roots[]={"C","C#","D","EB","E","F","F#","G","AB","A","BB","B"};
static const char *const scales7[]={"MIN P","MINOR","DOR","MAJ P","MAJOR","MIXO","PHRYG"};
static const char *const part4[]={"A","B","C","D"};
static const char *const pg_names[]={"RHYTHM","PITCH","LEVELS","COLORS","MOTION","SOUND","GLOBAL","LENGTHS"};
static const char *const captions[][4]={
    {"LENGTH","HITS","SHIFT","MOTION"},{"NOTE","LENGTH","KEY","SCALE"},
    {"LEVEL A","LEVEL B","LEVEL C","LEVEL D"},{"COLOR A","COLOR B","COLOR C","COLOR D"},
    {"MOVE A","MOVE B","MOVE C","MOVE D"},{"LEVEL","COLOR","SPACE","SWING"},{"TEMPO","SWING","SPACE","PART"},
    {"LEN A","LEN B","LEN C","LEN D"}};
static uint32_t last_draw;
static char platform_notice[34];
static void numstr(char *s,int n){
    char a[12];int k=0;
    if(n<0){*s++='-';n=-n;}
    do{a[k++]=(char)('0'+n%10);n/=10;}while(n);
    while(k)*s++=a[--k];
    *s=0;
}
static void centered(int u,int v,const felucca_font_t *f,const char *val,uint16_t c){
    cv_text(u-text_w(f,val)/2,v,f,val,c);
}
static const char *const slots[]={"GROOVE 1","GROOVE 2","GROOVE 3","GROOVE 4","GROOVE 5","GROOVE 6"};
static const char *scene_name(void){return ui.source?slots[ui.source-1]:bank_names[ui.patch];}
static void groove_screen(void){
    uint32_t now=plat_ms(),lit=0,dim=0;
    const uint16_t gold=color4[1],mint=color4[2];
    cv_begin(240,240,TK_INK);
    cv_text(6,3,&FONT_B,"GROOVES",C_WHITE);
    cv_text(76,5,&FONT_XS,"BPM",TK_MUTED);
    cv_text(111,5,&FONT_XS,"KEY",TK_MUTED);
    for(int j=0;j<4;j++)centered(154+j*23,4,&FONT_XS,part4[j],color4[j]);
    char s[16];
    for(int k=0;k<TG_SLOTS;k++){
        const Program *r=grooves_get(k);
        int y=24+23*k,on=ui.slot==k;
        uint16_t fg=on?TK_INK:C_WHITE;
        cv_rect(5,y,230,21,on?mint:TK_DARK);
        numstr(s,k+1);centered(16,y+1,&FONT_B,s,fg);
        uint32_t bit=1u<<t_white[k];
        if(on)lit|=bit;
        else if(r)dim|=bit;
        if(!r){cv_text(32,y+2,&FONT_XS,"EMPTY",on?fg:TK_MUTED);continue;}
        for(int j=0;j<4;j++){
            cv_rect(32+8*j,y+6,6,9,on?TK_INK:color4[j]);
            numstr(s,r->t[j].len);centered(154+23*j,y+1,&FONT_B,s,fg);
        }
        numstr(s,r->bpm);centered(85,y+1,&FONT_B,s,fg);
        centered(119,y+1,&FONT_B,roots[r->key],fg);
    }
    int used=grooves_get(ui.slot)!=0;
    if(ui.writing){
        unsigned progress=(now-ui.save_start)*230u/TG_WRITE_MS;
        centered(120,164,&FONT_B,used?"HOLD TO REPLACE":"HOLD TO SAVE",gold);
        cv_rect(5,184,230,3,TK_EDGE);
        cv_rect(5,184,progress>230?230:progress,3,gold);
    }else if(ui.message&&(int32_t)(ui.message_end-now)>0)centered(120,164,&FONT_B,ui.message,gold);
    else if(grooves_blocked())centered(120,164,&FONT_B,"FLASH READ ONLY",gold);
    else if(ui.failed)centered(120,164,&FONT_B,"FAILED   SAVE AGAIN",gold);
    else if(ui.queued)centered(120,164,&FONT_B,ui.play?"PENDING    STOP TO WRITE":"PENDING",gold);
    else centered(120,164,&FONT_B,used?"HOLD SAVE TO REPLACE":"HOLD SAVE TO STORE",gold);
    centered(120,192,&FONT_B,"WHITE KEYS  1 - 6   SELECT",C_WHITE);
    centered(120,214,&FONT_B,used?"SEL  LOAD      HOME  BACK":"HOME  BACK",mint);
    plat_lights(ui.buttons|(1u<<B_SAVE)|(ui.play?LED_PLAY_GREEN:0)|(used?1u<<B_SEL:0),lit,0,dim,2);
    cv_blit(0,0);
}
static void panel_screen(void){
    if(ui.bank){groove_screen();return;}
    tg_view();
    const Program *r=&ui.song;
    int lane=ui.lane,page=ui.page,pos=ui.pos,tonal=page==TG_ARP,pn=tg_len(lane);
    const Track *t=&r->t[lane];const Pitch *x=&r->pitch[lane];
    int lengths=page==TG_SEQ;
    uint16_t ink=color4[lane];char s[16];
    cv_begin(240,240,TK_INK);
    cv_text(6,4,&FONT_B,scene_name(),C_WHITE);
    int u=cv_text(117,5,&FONT_XS,roots[r->key],color4[2]);
    cv_text(u+3,5,&FONT_XS,scales7[r->scale],color4[2]);
    /* Keep the current page's hints and CPU meter usable during a jam. */
    if(ui.queued)centered(183,6,&FONT_T,ui.failed?"FAILED":"PENDING",ui.failed?TK_REC:color4[1]);
    numstr(s,r->bpm);cv_text(231-text_w(&FONT_B,s),4,&FONT_B,s,C_WHITE);
    cv_rect(5,25,230,29,TK_DARK);
    cv_rect(5,25,25,29,ink);centered(17,27,&FONT_M,part4[lane],TK_INK);
    cv_text(37,27,&FONT_M,tone_names[t->sound],ink);
    cv_text(125,31,&FONT_B,rhythm_names[t->mode],C_WHITE);
    if(t->hold)cv_text(210,32,&FONT_XS,"LCK",color4[1]);
    int solo=0;
    for(int a=0;a<4;a++)solo|=r->t[a].solo;
    uint32_t lit=ui.held|(1u<<t_black[lane]),dim=0;
    for(int a=0;a<4;a++){
        const Track *v=&r->t[a];
        int y=60+a*15,muted=v->mute||(solo&&!v->solo);
        uint16_t c=muted?RGB(86,98,103):color4[a];
        if(a==lane)cv_rect(0,y,3,12,c);
        cv_text(6,y-2,&FONT_XS,v->mute?"M":v->solo?"S":part4[a],c);
        if(v->hold)cv_rect(15,y,2,10,c);
        for(int j=0;j<16;j++){
            int z=20+13*j+(j/4)*2,hit=ui.mask[a]>>j&1,acc=ui.mask[a]>>(16+j)&1;
            if(j<v->len){
                cv_rect(z,y,11,10,j%4?TK_EDGE:RGB(54,70,79));
                if(hit)cv_rect(z,y+(acc?0:3),11,acc?10:7,c);
                if(lengths&&j==v->len-1)cv_rect(z+10,y,2,10,c);
                if(pos>=0&&pos%v->len==j)cv_rect(z,y+10,11,2,C_WHITE);
            }else cv_rect(z+4,y+5,3,1,TK_EDGE);
        }
        if(pos>=0&&ui.last[a]==(unsigned)pos+1)lit|=1u<<t_black[a];
    }
    cv_rect(5,123,230,35,TK_DARK);
    if(lengths){
        /* Count off the selected part's span in dim keys, bright endpoint.
         * The sweep stays on the LCD so the endpoint does not blink. */
        for(int j=0;j<t->len-1;j++)dim|=1u<<t_white[j];
        lit|=1u<<t_white[t->len-1];
        cv_text(10,126,&FONT_XS,"WHITE KEYS",TK_MUTED);
        cv_text(91,126,&FONT_XS,t->hold?"UNLOCK TO RESIZE":"SET LAST STEP",ink);
        cv_text(10,140,&FONT_XS,"HOLD SEQ",TK_MUTED);
        cv_text(91,140,&FONT_XS,"JUMBLE UNLOCKED",ui.seq_arm?TK_REC:C_WHITE);
        if(ui.seq_arm){
            unsigned elapsed=plat_ms()-ui.seq_start;
            if(elapsed>TG_JUMBLE_MS)elapsed=TG_JUMBLE_MS;
            cv_rect(5,156,(int)(230u*elapsed/TG_JUMBLE_MS),3,TK_REC);
        }
    }else{
        cv_text(8,133,&FONT_XS,x->enabled?"P":"-",x->enabled?ink:TK_MUTED);
        for(int j=0;j<16;j++){
            int z=20+13*j+(j/4)*2;
            if(j<pn){
                int h=14+x->notes[j]*3/2;
                cv_rect(z,151-h,11,h,x->enabled?ink:TK_EDGE);
                if(x->pins>>j&1)cv_rect(z,126,11,3,color4[1]);
                if(pos>=0&&pos%pn==j)cv_rect(z,153,11,3,C_WHITE);
            }
            int n=tonal?pn:t->len;
            if(j<n){
                int flag=tonal?(x->pins>>j&1):(ui.mask[lane]>>j&1);
                if(flag)lit|=1u<<t_white[j];
                else if(tonal||j%4==0)dim|=1u<<t_white[j];
                if(pos>=0&&pos%n==j&&!(ui.held>>t_white[j]&1))lit^=1u<<t_white[j];
            }
        }
    }
    if(t->mute)lit|=1u<<t_black[4];
    if(t->hold)lit|=1u<<t_black[8];
    if(t->solo)lit|=1u<<t_black[9];
    uint32_t btn=ui.buttons|(1u<<t_pages[page])|(ui.play?LED_PLAY_GREEN:0)|((ui.arm||ui.left)?1u<<B_REC:0);
    plat_lights(btn,lit,0,dim,2);
    cv_text(5,163,&FONT_B,pg_names[page],ink);
    if(ui.save_arm){
        cv_text(81,163,&FONT_B,"HOLD FOR GROOVES",color4[1]);
        unsigned w=(plat_ms()-ui.save_start)*150u/TG_OPEN_MS;
        cv_rect(81,181,w>150?150:w,2,color4[1]);
    }else if(ui.arm)cv_text(81,163,&FONT_B,"REC   TURN KNOB 1",TK_REC);
    else if(ui.left){
        cv_text(81,163,&FONT_B,"RECORDING",TK_REC);numstr(s,ui.left);cv_text(184,163,&FONT_B,s,C_WHITE);
    }else if(ui.message&&(int32_t)(ui.message_end-plat_ms())>0)cv_text(81,163,&FONT_B,ui.message,color4[1]);
    else if(lengths){
        cv_text(81,164,&FONT_XS,"FOCUS",TK_MUTED);
        cv_text(116,163,&FONT_B,part4[lane],ink);
        cv_text(148,164,&FONT_XS,"HITS",TK_MUTED);
        numstr(s,t->hits);cv_text(174,163,&FONT_B,s,C_WHITE);
    }
    else if(page==TG_GLO){
        cv_text(80,164,&FONT_XS,"CPU",TK_MUTED);numstr(s,(int)plat_cpu_pct());cv_text(105,164,&FONT_XS,s,C_WHITE);
        cv_text(140,164,&FONT_XS,"XRUN",TK_MUTED);numstr(s,clamp((int)plat_xruns(),0,99999));cv_text(175,164,&FONT_XS,s,C_WHITE);
    }else{
        cv_text(92,164,&FONT_XS,"SEL",TK_MUTED);
        cv_text(116,164,&FONT_XS,tonal?(x->enabled?"BYPASS":"ENABLE"):"CATCH",C_WHITE);
        cv_text(176,164,&FONT_XS,x->enabled?"PITCH":"OFF",x->enabled?ink:TK_MUTED);
        numstr(s,pn);cv_text(219,164,&FONT_XS,s,TK_MUTED);
    }
    for(int i=0;i<4;i++){
        const Track *a=&r->t[i];
        int vals[4]={t->len,t->hits,t->rotate,t->motion};
        int mix[4]={t->level,t->color,r->space,r->swing};
        int globals[4]={r->bpm,r->swing,r->space,lane};
        const char *v=s;
        int across=lengths||(page>=TG_EDIT&&page<=TG_LFO);
        int k=30+i*60;
        cv_rect(k-26,186,52,50,TK_DARK);
        static const char *const locked[4]={"A LOCK","B LOCK","C LOCK","D LOCK"};
        const char *cap=lengths&&a->hold?locked[i]:captions[page][i];
        centered(k,188,&FONT_XS,cap,across?color4[i]:TK_MUTED);
        if(lengths){
            numstr(s,a->len);
            if(i==lane)cv_rect(k-26,234,52,2,ink);
        }else if(tonal){
            if(!i){
                int m=tg_note(ui.wheel);const char *q=roots[m%12];int j=0;while(*q)s[j++]=*q++;
                numstr(s+j,m/12-1);
            }else if(i==1){if(!x->length)v="LINK";else numstr(s,pn);}
            else v=i==2?roots[r->key]:scales7[r->scale];
        }else if(page==TG_GLO&&i==3)v=part4[lane];
        else numstr(s,page==TG_HOME?vals[i]:page==TG_FX?mix[i]:page==TG_GLO?globals[i]:page==TG_EDIT?a->level:page==TG_ENV?a->color:a->motion);
        centered(k,text_w(&FONT_M,v)>48?209:205,text_w(&FONT_M,v)>48?&FONT_B:&FONT_M,v,C_WHITE);
    }
    cv_blit(0,0);
}
void app_init(void){tg_init();last_draw=0;}
void app_render(int32_t *lr,uint32_t n,uint32_t master_q12){tg_audio(lr,n,master_q12);}
void app_panic(void){tg_panic();}
void app_ui_init(void){touch_on(1);panel_screen();}
void app_say(const char *a,const char *b){
    int n=0;while(a&&*a&&n<18)platform_notice[n++]=*a++;
    if(b&&*b)platform_notice[n++]=' ';
    while(b&&*b&&n<19)platform_notice[n++]=*b++;
    platform_notice[n]=0;ui.message=platform_notice;ui.message_end=plat_ms()+900;
    if(ann_on())ann_say(platform_notice,0,ANN_NOW);
}
void app_input_only(void){
    uint32_t packet;
    for(int i=0;i<64&&plat_midi_in(&packet,0);i++){}
    unsigned char vel[27];int m[NE];
    touch_poll();
    for(int i=0;i<27;i++)vel[i]=touch_vel(i);
    for(int i=0;i<NE;i++)m[i]=plat_enc(i);
    tg_input(plat_buttons(),touch_keys(),vel,m);
}
/* Speak a snapshot only on a screen reader's WHERE request. Keep the
 * text and the occasional conversion work off the audio interrupt. */
static void tg_words(char *out,const char *s){
    int n=0;
    while(out[n])n++;
    if(n&&n<190)out[n++]=' ';
    while(*s&&n<190)out[n++]=*s++;
    out[n]=0;
}
static void tg_field(char *out,const char *label,int value){
    char n[16];numstr(n,value);
    tg_words(out,label);tg_words(out,n);
}
static void tg_announce(void){
    char msg[192]={0};
    int i=ui.lane;
    const Track *t=&ui.song.t[i];
    const Pitch *x=&ui.song.pitch[i];
    if(ui.failed)tg_words(msg,"FAILED");
    else if(ui.queued)tg_words(msg,"PENDING");
    if(ui.bank){
        tg_words(msg,slots[ui.slot]);
        tg_words(msg,grooves_get(ui.slot)?"OCCUPIED":"EMPTY");
        tg_words(msg,ui.play?"PLAY":"STOP");
        if(grooves_blocked())tg_words(msg,"READ ONLY");
        if(ui.message&&(int32_t)(ui.message_end-plat_ms())>0)tg_words(msg,ui.message);
        tg_field(msg,"SLOTS",grooves_mask());
        tg_field(msg,"CPU",clamp((int)plat_cpu_pct(),0,9999));
        tg_field(msg,"XRUN",clamp((int)plat_xruns(),0,99999999));
        ann_say(msg,0,ANN_NOW);return;
    }
    tg_words(msg,pg_names[ui.page]);
    tg_words(msg,scene_name());
    tg_words(msg,ui.play?"PLAY":"STOP");
    tg_words(msg,part4[i]);
    tg_words(msg,tone_names[t->sound]);
    tg_words(msg,rhythm_names[t->mode]);
    tg_field(msg,"LEN",t->len);
    tg_field(msg,"HITS",t->hits);
    tg_field(msg,"PITCH",x->enabled?tg_len(i):0);
    tg_field(msg,"PINS",x->pins);
    tg_field(msg,"FIRST",x->notes[0]);
    tg_field(msg,"NEXT",x->notes[1]);
    tg_field(msg,"REC",ui.arm?-1:ui.left);
    if(ui.page==TG_SEQ){
        for(int j=0;j<4;j++){
            tg_field(msg,part4[j],ui.song.t[j].len);
            if(ui.song.t[j].hold)tg_words(msg,"LOCK");
        }
    }
    tg_field(msg,"CPU",clamp((int)plat_cpu_pct(),0,9999));
    tg_field(msg,"XRUN",clamp((int)plat_xruns(),0,99999999));
    ann_say(msg,0,ANN_NOW);
}
void app_frame(void){
    app_input_only();
    tg_flush_if_idle();
    uint32_t now=plat_ms();
    if(now-last_draw>=34u||!last_draw){panel_screen();last_draw=now;}
    if(ann_on()&&ann_where())tg_announce();
    ann_tick(now);
}
#ifdef PLAT_HOST
int app_expect(const char *what,int *got){
    const Track *t=&ui.song.t[ui.lane];const Pitch *x=&ui.song.pitch[ui.lane];
#define EXPECT(s,v) if(!strcmp(what,s)){*got=v;return 1;}
    EXPECT("queued",ui.queued) EXPECT("failed",ui.failed)
    EXPECT("bank",ui.bank) EXPECT("slot",ui.slot) EXPECT("slots",grooves_mask())
    EXPECT("source",ui.source) EXPECT("blocked",grooves_blocked())
    EXPECT("running",ui.play) EXPECT("page",ui.page) EXPECT("lane",ui.lane) EXPECT("patch",ui.patch)
    EXPECT("mode",t->mode) EXPECT("sound",t->sound) EXPECT("length",t->len) EXPECT("hits",t->hits)
    EXPECT("solo",t->solo) EXPECT("muted",t->mute) EXPECT("locked",t->hold)
    EXPECT("pitch",x->enabled) EXPECT("plen",tg_len(ui.lane)) EXPECT("pins",x->pins)
    EXPECT("n0",x->notes[0]) EXPECT("n1",x->notes[1]) EXPECT("n2",x->notes[2])
    EXPECT("arm",ui.arm) EXPECT("left",ui.left) EXPECT("wheel",ui.wheel)
    EXPECT("mask",t->mask) EXPECT("accents",t->accents) EXPECT("key",ui.song.key) EXPECT("scale",ui.song.scale)
    EXPECT("saved",ui.has_save) EXPECT("bpm",ui.song.bpm) EXPECT("lev",t->level) EXPECT("color",t->color)
    EXPECT("swing",ui.song.swing) EXPECT("space",ui.song.space) EXPECT("motion",t->motion)
    EXPECT("shift",t->rotate)
    int locks=0;
    for(int i=0;i<4;i++)locks|=ui.song.t[i].hold<<i;
    EXPECT("lockmask",locks) EXPECT("seqarm",ui.seq_arm) EXPECT("jumbles",ui.jumbles)
    EXPECT("lenA",ui.song.t[0].len) EXPECT("lenB",ui.song.t[1].len)
    EXPECT("lenC",ui.song.t[2].len) EXPECT("lenD",ui.song.t[3].len)
    EXPECT("hitA",ui.song.t[0].hits) EXPECT("hitB",ui.song.t[1].hits)
    EXPECT("hitC",ui.song.t[2].hits) EXPECT("hitD",ui.song.t[3].hits)
#undef EXPECT
    return 0;
}
#endif
#ifdef PLAT_WEB
#undef __attribute__
__attribute__((used,visibility("default"))) int *tumble_info(void){
    static int a[21];
    const Track *t=&ui.song.t[ui.lane];const Pitch *x=&ui.song.pitch[ui.lane];
    a[0]=ui.page;a[1]=ui.patch;a[2]=ui.play;a[3]=ui.lane;a[4]=t->sound;a[5]=t->mode;
    a[6]=ui.pos;a[7]=x->enabled;a[8]=ui.arm;a[9]=ui.left;a[10]=ui.wheel;
    a[11]=t->len;a[12]=tg_len(ui.lane);a[13]=x->pins;a[14]=a[15]=0;
    for(int i=0;i<4;i++){a[14]|=ui.song.t[i].mute<<i;a[15]|=ui.song.t[i].hold<<i;}
    a[16]=ui.bank;a[17]=ui.slot;a[18]=grooves_mask();a[19]=ui.source;a[20]=grooves_blocked();
    return a;
}
#endif
