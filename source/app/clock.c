/* Tumble. The audio thread owns the program, clock and synth. One step is
 * a sixteenth note. A recipe and the step number completely describe a lap. */
#include <stdint.h>
#include "voices.h"
#include "tumble.h"
static Program p;
static float left[128],right[128];
static int running,step;
static int32_t until;
static unsigned strikes;
static float output;
static const int scales[][8]={
    {5,0,3,5,7,10},{7,0,2,3,5,7,8,10},{7,0,2,3,5,7,9,10},
    {5,0,2,4,7,9},{7,0,2,4,5,7,9,11},{7,0,2,4,5,7,9,10},{7,0,1,3,5,7,8,10}
};
/* One control stream is sampled on the audio clock. Nonzero take numbers
 * identify one-pass writes. A zero take is a momentary preview. */
static int live_lane=-1,live_degree,remaining,take;
static int wrote_step,wrote_degree,wrote_id;
static int span(int i){return p.pitch[i].length?p.pitch[i].length:p.t[i].len;}
int note_for(int sound,int degree){
    static const int home[]={36,36,36,48,60,48,60,60,72,72,72,72,72,60,48,60};
    const int *s=scales[p.scale];
    int n=s[0],base=home[sound]+p.key;
    if(base>78)base-=12;
    int octave=degree/n,idx=degree%n;
    if(idx<0){idx+=n;octave--;}
    return base+12*octave+s[idx+1];
}
static void pitched(int lane,int sound,float velocity,int d){
    int pent=scales[p.scale][0]==5;
    int root=note_for(sound,d);
    /* Pentatonic chords use three notes of the five-note collection. */
    int mid=note_for(sound,d+(pent?1:2)),high=note_for(sound,d+(pent?3:4));
    if(pent&&mid-root<3)mid=note_for(sound,d+2);
    voices_note(lane,sound,velocity,p.t[lane].color*.01f,root,mid,high);
}
void monitor_note(int lane,int degree){
    pitched(lane,p.t[lane].sound,p.t[lane].level*.008f,degree);
}
void gesture(int lane,int degree,int id){
    if(id&&id==take&&!remaining)return; /* late control after last tick */
    live_lane=lane;
    if(lane<0){take=remaining=0;return;}
    if(id!=take)remaining=id?span(lane):0;
    take=id;live_degree=degree;
}
int written_id(void){return wrote_id;}
int written_index(void){return wrote_step;}
int written_value(void){return wrote_degree;}
int steps_left(void){return remaining;}
static void read_pitch(void){
    wrote_id=0;
    if(!remaining||live_lane<0)return;
    Pitch *x=&p.pitch[live_lane];
    int i=step%span(live_lane);
    if(!(x->pins>>i&1))x->notes[i]=live_degree;
    wrote_step=i;wrote_degree=x->notes[i];wrote_id=take;
    if(!--remaining)live_lane=-1;
}
static void play_hit(int lane,int sound,float v,int at){
    const Pitch *x=&p.pitch[lane];
    int i=at%span(lane),live=live_lane==lane&&!(x->pins>>i&1);
    if(live||x->enabled)pitched(lane,sound,v,live?live_degree:x->notes[i]);
    else voices_hit(lane,sound,v,.01f*p.t[lane].color);
}

static unsigned draw(unsigned *s) {
    *s=*s*1664525u+1013904223u;
    return *s>>12;
}
static unsigned bits(int n){return (1u<<n)-1;}
static unsigned rol(unsigned v,int n,int by){
    by%=n;
    return ((v<<by)|(v>>(n-by)))&bits(n);
}
static int count(unsigned v){
    int n=0;
    while(v){v&=v-1;n++;}
    return n;
}
static unsigned euclid(int n,int k){
    unsigned m=0;
    for(int i=0;i<n;i++)if((i*k)%n<k)m|=1u<<i;
    return m;
}
static unsigned pick(unsigned set,unsigned *s){
    if(!set)return 0;
    unsigned k=draw(s)%count(set);
    while(k--)set&=set-1;
    return set&-set;
}
static unsigned shape(unsigned m,int n,int k,unsigned *s){
    while(count(m)>k)m^=pick((m&~1u)?(m&~1u):m,s);
    while(count(m)<k)m|=pick(bits(n)^m,s);
    return m;
}
static unsigned move_hits(unsigned m,int n,int amount,unsigned *s){
    if(!amount||!m||m==bits(n))return m;
    unsigned before=m;
    for(int i=0;i<n;i++){
        unsigned a=1u<<i;
        if(!(before&a)||draw(s)%100>=(unsigned)amount)continue;
        unsigned b=rol(a,n,draw(s)&1?1:n-1);
        if(m&b)b=rol(a,n,draw(s)&1?1:n-1);
        if(!(m&b))m^=a|b;
    }
    return m;
}
/* For Reply, a previous lane that itself replies supplies its evenly spaced
 * guide pattern. That also defines four simultaneous Replies without recursion. */
static unsigned build_mask(int lane,int at,int reply,unsigned rests,unsigned follow){
    const Track *t=&p.t[lane];
    int n=t->len,k=t->hits<n?t->hits:n,lap=at/n;
    unsigned all=bits(n),m=0,a=0;
    if(t->hold||t->mode==HAND){
        m=t->mask&all;a=t->accents&m;
        if(t->hold)return m|(a<<16);
    }else{
        unsigned seed=(unsigned)t->seed+lane*932519u;
        unsigned s=seed+(unsigned)lap*468971u;
        draw(&s);
        if(t->mode<=SKIP){
            static const unsigned fixed[]={0,0x1111,0x1010,0x4444,0x1441,0x2949};
            m=shape(fixed[t->mode]&all,n,k,&seed);
        }else if(t->mode==CHANCE){
            m=shape(0,n,k,&seed);
        }else if(reply){
            unsigned choice=follow;
            while(choice&&count(m)<k){m|=pick(choice,&seed);choice=follow&~m;}
            while((rests&~m)&&count(m)<k)m|=pick(rests&~m,&seed);
            m=shape(m,n,k,&seed);
        }else m=euclid(n,k);
        if(t->mode==WANDER&&lap){
            int distance=(lap*t->motion+50)/100;
            m=rol(m,n,distance);
        }else if(t->mode==CHANCE&&lap&&t->motion){
            unsigned st=m;
            for(int i=0;i<n;i++)if((st>>i&1u)&&draw(&s)%100<(unsigned)t->motion){
                unsigned to=pick(all^m,&s);
                if(to)m^=(1u<<i)|to;
            }
        }else if(lap&&t->motion)m=move_hits(m,n,t->motion,&s);
        int j=0;
        for(int i=0;i<n;i++)if(m>>i&1u){
            if(!(j++%3))a|=1u<<i;
        }
    }
    return rol(m,n,t->rotate)|(rol(a,n,t->rotate)<<16);
}
/* Compute a Reply against the previous lane, never a recursive call.
 * A single source lap can supply many steps. Ask for its mask only once. */
static unsigned pattern(int lane,int at){
    const Track *t=&p.t[lane];
    if(t->mode!=REPLY||t->hold)return build_mask(lane,at,0,0,0);
    int src=(lane+3)%4,sl=p.t[src].len,n=t->len,origin=at-at%n;
    int last=origin>0?origin-1:sl-1;
    unsigned guide=build_mask(src,last,0,0,0);
    int lap=last/sl,prev=(guide>>(last%sl))&1;
    unsigned rests=0,follow=0;
    for(int i=0;i<n;i++){
        int u=origin+i;
        if(u/sl!=lap){guide=build_mask(src,u,0,0,0);lap=u/sl;}
        int hit=(guide>>(u%sl))&1;
        if(!hit){rests|=1u<<i;if(prev)follow|=1u<<i;}
        prev=hit;
    }
    return build_mask(lane,at,1,rests,follow);
}
void init(void){
    voices_init();running=0;step=-1;until=0;strikes=0;output=0;
    gesture(-1,0,0);wrote_id=0;
}
Program *recipe(void){return &p;}
float *out_l(void){return left;}
float *out_r(void){return right;}
int position(void){return step;}
unsigned hits_now(void){return strikes;}
unsigned peek(int lane,int pos){return pattern(lane,pos<0?0:pos);}
void transport(int on){
    wrote_id=0;
    if(!on)gesture(-1,0,0);
    running=on;step=-1;until=0;strikes=0;
}
void tap(int lane,int sound){
    const Track *t=&p.t[lane];
    play_hit(lane,sound,.009f*t->level,step<0?0:step);
}
static void advance(void){
    step++;strikes=0;
    read_pitch();
    int solo=p.t[0].solo|p.t[1].solo|p.t[2].solo|p.t[3].solo;
    for(int lane=0;lane<4;lane++){
        Track *t=&p.t[lane];
        int i=step%t->len;
        if(t->mute||(solo&&!t->solo))continue;
        unsigned pat=pattern(lane,step);
        if(pat>>i&1u){
            float v=pat>>(16+i)&1u?1.f:.68f;
            play_hit(lane,t->sound,v*.01f*t->level,step);
            strikes|=1u<<lane;
        }
    }
    /* Q12 samples. Delay the odd sixteenths, keep each pair the same size. */
    int pair=(int)(1323000.f*4096.f/p.bpm);
    int first=pair/2+(pair/1000)*p.swing*2;
    until+=step&1?pair-first:first;
}
void render(void){
    int done=0;
    while(done<128){
        if(running&&until<=0)advance();
        int n=128-done;
        if(running){
            int to=(until+4095)>>12;
            if(n>to)n=to;
            until-=n<<12;
        }
        voices_render(left+done,right+done,n,p.space*.01f);
        done+=n;
    }
    for(int j=0;j<128;j++){
        output+=.003f*(p.volume*.01f-output);
        left[j]*=output;right[j]*=output;
    }
}
