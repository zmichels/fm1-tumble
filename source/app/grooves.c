/* Tumble's permanent bank. Called from the foreground only. The SDK supplies
 * the two-copy commit protocol, CRC and read-back. Keep the previous layout on
 * disk if Program ever changes, or bump the format and provide a migration. */
#include "app.h"
#include "tumble.h"
#ifdef PLAT_HOST
#include <string.h>
#else
extern void *memcpy(void *,const void *,unsigned);
extern void *memset(void *,int,unsigned);
#endif
enum { BANK_MAGIC=0x31474D54u, BANK_VERSION=1, RECORDS=TG_SLOTS+1 };
/* Save the fixed-width program prefix and narrow only signed scale degrees
 * (-7..7). This preserves all hidden steps, pins and seeds exactly. */
typedef struct {
    int enabled,length,pins;
    int8_t notes[16];
} StoredPitch;
typedef struct {
    int prefix[62];
    StoredPitch pitch[4];
} Record;
_Static_assert(__builtin_offsetof(Program,pitch)==sizeof(((Record*)0)->prefix),"Bank layout");
static void pack(Record *r,const Program *p){
    memcpy(r->prefix,p,sizeof r->prefix);
    for(int i=0;i<4;i++){
        StoredPitch *out=&r->pitch[i];const Pitch *x=&p->pitch[i];
        out->enabled=x->enabled;out->length=x->length;out->pins=x->pins;
        for(int j=0;j<16;j++)out->notes[j]=(int8_t)x->notes[j];
    }
}
static void unpack(Program *p,const Record *r){
    memcpy(p,r->prefix,sizeof r->prefix);
    for(int i=0;i<4;i++){
        const StoredPitch *x=&r->pitch[i];Pitch *out=&p->pitch[i];
        out->enabled=x->enabled;out->length=x->length;out->pins=x->pins;
        for(int j=0;j<16;j++)out->notes[j]=x->notes[j];
    }
}
typedef struct {
    uint32_t tag,version,used,bytes;
    Record slots[RECORDS];
} GrooveBank;
_Static_assert(sizeof(GrooveBank)==2536 && sizeof(GrooveBank)<=PLAT_STORE_MAX,
               "Check the bank format and flash sector boundaries");
static GrooveBank current,stage;
static Program cache[RECORDS];
static unsigned used;
static int blocked;
static int fits(int n,int hi){return (unsigned)n<=(unsigned)hi;}
static int valid(const Program *p){
    if(p->bpm<55||p->bpm>178||!fits(p->space,100)||!fits(p->swing,100)||
       !fits(p->volume,100)||!fits(p->key,11)||!fits(p->scale,6))return 0;
    for(int i=0;i<4;i++){
        const Track *t=&p->t[i];const Pitch *x=&p->pitch[i];
        if(!fits(t->sound,15)||!fits(t->mode,REPLY)||t->len<1||t->len>16||
           !fits(t->hits,t->len)||!fits(t->rotate,t->len-1)||!fits(t->level,100)||
           !fits(t->motion,100)||!fits(t->color,100)||!fits(t->mask,65535)||
           !fits(t->accents,65535)||!fits(t->hold,1)||!fits(t->solo,1)||!fits(t->mute,1)||
           !fits(x->enabled,1)||!fits(x->length,16)||!fits(x->pins,65535))return 0;
        for(int j=0;j<16;j++)if(x->notes[j]<-7||x->notes[j]>7)return 0;
    }
    return 1;
}
static int recognized(const GrooveBank *b){
    if(b->tag!=BANK_MAGIC||b->version!=BANK_VERSION||b->bytes!=sizeof *b||
       !b->used||b->used>>RECORDS)return 0;
    Program decoded;
    for(int i=0;i<RECORDS;i++)if(b->used>>i&1){
        unpack(&decoded,&b->slots[i]);
        if(!valid(&decoded))return 0;
    }
    return 1;
}
static int erased(const uint8_t *p,unsigned n){
    while(n--)if(*p++!=0xff)return 0;
    return 1;
}
/* A missing SDK object need not mean empty flash. Other firmwares share
 * these offsets. Inspect both raw sectors, even if one valid copy loaded.
 * A partial or foreign record leaves recall available but prevents erase. */
static int safe_pair(void){
    for(unsigned k=0;k<2;k++){
        const uint8_t *p=plat_data(TG_STORE_BASE+4096u*k);
        if(!p)return 0;
        if(erased(p,4096))continue;
        uint32_t h[8];
        memcpy(h,p,sizeof h);
        if(h[0]!=0x30583058u||h[1]!=((k<<16)|OBJ_GROOVES)||h[3]!=sizeof stage||
           !erased(p+sizeof h,256-sizeof h)||!erased(p+256+sizeof stage,3840-sizeof stage))return 0;
        memcpy(&stage,p+256,sizeof stage);
        if(!recognized(&stage))return 0;
    }
    return 1;
}
void grooves_init(void){
    memset(&current,0,sizeof current);used=0;
    blocked=!safe_pair();
    int n=plat_store_size(OBJ_GROOVES);
    if(n<0){
        /* If the SDK could not validate either copy, only empty is writable. */
        if(!blocked)for(unsigned k=0;k<2;k++){
            const uint8_t *p=plat_data(TG_STORE_BASE+4096u*k);
            if(!p||!erased(p,4096))blocked=1;
        }
        return;
    }
    if(n!=(int)sizeof stage||plat_store_load(OBJ_GROOVES,&stage,sizeof stage)!=n||
       !recognized(&stage)){blocked=1;return;}
    current=stage;used=current.used;
    for(int i=0;i<RECORDS;i++)if(used>>i&1)unpack(&cache[i],&current.slots[i]);
}
int grooves_blocked(void){return blocked;}
unsigned grooves_mask(void){return used&((1u<<TG_SLOTS)-1);}
const Program *grooves_get(int slot){
    if(!fits(slot,RECORDS-1)||!(used>>slot&1))return 0;
    return &cache[slot];
}
static int same_bytes(const void *aa,const void *bb,unsigned n){
    const uint8_t *a=aa,*b=bb;
    while(n--)if(*a++!=*b++)return 0;
    return 1;
}
/* Capture and recall are RAM-only, even when the transport runs. The
 * seventh record is the quick snapshot. Only flush inspects or writes flash. */
int grooves_queue(int slot,const Program *p){
    if(blocked||!p||!fits(slot,RECORDS-1)||!valid(p))return -1;
    cache[slot]=*p;used|=1u<<slot;
    return 0;
}
int grooves_flush(void){
    if(blocked||!used)return -1;
    if(!safe_pair()){blocked=1;return -1;}
    memset(&stage,0,sizeof stage);
    stage.tag=BANK_MAGIC;stage.version=BANK_VERSION;stage.bytes=sizeof stage;
    stage.used=used;
    for(int i=0;i<RECORDS;i++)if(used>>i&1)pack(&stage.slots[i],&cache[i]);
    if(same_bytes(&current,&stage,sizeof stage))return 0;
    if(plat_store_save(OBJ_GROOVES,&stage,sizeof stage)){
        if(!safe_pair())blocked=1;
        return -1;
    }
    current=stage;
    return 0;
}
