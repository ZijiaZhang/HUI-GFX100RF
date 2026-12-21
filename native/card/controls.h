#ifndef GFX_CONTROLS_H
#define GFX_CONTROLS_H
#include <stdint.h>
#include "focus.h"
enum Field {
    FIELD_F, FIELD_SS, FIELD_ISO, FIELD_MODE, FIELD_EV, FIELD_FILM, FIELD_WB,
    FIELD_SIZE, FIELD_RATIO, FIELD_COUNT, FIELD_AF
};
enum { IRIS=1, SPEED=2, SENSITIVITY=3, COMP=4 };
static inline unsigned steps(unsigned field) {
    static const uint8_t n[]={0,17,14,22,19};
    return field<=COMP?n[field]:0;
}
enum { PASS=0, HOME=1, PICK=2, MAIN=3, CATEGORY=4, FOCUS=5 };
struct DisplayState {
    uint32_t submitted, live, menus;
    int values[11];
    volatile unsigned page, field;
    unsigned touches, remapped, applied, opens, releases;
    unsigned selected[4];
    unsigned held, to_x, to_y;
    unsigned last_x,last_y,last_setting, last_index;
    unsigned mode, key, depth, item, count, transitions, trace[24];
};
extern struct DisplayState screen;
/* Private to this SD session. Separate from the stable control/dial ABI. */
struct Navigation {
    volatile unsigned covered;
    unsigned grid, category, next, hide_badge, no_motion;
    int shift;
    unsigned remaining, animations, extra_frames;
    unsigned main_draws, category_draws, categories, routed;
    unsigned commits, opaque_commits, hidden, restored, last_input, last_output;
    unsigned last_mask, last_opaque, native_opens;
};
extern struct Navigation nav;
enum { STEP_PX=112, TICK_CENTER=512, HEADER=116, SCALE_TOP=395 };
struct Editor {
    unsigned active, preview, start, tracking, moved;
    int offset;
    unsigned motions, slides, ticks, previews, drawn, queued, requests, errors;
    unsigned cursor, first, code, focus_draws, focus_mask, picks, last_item, requested;
    unsigned focus_slot, valid, checked, mismatched, last_code;
    unsigned language, english, origin, switched, hub;
};
extern struct Editor editor;
void slider_begin(unsigned field);
int gfx_english(void);
void gfx_menu(uint32_t *p, unsigned category, const unsigned *selected);
int gfx_shift_x(void);
unsigned gfx_layers(uintptr_t address, unsigned enabled);
unsigned gfx_repeat(void);
void gfx_boot_badge(uint32_t *p);
void gfx_dashboard(uint32_t *p,const int *v,const unsigned *selected);
void gfx_picker(uint32_t *p,unsigned field,unsigned selected,unsigned preview,int offset);
void read_values(int *values, const unsigned *selected);
void read_choices(unsigned *choices);
void gfx_contact(void *contact);
#endif
