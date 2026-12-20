/* Reuse the Q page's typography and clip/translation during page swipes. */
#include "status.h"
static void sp_border(uint32_t *,int,int,int,int,int,uint32_t);
static void film_icon(uint32_t *,int,int,unsigned,int);

static unsigned lcd_status(void) {
    return __atomic_load_n(&live_report.lcd_status,__ATOMIC_ACQUIRE);
}

static void status_power(uint32_t *p) {
    unsigned level=(lcd_status()>>STATUS_POWER_SHIFT)&7;
    if(level==STATUS_AC) {
        /* A plug is an external supply, not a battery percentage. */
        rect(p,970,8,3,9,INK);
        rect(p,982,8,3,9,INK);
        rect(p,965,17,25,10,INK);
        rect(p,969,27,17,4,INK);
        rect(p,976,31,3,8,INK);
    } else if(level && level<=5) {
        sp_border(p,947,12,46,24,2,INK);
        rect(p,994,19,4,10,INK);
        for(unsigned i=0;i<level;i++) rect(p,951+8*i,16,6,16,INK);
    }
}

static void status_focus(uint32_t *p,unsigned sample) {
    unsigned focus=(sample>>STATUS_AF_SHIFT)&3;
    if(!focus) {
        ink(p,IMG_D_DASH,222,108,CENTER,DIM_TEXT);
        return;
    }
    int x=focus==STATUS_MF?222:206;
    rect(p,x-34,85,68,44,INK);
    ink(p,focus==STATUS_MF?IMG_D_MF_BOX:IMG_D_AF_BOX,x,107,CENTER,INVERTED_TEXT);
    if(focus!=STATUS_MF) mark(p,focus==STATUS_AFS?IMG_D_TAG_2:IMG_D_WBC_8,261,107,CENTER);
}

static void status_picture(uint32_t *p) {
    unsigned film=status_film(),size=status_size();
    if(film<OPTIONS) {
        unsigned id=IMG_D_VALUE_0+film;
        mark(p,id,992,450,RIGHT);
        int x=992-masks[id].w-34;
        /* Keep the full name of long stocks inside the FILM hit area. */
        if(x>=698) film_icon(p,x,450,film,WHITE_TEXT);
    } else mark(p,gfx_english()?IMG_D_FILM:IMG_D_FILM_ZH,992,450,RIGHT);
    mark(p,IMG_CROP,851,514,CENTER);
    mark(p,gfx_english()?IMG_D_SIZE:IMG_D_SIZE_ZH,900,514,CENTER);
    mark(p,size<3?IMG_D_TAG_0+size:IMG_D_DASH,992,514,RIGHT);
}

static int status_storage(uint32_t *p,unsigned sample) {
    unsigned slot=(sample>>STATUS_SLOT_SHIFT)&3;
    unsigned count=sample&0x1ffff;
    if(!slot || slot>2) return 0;
    int start=535;
    if(count && (sample>>24)==(status_format()>>24))
        start=digits(p,551,622,SENSITIVITY,count-1,IMG_D_CELL_0,CENTER,WHITE_TEXT);
    else ink(p,IMG_D_DASH,551,622,CENTER,DIM_TEXT);
    for(int i=0;i<2;i++) {
        int x=i?1102-start+13:start-16;
        rect(p,x,602,3,40,INK);
        rect(p,x-(i?6:0),602,9,3,INK);
        rect(p,x-(i?6:0),639,9,3,INK);
    }
    mark(p,IMG_D_CARD,659,607,CENTER);
    mark(p,IMG_D_SCALE_0+slot,659,635,CENTER);
    return 1;
}
