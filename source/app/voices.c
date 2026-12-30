/* Tumble percussion. No sample assets. Each strike has its own modal bank,
 * noise source, tuning envelope and lifetime, independent of panel changes. */
#include "voices.h"
#include "fastmath.h"
#include "plat.h"
#include <stdint.h>
#ifdef PLAT_HOST
#include <string.h>
#else
extern void *memset(void *, int, unsigned);
#endif

#define SR 44100.0f
#define TAU 6.28318530718f
#define TABLE 1024
#define POLY 20
#define MODES 6
enum { ROUND, FELT, SUB, KNOCK, RIM, BRUSH, CLAP, BLOCK,
       MIST, TICK, SAND, OPEN, GLASS, PLUCK, REED, DROP };

typedef struct { float phase,step,amp,decay; } Mode;
typedef struct {
    Mode modes[MODES];
    int count,sound,age,left;
    uint32_t rng;
    float l,r,last;
    float bend,bend_decay,rise,rise_decay;
    float noise,noise_decay,low,high,lp,hp;
    float burst,burst_decay;
} Voice;
static Voice pool[POLY];
static float wave[TABLE+1],release_l,release_r;
static uint32_t seed;

/* A short stereo diffusion stage feeds four mutually coupled, damped delays. */
static PLAT_POOL struct {
    float a[1601],b[2011],c[2557],d[3253],x[307],y[443];
    int ia,ib,ic,id,ix,iy;
    float da,db,dc,dd,mix;
    float low_l,low_r;
} room;

static float unit(float x){return x>1.f?1.f:x>0.f?x:0.f;}
static uint32_t random_word(uint32_t *state){
    uint32_t x=*state;
    x^=x<<13; x^=x>>17; x^=x<<5;
    return *state=x;
}
static float decay(float ms){return fm_expf(-6907.7553f/(SR*ms));}
static float pole(float hz){return 1.f-fm_expf(-TAU*hz/SR);}
static void lifetime(Voice *v,float ms){
    int frames=(int)(ms*(SR*.001f))+64;
    if(frames>v->left)v->left=frames;
}
static void mode(Voice *v,float hz,float level,float ms){
    Mode *m=&v->modes[v->count++];
    m->step=hz*(TABLE/SR);
    m->amp=level;
    m->decay=decay(ms);
    lifetime(v,ms);
}
static void sweep(Voice *v,float amount,float ms){
    v->bend=amount;
    v->bend_decay=decay(ms);
}
static void attack(Voice *v,float ms){
    v->rise=1.f;
    v->rise_decay=decay(ms);
}
static void dust(Voice *v,float level,float ms,float lo,float hi){
    v->noise=level;
    v->noise_decay=decay(ms);
    /* Keep cutoffs in Hz until the strike has been tuned. */
    v->hp=lo;
    v->lp=hi;
    lifetime(v,ms);
}

void voices_init(void){
    memset(pool,0,sizeof pool);
    memset(&room,0,sizeof room);
    release_l=release_r=0.f;
    seed=0x6d8f271bu;
    for(int i=0;i<TABLE;i++)wave[i]=fm_sinf(TAU*i/TABLE);
    wave[TABLE]=0.f;
}

static float hz(int note){
    return 440.f*fm_exp2f((note-69)/12.f);
}
static int bounded(int x,int high){return x<24?24:x>high?high:x;}

/* Translate a fresh strike once. Existing tails keep their own pitch.
 * Melodic bodies land on the requested note after their initial sweep.
 * Noise filters move less than the drum body to preserve the attack. */
static void tune(Voice *v,int midi){
    static const unsigned char anchor[16]={
        33,38,26,50,72,55,60,74,84,84,84,84,74,57,50,69
    };
    int sound=v->sound;
    float ratio=fm_exp2f((midi-anchor[sound])/12.f);
    float root=fm_sqrtf(ratio);
    float noise=2.f*root/(1.f+root);
    if(sound>=MIST&&sound<=OPEN){
        /* Compress five octaves of hat travel to about one octave. */
        ratio=noise=.35f+.65f*root;
    }else if(sound==SUB||sound==KNOCK||sound==GLASS||sound==PLUCK||sound==DROP){
        ratio=hz(midi)*(TABLE/SR)/v->modes[0].step;
    }
    if(sound!=REED){
        float peak=1.f+(v->bend>0?v->bend:0);
        for(int i=0;i<v->count;i++){
            Mode *m=&v->modes[i];
            m->step*=ratio;
            /* Roll away a partial if the start of the sweep would cross
             * Nyquist, including the very short upper mode of Felt. */
            float top=m->step*peak;
            if(top>TABLE*.4f){
                m->amp*=unit((TABLE*.45f-top)/(TABLE*.05f));
                if(top>TABLE*.45f)m->step=TABLE*.45f/peak;
            }
        }
    }
    v->hp*=noise;
    v->lp*=noise;
    if(v->lp>20000.f)v->lp=20000.f;
}

static void strike(int lane,int sound,float velocity,float color,int midi,int third,int fifth){
    if((unsigned)lane>=4 || (unsigned)sound>DROP || !(velocity>0.f))return;
    /* Retire the soonest-ending tail if every slot is in use. Carry its last
     * stereo sample into a short release so stealing does not make a step. */
    Voice *v=pool;
    for(int i=1;i<POLY&&v->left;i++)if(pool[i].left<v->left)v=&pool[i];
    if(v->left){release_l+=v->l*v->last;release_r+=v->r*v->last;}
    memset(v,0,sizeof *v);
    /* Scramble consecutive seeds so simultaneous hats are not one-sample
     * offsets of the same xorshift stream. */
    v->rng=random_word(&seed)*0x9e3779b9u;
    v->sound=sound;
    float c=unit(color), bright=.32f+.94f*c;
    float pan=(lane-1.5f)*(sound<=SUB?.024f:.10f);
    v->l=unit(velocity)*(1.f-pan);
    v->r=unit(velocity)*(1.f+pan);
    attack(v,1.8f);

    /* Decays are times in ms to -60 dB. Only percussive transients bend
     * far from the D minor pentatonic pitches shared by the longer voices. */
    switch(sound){
    case ROUND:
        attack(v,6.f-3.f*c);
        sweep(v,1.25f+1.5f*c,98.f);
        mode(v,55,.59f,740+150*c);
        mode(v,110,.106f*bright,280);
        dust(v,.14f*bright,44,260,1400+3300*c);
        break;
    case FELT:
        sweep(v,1.9f+1.7f*c,65);
        mode(v,73.416f,.54f,388);
        mode(v,147,.12f,170);
        mode(v,395,.085f*bright,85);
        dust(v,.32f*bright,55,350,2850+4700*c);
        break;
    case SUB:
        attack(v,28);
        sweep(v,.21f,150);
        mode(v,36.708f,.39f,1690);
        mode(v,73.416f,.25f,1190);
        mode(v,110.124f,.13f*bright,780);
        mode(v,146.832f,.051f*bright,560);
        break;
    case KNOCK:
        sweep(v,.42f+.27f*c,138);
        mode(v,146.832f,.375f,555);
        mode(v,233,.16f,244);
        mode(v,372,.119f*bright,123);
        mode(v,709,.063f*bright,84);
        dust(v,.17f,53,600,4900);
        break;
    case RIM:
        sweep(v,.074f,53);
        mode(v,532,.16f,132);
        mode(v,839,.19f,187);
        mode(v,1758,.17f*bright,87);
        mode(v,2441,.125f*bright,56);
        dust(v,.34f*bright,60,1200,10200);
        break;
    case BRUSH:
        attack(v,32-18*c);
        sweep(v,.11f,105);
        mode(v,196,.125f,285);
        mode(v,328,.07f,198);
        dust(v,.53f,485+160*c,440+1250*c,3700+8800*c);
        break;
    case CLAP:
        /* Three close hand transients followed by a diffuse tail. */
        dust(v,.27f,560,470+450*c,2800+4500*c);
        v->burst=.62f;
        v->burst_decay=decay(42);
        break;
    case BLOCK:
        mode(v,587.33f,.226f,341);
        mode(v,883,.155f,230);
        mode(v,1479,.083f*bright,172);
        mode(v,2352,.068f*bright,101);
        dust(v,.15f,46,1250,6450);
        break;
    case MIST:
        attack(v,28);
        dust(v,.40f,442+160*c,3400+2100*c,8400+8600*c);
        mode(v,5611,.024f*bright,180);
        mode(v,7883,.018f*bright,245);
        break;
    case TICK:
        dust(v,.54f,111+71*c,3850+2100*c,13800+5500*c);
        mode(v,4613,.070f*bright,70);
        mode(v,7367,.057f*bright,89);
        mode(v,9817,.042f*bright,64);
        break;
    case SAND:
        attack(v,54);
        dust(v,.31f,217,1450+1370*c,4900+6700*c);
        v->burst_decay=decay(22);
        break;
    case OPEN:
        attack(v,8);
        dust(v,.32f,930+455*c,4200,10200+8000*c);
        mode(v,3187,.024f,590);
        mode(v,4561,.033f*bright,965);
        mode(v,6421,.037f*bright,568);
        mode(v,6899,.028f*bright,814);
        mode(v,9547,.027f*bright,910);
        mode(v,11309,.033f*bright,582);
        break;
    case GLASS:
        attack(v,6);
        mode(v,587.33f,.157f,1790);
        mode(v,589.14f,.066f,1320);
        mode(v,1174.66f,.086f,826);
        mode(v,1581,.063f*bright,655);
        mode(v,2416,.050f*bright,436);
        mode(v,3677,.037f*bright,161);
        break;
    case PLUCK:
        sweep(v,.044f,97);
        mode(v,220,.282f,620);
        mode(v,440,.127f,280+180*c);
        mode(v,660.4f,.086f*bright,235);
        mode(v,881,.052f*bright,150);
        mode(v,1324,.055f*bright,87);
        dust(v,.086f*bright,41,300,4600);
        break;
    case REED:
        attack(v,74-41*c);
        if(midi>=0){
            /* A close triad with a lighter, faster-fading octave above. */
            float a=hz(midi),b=hz(third),d=hz(fifth);
            mode(v,a,.146f,1510);
            mode(v,b,.099f,1360);
            mode(v,d,.112f,1470);
            mode(v,2*a,.081f*bright,963);
            mode(v,2*b,.044f*bright,565);
            mode(v,2*d,.059f*bright,714);
        }else{
            mode(v,146.832f,.139f,1510);
            mode(v,220,.114f,1420);
            mode(v,261.626f,.090f,1538);
            mode(v,349.228f,.081f,963);
            mode(v,440.68f,.068f*bright,628);
            mode(v,660.93f,.042f*bright,435);
        }
        dust(v,.081f*bright,530,600,5100);
        break;
    case DROP:
        attack(v,14);
        sweep(v,-.43f-.30f*c,215);
        mode(v,440,.229f,826);
        mode(v,880,.107f,375);
        mode(v,1325,.061f*bright,237);
        dust(v,.083f,92,550,6900);
        break;
    }
    if(midi>=0)tune(v,midi);
    if(v->noise>0){
        v->hp=pole(v->hp);
        v->lp=pole(v->lp);
    }
}

void voices_hit(int lane,int sound,float velocity,float color){
    strike(lane,sound,velocity,color,-1,0,0);
}

void voices_note(int lane,int sound,float velocity,float color,int midi,int third,int fifth){
    strike(lane,sound,velocity,color,bounded(midi,90),bounded(third,100),bounded(fifth,100));
}

/* Flush inaudible tails explicitly on targets without hardware FTZ. */
static float clean(float x){return fm_fabsf(x)<1.e-18f?0.f:x;}
static float diffuse(float in,float *line,int *p,int len){
    float out=line[*p]-.59f*in;
    line[*p]=clean(in+.59f*out);
    if(++*p==len)*p=0;
    return out;
}
static float delay(float in,float *line,int *p,int len,float prev){
    float out=line[*p];
    line[*p]=clean(in);
    if(++*p==len)*p=0;
    return clean(prev+.53f*(out-prev));
}
static float limit(float x){
    float over=fm_fabsf(x)-.72f;
    if(over<=0)return x;
    float v=.72f+.28f*over/(.28f+over);
    return x<0?-v:v;
}
void voices_render(float *left,float *right,int n,float space){
    float wet=unit(space);
    if(n<=0)return;
    for(int j=0;j<n;j++){
        left[j]=release_l; right[j]=release_r;
        release_l=clean(release_l*.963f);release_r=clean(release_r*.963f);
    }
    for(Voice *v=pool;v<pool+POLY;v++){
        int count=v->left<n?v->left:n;
        for(int j=0;j<count;j++){
            float out=0.f;
            for(int i=0;i<v->count;i++){
                Mode *m=&v->modes[i];
                int k=(int)m->phase;
                out+=m->amp*(wave[k]+(m->phase-k)*(wave[k+1]-wave[k]));
                m->amp*=m->decay;
                m->phase+=m->step*(1.f+v->bend);
                if(m->phase>=TABLE)m->phase-=TABLE;
            }
            v->bend=clean(v->bend*v->bend_decay);
            if(v->noise>0){
                float white=(float)(random_word(&v->rng)>>8)*(1.f/8388608.f)-1.f;
                v->low+=v->lp*(white-v->low);
                v->high+=v->hp*(v->low-v->high);
                if(v->sound==CLAP){
                    if(v->age==521)v->burst=.49f;
                    if(v->age==1169)v->burst=.68f;
                }else if(v->sound==SAND&&v->age<4300&&(v->rng&255)<4)
                    v->burst=.15f+.19f*fm_fabsf(white);
                out+=(v->noise+v->burst)*(v->low-v->high);
                v->burst=clean(v->burst*v->burst_decay);
                v->noise=clean(v->noise*v->noise_decay);
            }
            out*=1.f-v->rise;
            v->rise=clean(v->rise*v->rise_decay);
            if(v->left<64)out*=v->left*(1.f/64);
            left[j]+=v->l*out;right[j]+=v->r*out;
            v->last=out;
            v->age++;v->left--;
        }
    }
    for(int j=0;j<n;j++){
        room.mix+=.0018f*(wet-room.mix);
        float l=left[j],r=right[j];
        /* Keep the low end of a kick out of the longer room tails. */
        room.low_l=clean(room.low_l+.021f*(l-room.low_l));
        room.low_r=clean(room.low_r+.021f*(r-room.low_r));
        float x=diffuse(l-room.low_l,room.x,&room.ix,307);
        float y=diffuse(r-room.low_r,room.y,&room.iy,443);
        float a=room.da,b=room.db,c=room.dc,d=room.dd;
        float f=.287f+.166f*room.mix;
        room.da=delay(x+f*(a+b+c+d),room.a,&room.ia,1601,a);
        room.db=delay(y+f*(a-b+c-d),room.b,&room.ib,2011,b);
        room.dc=delay(-y+f*(a+b-c-d),room.c,&room.ic,2557,c);
        room.dd=delay(x+f*(a-b-c+d),room.d,&room.id,3253,d);
        float send=.35f*room.mix;
        left[j]=limit(l+send*(a+c-d));
        right[j]=limit(r+send*(b+c+d));
    }
}
