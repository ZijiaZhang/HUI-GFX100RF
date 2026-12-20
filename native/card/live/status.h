#ifndef GFX_LIVE_STATUS_H
#define GFX_LIVE_STATUS_H
#include "preview.h"

/* The Q screen replaces the live scene. Keep one complete sample of
   the last native LCD objects, without retaining pointers to them. */
enum { STATUS_MF=1, STATUS_AFC, STATUS_AFS, STATUS_AC=6 };
enum { STATUS_SLOT_SHIFT=17, STATUS_AF_SHIFT=19, STATUS_POWER_SHIFT=21 };

/* Do not reuse the previous shot count after changing size, JPEG quality
   or RAW mode. The next native live display will publish a new count. */
static inline unsigned status_format(void) {
#ifdef GFX_CAMERA_OSD
    return ((live_word(0x2849468)&7)<<24) | ((live_word(0x2849470)&3)<<27) |
           ((live_word(0x2849478)&3)<<29);
#else
    return 0;
#endif
}

static inline unsigned status_word(unsigned slot,unsigned remaining,
                                   unsigned focus,unsigned power) {
    /* A real zero is distinct from a missing or ambiguous count. */
    unsigned count=remaining<=99999?remaining+1:0;
    return status_format() | (power<<STATUS_POWER_SHIFT) | (focus<<STATUS_AF_SHIFT) |
           (slot<<STATUS_SLOT_SHIFT) | count;
}

static inline unsigned status_film(void) {
#ifdef GFX_CAMERA_OSD
    /* Active photo enum in selector row order.
       The Q code and the film engine's active enum differ. */
    static const uint8_t active[]={0,3,1,13,22,12,11,19,21,18,20,14,16,15,17,7,9,8,10,5};
    unsigned id=live_word(0x284949c);
    for(unsigned i=0;i<sizeof active;i++) if(active[i]==id) return i;
#else
    for(unsigned i=0;i<OPTIONS;i++)
        if(selector_code(FILM,i)==live_report.selector.parent[FILM]) return i;
#endif
    return OPTIONS;
}

static inline unsigned status_size(void) {
#ifdef GFX_CAMERA_OSD
    unsigned size=live_word(0x2849468);
    return size==4?0:size; /* The body forces Large in this mode. */
#else
    return live_report.selector.parent[SIZE]-32;
#endif
}

#endif
