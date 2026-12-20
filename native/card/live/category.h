#ifndef GFX_LIVE_CATEGORY_H
#define GFX_LIVE_CATEGORY_H

/* Coordinates are relative to the unscrolled LCD. The rows keep their
   physical Q indices even when a group heading or note adds space. */
enum { CATEGORY_TOP=114, CATEGORY_STEP=102, GENERAL_STEP=128,
       CATEGORY_NOTE_Y=59, CATEGORY_NOTE_BOTTOM=CATEGORY_NOTE_Y+36 };
enum { COLOR_MENU=4, POWER_MENU=5, COLOR_DR_ROW=4, MAIN_COUNT=9 };
/* Generated together with the captions and icons from LIVE_GRID. */
extern const uint8_t main_categories[MAIN_COUNT];

/* A single table drives painting, tap targets and dial selection. An action
   of zero means the original Q row. The high range holds absolute indices
   into setting_items, so these actions must not be truncated to one byte. */
struct CategoryRow {
    uint16_t y,action;
    unsigned char group,note;
};
/* Group and note IDs start at 1. Extra headings use the bilingual
   catalog directly. Group numbers and item indices are zero-based there. */
enum { CATALOG_HEADING=32 };
#define FIELD_ROW(y,i) {y,PREF_FIELD+i,0,0}
#define FIELD_HEAD(y,i,g) {y,PREF_FIELD+i,CATALOG_HEADING+g,0}
#define GROUP_ROW(y,g) {y,PREF_GROUP+g,0,0}
static const struct CategoryRow exposure_rows[]={
    {190,0,0,1},{462,PREF_ADJUST+BODY_SHUTTER,9,0},
    {710,PREF_ADJUST+ISO_BANK,10,0},{812,PREF_ADJUST+ISO_MAX,0,0},
    {914,PREF_ADJUST+ISO_BASE,0,0},{1016,PREF_ADJUST+ISO_SLOW,0,0},
    {1247,0,1,0},{1349,0,0,0},{1451,0,0,0},{1682,PREF_METER,2,0},{1784,PREF_DRIVE,0,0},
    FIELD_ROW(1886,17),FIELD_ROW(1988,18),FIELD_ROW(2090,19),
    FIELD_ROW(2192,20),FIELD_ROW(2294,25),GROUP_ROW(2396,3)
};
static const struct CategoryRow category_focus_rows[]={
    {256,0,3,0},{358,PREF_ADJUST+BODY_AF_SOUND,0,0},{460,PREF_ADJUST+BODY_AF_LIGHT,0,0},
    {562,0,0,0},{664,0,0,0},{895,PREF_ADJUST+BODY_MF_ASSIST,11,0},
    {997,PREF_ADJUST+BODY_PEAK_COLOR,0,0},{1099,PREF_ADJUST+BODY_PEAK_STRENGTH,0,0},
    {1255,PREF_TOUCH,0,2},GROUP_ROW(1455,19),
    FIELD_HEAD(1686,48,5),FIELD_ROW(1788,49),FIELD_ROW(1890,50),FIELD_ROW(1992,51),
    FIELD_ROW(2094,52),FIELD_ROW(2196,53),FIELD_ROW(2298,54),FIELD_ROW(2400,55),
    FIELD_ROW(2502,56),FIELD_ROW(2604,57),FIELD_ROW(2706,58),FIELD_ROW(2808,59),
    GROUP_ROW(2910,6),GROUP_ROW(3012,7),GROUP_ROW(3114,8),
    FIELD_HEAD(3345,92,9),FIELD_ROW(3447,93),FIELD_ROW(3549,94),
    FIELD_ROW(3651,95),FIELD_ROW(3753,96),FIELD_ROW(3855,97)
};
static const struct CategoryRow quality_rows[]={
    {190,0,0,0},{346,0,0,3},{618,0,4,4},
    FIELD_HEAD(890,0,0),FIELD_ROW(992,1),FIELD_ROW(1094,2),FIELD_ROW(1196,3),
    FIELD_ROW(1298,4),FIELD_ROW(1400,5),FIELD_ROW(1502,6)
};
static const struct CategoryRow color_rows[]={
    {256,0,5,0},{358,0,0,0},{460,0,0,0},{562,0,0,0},
    {804,0,6,0},{906,0,0,0},{1008,0,0,0},
    FIELD_HEAD(1239,7,1),FIELD_ROW(1341,8),FIELD_ROW(1443,9),FIELD_ROW(1545,10),
    FIELD_ROW(1647,11),FIELD_ROW(1749,12),FIELD_ROW(1851,13),FIELD_ROW(1953,14),
    FIELD_ROW(2055,15),FIELD_ROW(2157,16)
};
static const struct CategoryRow power_rows[]={
    {190,PREF_ADJUST+BODY_POWER,0,0},
    FIELD_HEAD(421,151,16),FIELD_ROW(523,152),FIELD_ROW(625,153)
};
static const struct CategoryRow timer_rows[]={
    {190,0,0,6},
    FIELD_HEAD(462,21,2),FIELD_ROW(564,22),FIELD_ROW(666,23),FIELD_ROW(768,24)
};
static const struct CategoryRow flash_rows[]={
    {190,0,0,0},
    FIELD_HEAD(421,39,4),FIELD_ROW(523,40),FIELD_ROW(625,41),
    FIELD_ROW(727,42),FIELD_ROW(829,43),FIELD_ROW(931,44),
    FIELD_ROW(1033,45),FIELD_ROW(1135,46),FIELD_ROW(1237,47)
};
static const struct CategoryRow display_rows[]={
    {256,PREF_ADJUST+BODY_LCD,12,0},{424,PREF_ADJUST+BODY_EVF_AUTO,0,0},
    {526,PREF_ADJUST+BODY_EVF,0,0},{823,PREF_OVERLAYS,7,7},
    {969,PREF_LEVEL,0,0},{1200,PREF_MOTION,8,8},
    GROUP_ROW(1400,10),GROUP_ROW(1502,11),GROUP_ROW(1604,12),
    GROUP_ROW(1706,13),GROUP_ROW(1808,14)
};
static const struct CategoryRow general_rows[]={
    {178,PREF_TOUCH,0,0},{306,PREF_OVERLAYS,0,0},{434,PREF_PROFILE,0,0},
    {562,PREF_LEVEL,0,0},{690,PREF_MOTION,0,0},{818,PREF_ABOUT,0,0},
    GROUP_ROW(1010,15),GROUP_ROW(1138,17),GROUP_ROW(1266,18),GROUP_ROW(1394,20),
    GROUP_ROW(1522,21),GROUP_ROW(1650,22),GROUP_ROW(1778,23),GROUP_ROW(1906,24)
};
#undef FIELD_ROW
#undef FIELD_HEAD
#undef GROUP_ROW

/* Keep the original category IDs. Empty IDs were folded into Color and
   General, so they have no independently navigable rows. */
static const struct CategoryRow *const category_layout[]={
    [1]=exposure_rows,[2]=category_focus_rows,[3]=quality_rows,[COLOR_MENU]=color_rows,
    [POWER_MENU]=power_rows,[7]=timer_rows,[8]=flash_rows,[10]=display_rows,[11]=general_rows
};
static inline unsigned category_rows(unsigned c) {
#define ROWS(table) (sizeof(table)/sizeof *(table))
    static const unsigned char count[]={
        [1]=ROWS(exposure_rows),[2]=ROWS(category_focus_rows),[3]=ROWS(quality_rows),
        [COLOR_MENU]=ROWS(color_rows),[POWER_MENU]=ROWS(power_rows),[7]=ROWS(timer_rows),
        [8]=ROWS(flash_rows),[10]=ROWS(display_rows),[11]=ROWS(general_rows)
    };
#undef ROWS
    return c<sizeof count?count[c]:0;
}
static inline unsigned preference(unsigned c,unsigned row) {
    return row<category_rows(c)?category_layout[c][row].action:0;
}
static inline int category_y(unsigned c,unsigned row) {
    return row<category_rows(c)?category_layout[c][row].y:-1;
}
static inline int category_limit(unsigned c) {
    unsigned n=category_rows(c);
    if(!n) return 0;
    int tail=c==11?GENERAL_STEP/2:category_layout[c][n-1].note?116:78;
    int extra=category_y(c,n-1)+tail-682;
    return extra>0?extra:0;
}
/* A subtitle belongs to the same row as its label. Keep section headings
   and the rule between groups outside both the highlight and hit area. */
static inline int category_radius(unsigned c) {
    return (c==11?GENERAL_STEP:CATEGORY_STEP)/2;
}
static inline int category_bottom(unsigned c,unsigned row) {
    return category_layout[c][row].note?CATEGORY_NOTE_BOTTOM:category_radius(c);
}
static inline unsigned category_hit(unsigned c,int y) {
    for(unsigned i=0;i<category_rows(c);++i) {
        int d=y-category_y(c,i);
        if(d>=-category_radius(c) && d<category_bottom(c,i)) return i;
    }
    return ~0u;
}
#endif
