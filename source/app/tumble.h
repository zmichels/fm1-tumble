#pragma once
#include "plat.h"
enum { HAND, FOUR, BACK, OFFBEAT, POCKET, SKIP, EVEN, WANDER, CHANCE, REPLY };
typedef struct {
    int sound,mode,len,hits,rotate,motion,level,color,mask,accents,seed,hold,mute,solo;
} Track;
typedef struct {
    int enabled,length,pins,notes[16];
} Pitch;
typedef struct {
    int bpm,swing,space,volume;
    Track t[4];
    int key,scale;
    Pitch pitch[4];
} Program;
_Static_assert(sizeof(Program)==138*4, "UI and audio must agree on the recipe");

enum { TG_HOME,TG_ARP,TG_EDIT,TG_ENV,TG_LFO,TG_FX,TG_GLO,TG_SEQ,TG_PAGES };
enum { TG_JUMBLE_MS=700 };
typedef struct {
    Program song;
    int page,patch,lane,play,pos,arm,left,wheel,has_save,preview;
    unsigned held,buttons,last[4],mask[4];
    uint32_t message_end,seq_start;
    int seq_arm;
    int bank,slot,source,save_arm,writing;
    uint32_t save_start,quiet_since;
    int queued,failed;
#ifdef PLAT_HOST
    unsigned jumbles;
#endif
    const char *message;
} TPanel;
extern TPanel ui;
extern const uint8_t t_white[16],t_black[11],t_pages[TG_PAGES];
void tg_init(void);
void tg_input(uint32_t buttons,uint32_t keys,const unsigned char *vel,const int *move);
void tg_view(void);
void tg_audio(int32_t *lr,unsigned n,unsigned master);
void tg_panic(void);
int tg_note(int d);
static inline int tg_len(int i){
    return ui.song.pitch[i].length?ui.song.pitch[i].length:ui.song.t[i].len;
}

enum { TG_SLOTS=6, TG_OPEN_MS=700, TG_WRITE_MS=1000, TG_IDLE_MS=1500 };
void grooves_init(void);
int grooves_flush(void);
int grooves_queue(int slot,const Program *p);
const Program *grooves_get(int slot);
int grooves_blocked(void);
unsigned grooves_mask(void);
void tg_flush_if_idle(void);
