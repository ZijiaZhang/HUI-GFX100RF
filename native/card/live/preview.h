#ifndef GFX_LIVE_PREVIEW_H
#define GFX_LIVE_PREVIEW_H
#include <stddef.h>
#include <stdint.h>

/* Only fields the stock vector constructor reads. Colours include six RGBA
   slots owned by the camera, used for transparency, selection and warnings. */
struct IconSource {
    uint64_t prefix;
    uintptr_t vector;
    uint64_t reserved;
    uint32_t kind;
    uint32_t colours[24];
};
struct IconLayout {
    uint8_t reserved[20], layer, padding[35];
    uint32_t id;
};
_Static_assert(offsetof(struct IconSource, colours)==0x1c, "Icon palette moved");
_Static_assert(offsetof(struct IconLayout, id)==0x38, "Icon ID moved");

enum { LIVE_CAPACITY=192 };
int live_lcd(void);
int live_display(void);
unsigned live_word(uintptr_t address);
/* These are four still exposure programs, not a single photo/movie flag.
   Changing from aperture priority (35) to manual (36) updates this word. */
static inline int photo_program(void) {
    return live_word(0x2849358)-33u<4;
}
enum Group {
    MODE, SCALE, POINTER, APERTURE, IRIS_DIGITS, TIME_DIGITS, ISO_LABEL,
    ISO_DIGITS, AF, CARD, REMAINING, WB, POWER, RECOGNITION, HDR, AE_LOCK, AF_LOCK, GROUPS
};
struct LayoutReport {
    unsigned visits, lcd_frames, moved, hidden, passed, stock_hidden, in_frame, restored;
    unsigned groups[GROUPS], last[GROUPS], frame_counts[GROUPS];
    unsigned wb, power, ac, roles, paint, date, other, display;
};
enum { BASIC, GRAPH, THIRDS, RANGE, LEVEL, COMBINED };
enum { GRAPH_W=286, GRAPH_H=119, GRAPH_HOME=32|(454<<16) };
struct Guides {
    unsigned preset, key_down, changes, hist, origin, start, ticks, drags;
    unsigned shown, graph_items, lines, scale_items, layout_passes, grid_paints;
};
void live_refresh(void);
struct LiveInput {
    unsigned targets, action, origin, moved, request, age, direct;
    unsigned accepted[4], cancelled, pulses, wb_taps, last_age, wb_hold;
};
int live_start(unsigned x,unsigned y);
void live_move(unsigned x,unsigned y,int down);
int live_picker(int root);
struct Spirit {
    unsigned marker;
    volatile uint32_t sample;
    unsigned observed, custom, valid, dialog;
    int zero[2];
    unsigned presses, calibrations, drawings, both, visible, paints;
    int delta[2];
};
enum { LEVEL_MAGIC=0x584c564c, POSE_TAG=0x5a };
enum { SPIRIT_PAGE=6, WB_PAGE=7 };
enum { WB_ITEM=1659 };
/* A list window can be scrolled without changing the camera setting.
   Only the native cursor and WB type count as an applied preset. */
enum { WB_ROWS=5, WB_COUNT=14, WB_MANUAL=6, WB_TOP=143, WB_STEP=90, WB_SPLIT=532 };
struct White {
    unsigned type, kelvin, first, origin, axis, moved;
    int start, temperature, tint;
    unsigned target, hold, point, age, previous, sent_from, errors, scrolls;
    unsigned edit, attempts, applied, failed, saved_k;
    int red, blue, shown_red, shown_blue;
    unsigned result, active, busy, rejected;
};
struct BodyPose {
    unsigned packed, source, roll, pitch, timer, ready, fault, pitch_fault;
    unsigned reads, accepted, unavailable, unstable;
};
enum { METER_PAGE=8, DRIVE_PAGE, TOUCH_PAGE, VIEWS_PAGE, MIX_PAGE, INTERVAL_PAGE };
#include "interval_settings.h"
#include "selectors.h"
#include "adjustments.h"
#include "settings.h"
#include "category.h"
enum { UNAVAILABLE_PAGE=15 };
enum { SETTINGS_PAGE=18, SETTINGS_CONTACT=11, SETTINGS_TOP=CATEGORY_TOP,
       SETTINGS_STEP=CATEGORY_STEP, SETTINGS_VISIBLE=(682-SETTINGS_TOP)/SETTINGS_STEP,
       SETTINGS_BACK=256 };
static inline int settings_limit(unsigned count) {
    int limit=(int)count*SETTINGS_STEP+SETTINGS_TOP+18-682;
    return limit>0?limit:0;
}
struct SettingsPanel {
    unsigned depth, group, item, count, current, request, gesture, error;
    unsigned reads, writes, failures, last_key, last_index, blocked;
    int pos[3];
    uint8_t values[16], enabled[255], wait_scans;
};
void settings_open_group(unsigned group);
void settings_open_item(unsigned item,unsigned row);
void settings_move(unsigned x,unsigned y,int down);
void settings_down(unsigned y);
void settings_dialog(uint32_t *canvas);
void unavailable_dialog(uint32_t *canvas);
enum { INTERVAL_EDIT=17 };
struct IntervalPanel {
    unsigned open,valid;
    struct IntervalValues value;
    unsigned status,count,next,starts,stops,fault;
    int steps;
};
struct Shooting {
    unsigned version, modal, command, choice, enter, meter, drive, timer, touch;
    int ev10;
    unsigned valid, commits, failures, error, skip, mix, frame, updates, last, drive_slot;
};
int shoot_start(unsigned x,unsigned y);
void shoot_move(unsigned x,unsigned y,int pressed);
void shooting_dialog(uint32_t *canvas,unsigned page);
int drive_open(void);
unsigned drive_switch(unsigned line,unsigned raw);
unsigned drive_read(void);
int drive_commit(unsigned row);
int drive_option(unsigned row,unsigned slot);
unsigned drive_slot(unsigned row);
static inline unsigned option_count(unsigned row) {
    return row==1?2:row==3 || row==4?3:row==5?4:0;
}
/* The native shutter-on-touch mode (1) has no entry in this picker. */
static inline unsigned touch_row(unsigned code) {
    return code==1?~0u:code?code-1:0;
}
int drive_menu_ready(void);
/* The rear LCD keeps its parent menu while the camera switches between
   Q and DRIVE. Only the native menu can accept a setting change. */
enum DriveRoute { DRIVE_NONE, DRIVE_OPENING, DRIVE_OWNED, DRIVE_CLOSING, DRIVE_REOPEN };
int drive_cover(int q,int root,int drive,int live,int ready);
struct Pager {
    int offset, start, target, last, speed, paint_x;
    unsigned moving, remaining, tick, drawing, frames, commits, returns;
    unsigned dial, clip_top, clip_bottom, interrupted, down_tick;
};
enum { PAGE_WIDTH=1024, PAGE_CONTACT=8, DRAGGING=1, DISMISSED=2 };
void page_begin(void);
void page_move(unsigned x,unsigned y,int down);
/* Shared only by vertical option lists. Sample time is the body's Q scan,
   distinct from the refresh cadence used to draw the coast. */
struct ListScroll {
    unsigned page, frames, duration, tick, started, samples, caught;
    int pos, from, target, anchor, step, limit;
    struct { unsigned time; int pos; } history[5];
};
int scroll_begin(unsigned page,int y);
void scroll_cancel(void);
int scroll_repeat(void);
void gfx_pages(uint32_t *p,int offset);
/* A native menu tap is queued only after the gesture finishes. */
enum { MENU_TAP, MENU_SCROLL, MENU_BACK, MENU_CANCEL, MENU_SWIPE, MENU_SCALE };
struct MenuInput {
    unsigned kind, group, target, page, item, hold, age;
    unsigned focus_page, focus_group, selected, dim, pressed;
    unsigned cursor_page, cursor_id, rotations, confirms;
    unsigned key_page, key_down, stable[4], sample[4], physical;
    unsigned rear_down, rear_press, rear_turns, front_turns, passthrough;
    unsigned head, tail, drops, events[16], last_key;
};
void dial_poll(void);
void menu_drag(unsigned x,unsigned y,int pressed);
void menu_tap(unsigned x,unsigned y);
void menu_defer(unsigned x,unsigned y);
int menu_command(int turn,int press);
unsigned menu_point(unsigned page,unsigned row);
void menu_cursor(uint32_t *canvas,unsigned page);
struct ExposureReturn {
    unsigned program, started, seen, samples;
    uint8_t back, field;
};
_Static_assert(sizeof(struct ExposureReturn)==20,"exposure return diagnostics ABI");
void exposure_change(unsigned field,unsigned option);
void exposure_cancel(void);
int exposure_cover(int q,int root,int size_menu,int live);
struct MenuActivity {
    unsigned x,y,requested,last,power_off,standby,power_save;
};
struct LiveReport {
    unsigned calls, other_screen, other_mode, unknown, mismatch, replaced, failed, opaque;
    unsigned last_mode, last_key, last_output;
    unsigned hits[LIVE_CAPACITY];
    unsigned busy;
    struct LayoutReport layout;
    struct LiveInput input;
    struct Guides view;
    unsigned wb_frames, wb_routes;
    struct Spirit spirit;
    struct White white;
    struct BodyPose body;
    struct Shooting shot;
    unsigned drive_remaining, drive_started, back;
    unsigned auto_f, auto_ss, auto_iso, electronic;
    int meter10;
    unsigned meter_valid;
    struct IntervalPanel interval;
    struct Selector selector;
    unsigned unavailable, opening, guard_back, drive_pending;
    int wb_offset;
    struct Pager pager;
    struct ListScroll scroll;
    unsigned lcd_status;
    int category_y;
    struct MenuInput menu;
    unsigned level_ready, roll_x, pitch_y;
    unsigned hidden_link, hidden_shutter, hidden_eye;
    struct Adjustment adjust;
    struct ExposureReturn exposure_return;
    struct SettingsPanel settings;
    struct MenuActivity activity;
    struct SettingRows {
        unsigned category,row,preview,start,direct,wheel;
        int offset;
        uint8_t values[224],locked[224];
    } fields;
    /* Append only. Keep the preceding simulator diagnostics at their original offsets. */
    unsigned focus_choices,focus_delay;
    uint8_t settings_retry,adjust_retry,adjust_target,selector_delay;
    unsigned picture_status;
    struct FocusInput {
        unsigned group,first,pending,age,sent,error;
    } af;
    unsigned adjust_wait,shot_wait;
};
_Static_assert(offsetof(struct LiveReport,activity)==0xb48,"activity diagnostics ABI");
_Static_assert(offsetof(struct LiveReport,settings)==0x9f4,"settings diagnostics ABI");
_Static_assert(offsetof(struct LiveReport,scroll)==0x7dc,"list diagnostics ABI");
_Static_assert(offsetof(struct LiveReport,unavailable)==0x780,"menu diagnostics ABI");
_Static_assert(offsetof(struct LiveReport,selector)==0x648,"selector diagnostics ABI");
_Static_assert(offsetof(struct LiveReport,shot)==0x5a4,"shooting diagnostics ABI");
_Static_assert(offsetof(struct LiveReport,spirit.sample)==0x4c0,"simulator pose ABI");
extern struct LiveReport live_report;
/* Area, face/eye and subject row plus one, in a single snapshot. Zero is unknown. */
static inline unsigned focus_choice(unsigned group) {
    return ((__atomic_load_n(&live_report.focus_choices,__ATOMIC_ACQUIRE)>>(4*group))&15u)-1u;
}
static inline void menu_activity(void) {
    __atomic_store_n(&live_report.activity.requested,1,__ATOMIC_RELEASE);
}
static inline int scroll_active(void) {
    return __atomic_load_n(&live_report.scroll.frames,__ATOMIC_ACQUIRE)!=0;
}
static inline unsigned live_layers(unsigned preset) {
    if(preset==COMBINED) return live_report.shot.mix?live_report.shot.mix:7;
    return preset<COMBINED?1u|(1u<<preset):1u;
}
void white_dialog(uint32_t *canvas);
void white_move(unsigned x,unsigned y,int pressed);
void spirit_dialog(uint32_t *canvas);
static inline int spirit_pose(int *axis,int relative) {
    struct Spirit *s=&live_report.spirit;
    unsigned v=__atomic_load_n(&live_report.body.packed,__ATOMIC_ACQUIRE);
    if(!v) v=s->sample;
    int x=(int)(v&4095)-900, y=(int)((v>>12)&4095)-900;
    if((v>>24)!=POSE_TAG || x>900 || y>900) return 0;
    axis[0]=x; axis[1]=y;
    if(relative && s->custom && s->valid) {
        axis[0]-=s->zero[0];
        axis[1]-=s->zero[1];
    }
    return 1;
}
static inline int spirit_offset(int n) {
    if(n>=-3 && n<=3) return 0;
    return n>100?-150:n< -100?150:-n*3/2;
}
/* The angle pair is sampled once for both axes, even when the camera
   has removed its metering, DR, film or aspect ratio icons. */
static inline int spirit_snapshot(void) {
    struct Spirit *s=&live_report.spirit;
    int ready=spirit_pose(s->delta,1);
    if(!ready) s->delta[0]=s->delta[1]=0;
    s->both=ready && !spirit_offset(s->delta[0]) && !spirit_offset(s->delta[1]);
    return ready;
}
void spirit_live(uint32_t *canvas,int ready);
int stock_create_icon(void *obj, const struct IconSource *source);
int live_create(void *obj, const struct IconSource *source, const struct IconLayout *layout);
#endif
