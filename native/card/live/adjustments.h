#ifndef GFX_LIVE_ADJUSTMENTS_H
#define GFX_LIVE_ADJUSTMENTS_H
/* Additional still-photo settings live on the existing Q root. The bank
   selects which Auto ISO memory is edited, never the camera's ISO dial. */
enum { BODY_SHUTTER, BODY_AF_LIGHT, BODY_AF_SOUND, BODY_MF_ASSIST,
       BODY_PEAK_COLOR, BODY_PEAK_STRENGTH, BODY_LCD, BODY_EVF, BODY_POWER, BODY_EVF_AUTO,
       BODY_COUNT, ISO_BANK=BODY_COUNT, ISO_MAX, ISO_BASE, ISO_SLOW, ADJUST_COUNT };
enum { ADJUST_PAGE=16, ADJUST_CONTACT=10, PREF_ADJUST=32 };
enum { BRIGHT_LEFT=140, BRIGHT_WIDTH=744, BRIGHT_Y=439 };
struct Adjustment {
    unsigned category,kind,bank,loaded,values[ADJUST_COUNT];
    unsigned count,allowed,preview,start,moved,request,error;
    int offset;
    unsigned written,failed,reads,last,verified[ADJUST_COUNT];
    unsigned dragging,position;
};
static inline int brightness(unsigned k) {return k==BODY_LCD || k==BODY_EVF;}
static inline int toggle_adjustment(unsigned k) {return k==BODY_AF_LIGHT || k==BODY_EVF_AUTO;}
enum { INLINE_LEFT=77, INLINE_WIDTH=870, INLINE_TOP=66 };
void adjust_open(unsigned kind);
int adjust_track(unsigned x,unsigned y,int pressed);
void adjust_move(unsigned x,unsigned y,int pressed);
void adjust_down(void);
void adjust_dialog(uint32_t *canvas);
#endif
