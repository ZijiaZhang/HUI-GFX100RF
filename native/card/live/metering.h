#ifndef GFX_LIVE_METERING_H
#define GFX_LIVE_METERING_H

/* GFX100RF 1.14 still photography. Run on the menu task. The stock
   availability check queries the parent menu and FUNCLOCK_AE. */
#include "preview.h"
extern unsigned stock_param_allowed(unsigned key,unsigned index);
extern unsigned stock_param_get(unsigned key);
extern void stock_param_set(unsigned key,unsigned index);
extern unsigned stock_setting(unsigned key,unsigned factory);

enum { METERING_KEY=1732, METERING_COUNT=4, METERING_UNAVAILABLE=METERING_COUNT };

static inline unsigned metering_read(void) {
    /* 0x18694f8 lists Multi, Center-weighted, Spot, Average. The stored
       indices and the active photometry enum differ for the last three. */
    static const unsigned char active[METERING_COUNT]={0,3,1,2};
    if(!photo_program()) return METERING_UNAVAILABLE;
    unsigned index=stock_param_get(METERING_KEY);
    if(index>=METERING_COUNT || live_word(0x2849434)!=active[index])
        return METERING_UNAVAILABLE;
    return index;
}

static inline int metering_allowed(unsigned index) {
    /* The 1.14 caller at 0x2df2bbc proceeds only on a zero status.
       Index 4 is a menu-level query, never a selectable option. */
    return index<METERING_COUNT && photo_program() &&
           stock_param_allowed(METERING_KEY,index)==0;
}

static inline int metering_commit(unsigned index) {
    if(!metering_allowed(index)) return 0;
    unsigned current=metering_read();
    /* A temporary override can make active metering differ from the
       selected profile. Leave that state to the original menu. */
    if(current>=METERING_COUNT || stock_setting(METERING_KEY,0)!=current) return 0;
    if(index==current) return 1;
    /* SETPARAM branch 0x2e70700 synchronizes the active mode, profile,
       spot flag and exposure refresh. It has no success return code. */
    stock_param_set(METERING_KEY,index);
    return metering_read()==index && stock_setting(METERING_KEY,0)==index;
}

#endif
