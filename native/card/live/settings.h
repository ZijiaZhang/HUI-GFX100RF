#ifndef GFX_LIVE_SETTINGS_H
#define GFX_LIVE_SETTINGS_H
/* Rows that have no native Q tile. Keep the menu renderer and touch
   dispatcher in agreement. Heading and link text use the same alphabet. */
enum { PREF_TOUCH=1, PREF_LEVEL, PREF_ABOUT, PREF_AF, PREF_METER, PREF_DRIVE,
       PREF_PROFILE, PREF_OVERLAYS, PREF_MOTION,
       PREF_GROUP=64, PREF_FIELD=128 };
/* Map visible rows back to the fixed row names and Q routes only after
   dispatching non-Q settings. Exposure compensation stays first. */
static inline unsigned native_row(unsigned c,unsigned row) {
    if(c==1) return row?row-6:3;
    if(c==2 && row) return row-2;
    return row;
}
#endif
