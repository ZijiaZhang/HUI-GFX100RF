#ifndef GFX_LIVE_SELECTORS_H
#define GFX_LIVE_SELECTORS_H

/* Photo Q on 1.14. Distinguish the physical slot, display order and
   firmware SETP code. Film, size and timer in particular are sparse. */
enum { SELECT_PAGE=14, QUALITY=0, SIZE, NOISE, FILM, COLOR, SHARPNESS, RANGE_DR,
       HIGHLIGHT, SHADOW, TIMER, FLASH, CUSTOM, SELECT_END };
enum { SELECT_COUNT=SELECT_END-QUALITY, OPTIONS=20, LIST_TOP=118, LIST_STEP=88,
       PARENT_REFRESH=0x100,
       LIST_ROWS=6, RULE_STEP=106 };
struct SelectorMenu {
    uint16_t key;
    uint8_t slot, title, count;
};
extern const struct SelectorMenu selectors[SELECT_COUNT];
/* Right-hand popovers for single-value choices. Numeric image
   tuning still uses a precise horizontal scale. */
enum { WHEEL_X=320,WHEEL_END=984,WHEEL_TOP=116,WHEEL_BOTTOM=566,
       WHEEL_MID=341,WHEEL_STEP=104 };
static inline int wheel_selector(unsigned kind) {
    return kind==QUALITY || kind==SIZE || kind==TIMER || kind==RANGE_DR || kind==FLASH;
}
/* D_SELECT captions in extra_assets.py. Wheel rows live in menu_assets.py. */
enum { SEL_NONE, SEL_UNAVAILABLE, SEL_PROFILES, SEL_CANCEL, SEL_SAVE,
       SEL_EMPTY, SEL_SAVED, SEL_SAVE_PROMPT, SEL_UPDATE };
static inline int wheel_contains(unsigned x,unsigned y) {
    return x>=WHEEL_X && x<WHEEL_END && y>=WHEEL_TOP && y<WHEEL_BOTTOM;
}
/* Match the painted bands exactly. The upper edge of the highlight is
   part of the current row, and its lower edge starts the next row. */
static inline int wheel_tap_delta(int y) {
    int d=y-WHEEL_MID;
    return (d+(d<0?1-WHEEL_STEP/2:WHEEL_STEP/2))/WHEEL_STEP;
}
static inline int numeric_selector(unsigned kind) {
    return kind==NOISE || kind==COLOR || kind==SHARPNESS || kind==HIGHLIGHT || kind==SHADOW;
}
static inline unsigned selector_code(unsigned kind,unsigned row) {
    static const uint8_t film[]={0,3,1,14,17,13,12,15,16,18,19,21,23,22,24,8,10,9,11,5};
    if(kind==FILM && row<OPTIONS) return film[row];
    if(kind==SIZE) return 32+row;
    if(kind==NOISE) return 8-row;
    if(kind==TIMER && row<2) return 1-row;
    return row;
}
struct Selector {
    unsigned opened,requested,verified,failed,blocked,index,allowed;
    unsigned desired[SELECT_COUNT],actual[SELECT_COUNT],initial[SELECT_COUNT];
    unsigned prompt,prior,first,start,moved,preview,target,age,hold,point,sent,waiting;
    unsigned gestures,scrolls,reads,error,saved,origin,draws;
    int offset;
    unsigned empty,registered;
    unsigned category,parent[SELECT_COUNT];
};
/* empty is the profile scan state. prompt holds the 1-based slot and,
   only for an explicit update of the active preset, PROFILE_REPLACE. */
enum { PROFILE_SCAN=1, PROFILE_READY, PROFILE_MANUAL, PROFILE_REPLACE=8 };
static inline int profile_blank(const struct Selector *s,unsigned slot) {
    return s->empty>=PROFILE_READY && slot<7 && !(s->registered&(1u<<slot));
}
extern unsigned stock_profile_active(unsigned movie);
extern unsigned stock_profile_target(void);
extern void stock_profile_edit(unsigned target);
extern unsigned stock_profile_exists(unsigned target);
extern void stock_profile_save(void);
int selector_open(unsigned key,unsigned slot);
int selector_disabled(unsigned slot);
void selector_dialog(uint32_t *p);
void selector_down(unsigned x,unsigned y);
void selector_move(unsigned x,unsigned y,int pressed);
#endif
