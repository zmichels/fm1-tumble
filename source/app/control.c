/* Same sample clock on device and simulator. Only the audio interrupt touches
 * the voices. UI operations work on a local copy and publish a whole recipe.
 * During a pitch pass the clock owns the selected note array until it is read
 * back under a short interrupt lock. No drawing or pattern search under lock. */
#include "tumble.h"
#include "bank.h"
#include "clock.c"
#ifdef PLAT_HOST
#include <string.h>
#else
extern void *memcpy(void *,const void *,unsigned);
extern void *memset(void *,int,unsigned);
#endif

TPanel ui;
const uint8_t t_white[16]=PLAT_WHITE_KEYS,t_black[11]=PLAT_BLACK_KEYS;
const uint8_t t_pages[TG_PAGES]={B_HOME,B_ARP,B_EDIT,B_ENV,B_LFO,B_FX,B_GLO,B_SEQ};
#define U ui.song
#define L ui.lane
#define TR U.t[L]
#define PX U.pitch[L]
enum { TM_SOUND=1,TM_RHYTHM=2,TM_LENGTH=4,TM_ALL=7,TM_CATCH=8 };
typedef struct {Program song;int patch,source;} Snap;
enum { DEPTH=32 };
static PLAT_POOL Snap history[DEPTH];
static Snap saved;
static Program quick;
static int start,nundo,nredo,group,dirty,taking;
static uint32_t group_until,preview_end,held_at[16];
static unsigned pending,rand_state,serial;
static volatile unsigned audition[4],last_hit[4];
static volatile int preview_note[4];
static int wrap(int x,int n){return (x%n+n)%n;}
static int rnd(int n){return (int)(draw(&rand_state)%(unsigned)n);}
static int width(void){return scales[U.scale][0];}
static void show(const char *s){ui.message=s;ui.message_end=plat_ms()+850;}
static void publish(void){
    if(!dirty)return;
    uint32_t f=plat_lock();p=U;plat_unlock(f);dirty=0;
}
static void stop_gesture(void){
    if(taking||ui.preview){
        uint32_t f=plat_lock();
        if(taking)PX=p.pitch[L];
        gesture(-1,0,0);plat_unlock(f);
    }
    ui.arm=ui.left=ui.preview=taking=0;
}
static void remember(int tag){
    stop_gesture();
    uint32_t now=plat_ms();
    if(!tag||tag!=group||(int32_t)(now-group_until)>=0){
        if(nundo==DEPTH){start=(start+1)%DEPTH;nundo--;}
        Snap *s=&history[(start+nundo++)%DEPTH];
        s->song=U;s->patch=ui.patch;s->source=ui.source;
        nredo=0;
    }
    group=tag;group_until=now+380;ui.message_end=0;dirty=1;
}
static void reverse_edit(int redo){
    stop_gesture();group=0;
    if(!(redo?nredo:nundo)){show(redo?"NO REDO":"NO UNDO");return;}
    if(!redo){nundo--;nredo++;}
    Snap *s=&history[(start+nundo)%DEPTH];
    for(int i=0;i<4;i++){
        Track tmp=U.t[i];U.t[i]=s->song.t[i];s->song.t[i]=tmp;
        Pitch x=U.pitch[i];U.pitch[i]=s->song.pitch[i];s->song.pitch[i]=x;
    }
#define EXCHANGE(a,b) do{int tmp=a;a=b;b=tmp;}while(0)
    EXCHANGE(U.bpm,s->song.bpm);EXCHANGE(U.swing,s->song.swing);
    EXCHANGE(U.space,s->song.space);EXCHANGE(U.volume,s->song.volume);
    EXCHANGE(U.key,s->song.key);EXCHANGE(U.scale,s->song.scale);EXCHANGE(ui.patch,s->patch);EXCHANGE(ui.source,s->source);
#undef EXCHANGE
    if(redo){nundo++;nredo--;}
    dirty=1;ui.wheel=0;pending=0;show(redo?"REDO":"UNDO");
}
static void load_scene(int ix){
    ui.patch=ix;ui.source=0;
    if(ix==8)U=saved.song;
    else memcpy(&U,factory[ix],sizeof U);
    L=3;pending=0;ui.wheel=0;dirty=1;group=0;
}
void tg_init(void){
    memset(&ui,0,sizeof ui);
    rand_state=0xa882dfu;serial=0;ui.pos=-1;group=nundo=nredo=start=taking=pending=0;
    for(int i=0;i<4;i++){preview_note[i]=99;last_hit[i]=audition[i]=0;}
    grooves_init();
    const Program *restored=grooves_get(TG_SLOTS);
    if(restored){saved.song=*restored;ui.has_save=1;}
    load_scene(ui.has_save?8:0);p=U;dirty=0;init();
}
static void play(int on){
    stop_gesture();publish();
    uint32_t f=plat_lock();transport(on);plat_unlock(f);
    ui.play=on;ui.pos=-1;group=0;
}
void tg_panic(void){ui.seq_arm=ui.bank=ui.save_arm=ui.writing=0;pending=0;play(0);for(int i=0;i<4;i++){audition[i]=0;preview_note[i]=99;}}
int tg_note(int d){return note_for(TR.sound,d);}
static void focus(int i){
    if(i!=L){stop_gesture();pending=0;ui.wheel=0;group=0;L=i;ui.message_end=0;}
}
static void capture(int i,int lock){
    publish();Track *t=&U.t[i];
    unsigned a=peek(i,ui.pos);
    t->mask=a&65535;t->accents=a>>16;t->hold=lock;
    if(!t->mode||!lock)t->rotate=0;
    if(!lock){t->mode=0;t->motion=0;t->hits=count(t->mask);}
    dirty=1;
}
static int preset_hits(int m,int n){
    const unsigned masks[]={0,0x1111,0x1010,0x4444,0x1441,0x2949};
    int k=count(masks[m]&bits(n));return k?k:1;
}
static void mode_set(int i,int m){
    if(!m){capture(i,0);return;}
    Track *t=&U.t[i];
    t->mode=m;t->rotate=0;t->seed=rnd(10000000);
    if(m<=5)t->hits=preset_hits(m,t->len);
    else if(!t->hits||t->hits>=t->len)t->hits=clamp((t->len*(i==2?56:29)+50)/100,1,t->len);
    t->motion=m==7?50:m==8?46:0;
    dirty=1;
}
static void resize_track(Track *t,int n){
    t->rotate%=n;
    if(!t->mode)t->hits=count(t->mask&bits(n));
    else if(t->mode<=5&&t->hits==preset_hits(t->mode,t->len))t->hits=preset_hits(t->mode,n);
    else t->hits=clamp((t->hits*n+t->len/2)/t->len,t->hits!=0,n);
    t->len=n;dirty=1;
}
/* All direct length gestures share the same resize law. A turn against the
 * limit or a locked part must leave both the music and undo history alone. */
static void set_length(int lane,int length,int tag){
    Track *t=&U.t[lane];
    if(t->hold){
        static const char *const msg[]={"A LOCKED","B LOCKED","C LOCKED","D LOCKED"};
        show(msg[lane]);return;
    }
    length=clamp(length,1,16);
    if(t->len==length)return;
    remember(tag);
    resize_track(t,length);
}
static void hits_set(int n){
    if(!TR.mode){
        capture(L,0);
        while(count(TR.mask)<n){
            int best=0,maxdist=0;
            for(int j=0;j<TR.len;j++){
                int d=TR.len;
                for(int k=0;k<TR.len;k++)if(TR.mask>>k&1){
                    int diff=k>j?k-j:j-k;
                    if(diff>TR.len-diff)diff=TR.len-diff;
                    if(diff<d)d=diff;
                }
                if(d>maxdist){maxdist=d;best=j;}
            }
            TR.mask|=1<<best;
        }
        for(int j=TR.len-1;count(TR.mask)>n;j--)TR.mask&=~(1<<j);
        TR.accents&=TR.mask;
    }
    TR.hits=n;dirty=1;
}
static int pick_other(const uint8_t *v,int n,int val){
    int a=rnd(n);
    for(int k=0;k<n;k++)if(v[(a+k)%n]!=val)return v[(a+k)%n];
    return val;
}
static void shuffle(int kind,int one){
    static const uint8_t lens[][11]={{8,12,16,16,16,16,14},{8,12,14,16,16,16},{5,7,8,9,11,12,13,14,15,16,16}};
    static const uint8_t choices[][8]={{1,4,4,5,6,6,7},{2,2,5,6,7,8,9},{3,5,6,6,7,8,8,9},{4,6,7,7,8,9,9}};
    static const uint8_t density[]={18,12,42,11},range[]={12,29,39,42};
    int did=0;
    for(int i=0;i<4;i++){
        Track *t=&U.t[i];
        if(t->hold||(one&&i!=L))continue;
        if(!did++)remember(0);
        int f=t->sound/4;
        if(kind&TM_SOUND){t->sound=f*4+(t->sound+1+rnd(3))%4;t->color=23+rnd(66);}
        if(kind&TM_LENGTH)resize_track(t,pick_other(lens[f<2?f:2],f==0?7:f==1?6:11,t->len));
        if(kind&TM_RHYTHM){
            mode_set(i,pick_other(choices[f],f==2?8:7,t->mode));
            if(t->mode>=6){
                t->hits=clamp((t->len*(density[f]+rnd(20))+50)/100,1,t->len);
                t->rotate=!f||t->mode==9?0:rnd(t->len);
                if(t->mode!=9)t->motion=rnd(range[f])+(t->mode>6?20:0);
            }
        }
        if(kind==TM_CATCH)capture(i,0);
    }
#ifdef PLAT_HOST
    if(did&&kind==TM_ALL)ui.jumbles++;
#endif
    show(!did?"LOCKED":one?"NEW PART":kind==TM_CATCH?"CAUGHT":kind==TM_SOUND?"SOUNDS":kind==TM_RHYTHM?"RHYTHMS":kind==TM_LENGTH?"LENGTHS":"JUMBLE");
}
static int free_notes(void){return (bits(tg_len(L))&~PX.pins)!=0;}
static void roll(void){
    if(!free_notes()){show("ALL PINNED");return;}
    remember(0);publish();
    const int roots[]={0,0,-2,2};
    int n=tg_len(L),base=ui.pos<0?0:ui.pos,prev=roots[rnd(4)];
    base-=base%n;
    int changed=0,first=-1;
    for(int pass=1;pass>=0;pass--)for(int j=0;j<n;j++){
        int hit=(peek(L,base+j)>>((base+j)%TR.len))&1;
        if(hit!=pass)continue;
        if(!(PX.pins>>j&1)){
            int dir=prev>2?-1:prev< -2?1:0;
            int opts[]={-2,-1,-1,0,1,1,2,dir,dir};
            int d=prev+opts[rnd(9)];
            if(d>width()||d< -width())d=0;
            if(first<0)first=j;
            if(pass&&PX.notes[j]!=d)changed=1;
            PX.notes[j]=d;
        }
        prev=PX.notes[j];
    }
    if(!changed&&first>=0)PX.notes[first]=p.pitch[L].notes[first]?0:2;
    PX.enabled=1;dirty=1;show("NOTES ROLLED");
}
static void edit_step(int j,int accent){
    if(TR.hold){show("LOCKED");return;}
    if(j>=TR.len){show("PAST END");return;}
    remember(0);capture(L,0);
    int b=1<<j;
    if(accent){TR.mask|=b;TR.accents^=b;show(TR.accents&b?"ACCENT":"NORMAL");}
    else {TR.mask^=b;TR.accents&=TR.mask;}
    TR.hits=count(TR.mask);
    if(!ui.play&&(TR.mask&b)){
        if(PX.enabled)preview_note[L]=PX.notes[j%tg_len(L)];
        else audition[L]=105;
    }
}
static void pitch_wheel(int delta,unsigned keys){
    int bound=width(),writes=0;
    for(int i=0;i<tg_len(L);i++)if(keys>>t_white[i]&1){
        if(!writes++)remember(100+i);
        pending&=~(1u<<i);
        ui.wheel=PX.notes[i]=clamp(PX.notes[i]+delta,-bound,bound);
        PX.enabled=1;PX.pins|=1<<i;
        if(!ui.play)preview_note[L]=ui.wheel;
    }
    if(writes)return;
    ui.wheel=clamp(ui.wheel+delta,-bound,bound);
    if(ui.arm){
        remember(0);PX.enabled=1;publish();taking=1;
        if(++serial>1000000)serial=1;
    }
    if(ui.play){
        uint32_t f=plat_lock();
        gesture(L,ui.wheel,taking?(int)serial:0);
        ui.left=steps_left();
        plat_unlock(f);
        if(!taking){preview_end=plat_ms()+380;ui.preview=1;}
    }else preview_note[L]=ui.wheel;
}
static void knob(int i,int m,unsigned keys){
    if(ui.page==TG_SEQ){set_length(i,U.t[i].len+m,32+i);return;}
    if(ui.page==TG_HOME&&!i){set_length(L,TR.len+m,4);return;}
    if(ui.page==TG_ARP&&!i){pitch_wheel(m,keys);return;}
    if(ui.page==TG_GLO&&i==3){focus(wrap(L+m,4));return;}
    if((ui.page==TG_HOME&&TR.hold)||(ui.page==TG_LFO&&U.t[i].hold)){show("LOCKED");return;}
    if((ui.page==TG_HOME&&i==3&&!TR.mode)||(ui.page==TG_LFO&&!U.t[i].mode)){show("HAND PATTERN");return;}
    remember(4+4*ui.page+i);
    #define ADJUST(x) x=clamp(x+3*m,0,100)
    switch(ui.page){
    case TG_HOME:
        if(i==1)hits_set(clamp(TR.hits+m,0,TR.len));
        if(i==2)TR.rotate=wrap(TR.rotate+m,TR.len);
        if(i==3){ADJUST(TR.motion);}
        break;
    case TG_ARP:
        if(i==1)PX.length=clamp(PX.length+m,0,16);
        if(i==2)U.key=wrap(U.key+m,12);
        if(i==3){
            int old=width();U.scale=wrap(U.scale+m,7);
            int w=width();
            if(old!=w)for(int a=0;a<4;a++)for(int j=0;j<16;j++){
                int d=U.pitch[a].notes[j];
                U.pitch[a].notes[j]=(w*d+(d<0?-old:old)/2)/old;
            }
            ui.wheel=clamp(ui.wheel,-w,w);
        }
        break;
    case TG_EDIT:ADJUST(U.t[i].level);break;
    case TG_ENV:ADJUST(U.t[i].color);break;
    case TG_LFO:ADJUST(U.t[i].motion);break;
    case TG_FX:
        if(!i){ADJUST(TR.level);}
        if(i==1){ADJUST(TR.color);}
        if(i==2){ADJUST(U.space);}
        if(i==3){ADJUST(U.swing);}
        break;
    case TG_GLO:
        if(!i)U.bpm=clamp(U.bpm+m,55,178);
        if(i==1){ADJUST(U.swing);}
        if(i==2){ADJUST(U.space);}
        break;
    }
    #undef ADJUST
}
static void black(int k,int vel){
    if(k<4){focus(k);audition[k]=clamp(vel,1,127);return;}
    if(k==4){remember(0);TR.mute^=1;show(TR.mute?"MUTE":"UNMUTE");}
    if(k>=5&&k<=7)shuffle(1<<(k-5),0);
    if(k==8){
        remember(0);
        if(TR.hold)TR.hold=0;else capture(L,1);
        show(TR.hold?"LOCKED":"UNLOCKED");
    }
    if(k==9){remember(0);TR.solo^=1;show(TR.solo?"SOLO":"SOLO OFF");}
    if(k==10)roll();
}
/* A tap captures the program at key-down. Only commit the temporary
 * snapshot when the gesture resolves as a tap. Opening the bank leaves the
 * old snapshot intact. Entering it and writing require separate presses. */
static void queue_groove(int index,const Program *program){
    if(grooves_queue(index,program)){
        show(grooves_blocked()?"READ ONLY":"SAVE FAILED");return;
    }
    ui.queued=1;ui.failed=0;ui.quiet_since=plat_ms();
    show(ui.play?"PENDING   STOP":"PENDING");
}
/* Only a deliberate save requests a commit. Wait for playback, tails and
 * panel input to settle. Coalesce all requested destinations into one erase.
 * A failed attempt is never retried on every frame. */
void tg_flush_if_idle(void){
    if(!ui.queued||ui.play||ui.failed||ui.held||ui.buttons||
       plat_ms()-ui.quiet_since<TG_IDLE_MS)return;
    if(grooves_flush()){
        ui.failed=1;show("SAVE FAILED");
    }else{
        ui.queued=0;show("SAVED");
    }
    ui.message_end=plat_ms()+2200;
}
static void quick_save(void){
    saved.song=quick;ui.has_save=1;ui.save_arm=0;group=0;queue_groove(TG_SLOTS,&saved.song);
}
static int groove_input(unsigned press,unsigned down,const int *m,uint32_t now){
    const unsigned save=1u<<B_SAVE;
    int alone=ui.buttons==save&&!ui.held;
    for(int i=0;i<NE;i++)if(m[i])alone=0;
    if(!ui.bank){
        if(press&save){
            stop_gesture();quick=U;ui.save_arm=1;ui.save_start=now;ui.message_end=0;
        }
        if(ui.save_arm){
            if(!alone)quick_save();
            else if(now-ui.save_start>=TG_OPEN_MS){
                ui.save_arm=ui.seq_arm=0;ui.bank=1;pending=0;group=0;ui.message_end=0;
                return 1;
            }
        }
        return 0;
    }
    if(!alone)ui.writing=0;
    if(press>>B_HOME&1){ui.bank=0;ui.message_end=0;return 1;}
    if(press>>B_PLAY&1){play(!ui.play);ui.message_end=0;return 1;}
    for(int i=0;i<TG_SLOTS;i++)if(down>>t_white[i]&1){
        ui.slot=i;ui.message_end=0;return 1;
    }
    if(press>>B_SEL&1){
        const Program *stored=grooves_get(ui.slot);
        if(!stored){show("EMPTY SLOT");return 1;}
        remember(0);U=*stored;ui.source=ui.slot+1;
        ui.wheel=ui.bank=0;pending=0;show("GROOVE LOADED");
        return 1;
    }
    if((press&save)&&alone){
        if(grooves_blocked())show("READ ONLY");
        else {ui.writing=1;ui.save_start=now;ui.message_end=0;}
    }
    if(ui.writing&&now-ui.save_start>=TG_WRITE_MS){
        ui.writing=0;
        queue_groove(ui.slot,&U);
    }
    return 1;
}
void tg_input(uint32_t b,uint32_t keys,const unsigned char *vel,const int *m){
    uint32_t now=plat_ms(),press=b&~ui.buttons,down=keys&~ui.held;
    if(ui.queued){
        if(ui.play||b||keys||ui.buttons||ui.held)ui.quiet_since=now;
        for(int i=0;i<NE;i++)if(m[i])ui.quiet_since=now;
    }
    ui.buttons=b;ui.held=keys;
    ui.pos=position();
    if(taking){
        uint32_t f=plat_lock();
        PX=p.pitch[L];ui.left=steps_left();
        plat_unlock(f);
        if(!ui.left){stop_gesture();show("TAKE DONE");}
    }
    if(ui.preview&&(int32_t)(now-preview_end)>=0)stop_gesture();
    if(groove_input(press,down,m,now)){publish();return;}
    /* SEQ is handled after the part keys to preserve part + SEQ chords. */
    for(int i=0;i<TG_PAGES;i++)if(i!=TG_SEQ&&(press>>t_pages[i]&1)){
        if(ui.page!=i){stop_gesture();pending=0;}
        ui.page=i;ui.message_end=0;group=0;
    }
    if(m[EN_PRESET]){
        remember(0);load_scene(wrap(ui.patch+m[EN_PRESET],8+ui.has_save));
    }
    if(press>>B_PLAY&1)play(!ui.play);
    if(press>>B_REC&1){
        if(ui.arm||taking){stop_gesture();show("REC OFF");}
        else if(!free_notes())show("ALL PINNED");
        else{
            stop_gesture();
            if(!ui.play)play(1);
            ui.page=TG_ARP;pending=0;ui.arm=1;ui.message_end=0;
        }
    }
    if(press>>B_OCTDN&1)reverse_edit(0);
    if(press>>B_OCTUP&1)reverse_edit(1);
    for(int k=0;k<11;k++)if(down>>t_black[k]&1)black(k,vel[t_black[k]]);
    const unsigned seq=1u<<B_SEQ;
    if(press&seq){
        if(keys>>t_black[L]&1){
            ui.seq_arm=0;
            shuffle(TM_SOUND|TM_RHYTHM,1);
        }else{
            stop_gesture();pending=0;group=0;
            ui.page=TG_SEQ;ui.message_end=0;
            ui.seq_arm=1;ui.seq_start=now;
        }
    }
    /* The long press is deliberately exclusive and fires once. Other input
     * cancels it, even when a player keeps SEQ down while editing lengths. */
    if(ui.seq_arm){
        if(b!=seq||keys||ui.page!=TG_SEQ)ui.seq_arm=0;
        for(int i=0;i<NE;i++)if(m[i])ui.seq_arm=0;
        if(ui.seq_arm&&now-ui.seq_start>=TG_JUMBLE_MS){
            ui.seq_arm=0;
            shuffle(TM_ALL,0);
        }
    }
    if(press>>B_SEL&1){
        if(ui.page==TG_ARP){remember(0);PX.enabled^=1;show(PX.enabled?"PITCH ON":"PITCH OFF");}
        else shuffle(TM_CATCH,0);
    }
    if(m[EN_SELECT]){
        remember(1);TR.sound=wrap(TR.sound+m[EN_SELECT],16);
        if(!ui.play)audition[L]=97;
    }
    if(m[EN_ALGO]){
        if(TR.hold)show("LOCKED");
        else {remember(2);mode_set(L,wrap(TR.mode+m[EN_ALGO],10));}
    }
    for(int j=0;j<16;j++)if(down>>t_white[j]&1){
        if(ui.page==TG_SEQ)set_length(L,j+1,0);
        else {pending|=1u<<j;held_at[j]=now;}
    }
    for(int i=0;i<4;i++)if(m[EN_K1+i])knob(i,m[EN_K1+i],keys);
    /* Releasing a tap commits it. A long hold or knob edit consumes the tap. */
    for(int j=0;j<16;j++)if(pending>>j&1){
        int up=!(keys>>t_white[j]&1);
        if(ui.page==TG_ARP){
            if(!up)continue;
            if(j<tg_len(L)){
                remember(0);PX.pins^=1<<j;ui.wheel=PX.notes[j];
                if(!ui.play)preview_note[L]=ui.wheel;
                show(PX.pins>>j&1?"PIN":"UNPIN");
            }else show("PAST END");
        }else if(up||now-held_at[j]>=400)edit_step(j,now-held_at[j]>=400);
        else continue;
        pending&=~(1u<<j);
    }
    publish();
}
void tg_view(void){
    ui.pos=position();
    for(int i=0;i<4;i++){ui.mask[i]=peek(i,ui.pos);ui.last[i]=last_hit[i];}
}
static float gain;
void tg_audio(int32_t *lr,unsigned n,unsigned master){
    for(int i=0;i<4;i++){
        int v=audition[i],d=preview_note[i];
        if(v){audition[i]=0;play_hit(i,p.t[i].sound,p.t[i].level*v*(.01f/127.f),step<0?0:step);}
        if(d!=99){preview_note[i]=99;monitor_note(i,d);}
    }
    /* FM-1 supplies a 256-frame block. The original engine takes 128. */
    float target=(float)(master>4096?4096:master)*(8388607.f/4096.f);
    for(unsigned k=0;k+128<=n;k+=128){
        int before=step;render();
        if(before!=step)for(int i=0;i<4;i++)if(strikes>>i&1)last_hit[i]=(unsigned)step+1;
        for(int j=0;j<128;j++){
            gain+=.004f*(target-gain);
            lr[2*(k+j)]=(int32_t)(left[j]*gain);lr[2*(k+j)+1]=(int32_t)(right[j]*gain);
        }
    }
}
