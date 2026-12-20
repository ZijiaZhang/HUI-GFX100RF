#ifndef GFX_LIVE_BODY_OPTIONS_H
#define GFX_LIVE_BODY_OPTIONS_H

/* Still-photo settings, GFX100RF 1.14. Include on the menu task after
   photo_root(). Row numbers belong to the new UI. The camera accepts
   native option indices and stores the first column of each option table
   (0x1c6f228 + key*8, translation at 0x13cb8f8). */
#include "adjustments.h"

static const struct BodyOption {
    uint16_t key;
    uint8_t count;
} body_options[BODY_COUNT]={
    [BODY_SHUTTER]={2418,3},     /* 0x18c8298  Mechanical, Electronic, M+E */
    [BODY_AF_LIGHT]={209,2},     /* 0x19069b8  Off, On (reversed) */
    [BODY_AF_SOUND]={293,4},     /* 0x195ab08  High, Medium, Low, Off */
    [BODY_MF_ASSIST]={2258,4},   /* 0x1944fa8  Off, Split, Prism, Peaking */
    [BODY_PEAK_COLOR]={2261,4},  /* 0x1945590  White, Red, Blue, Yellow */
    [BODY_PEAK_STRENGTH]={2261,2}, /* Low, High within each colour */
    [BODY_LCD]={313,11},         /* 0x197d478  -5..+5 */
    [BODY_EVF]={314,13},         /* 0x196a820  -7..+5, manual only */
    [BODY_POWER]={340,6},        /* 0x1961bb0  5m, 2m, 1m, 30s, 15s, Off */
    [BODY_EVF_AUTO]={323,2},     /* 0x196ae78  Manual, Auto (reversed) */
};

static inline unsigned body_count(unsigned kind) {
    return kind<BODY_COUNT?body_options[kind].count:0;
}

static unsigned body_stored(unsigned kind,unsigned index) {
    switch(kind) {
    case BODY_SHUTTER: return index==3?2:index;
    case BODY_AF_SOUND: return index^1;
    case BODY_PEAK_COLOR: case BODY_PEAK_STRENGTH: case BODY_POWER:
        return index<2?1-index:index;
    case BODY_LCD: case BODY_EVF:
        return index<2?13-index:index-2;
    default: return index;
    }
}

/* Check the native photo context and reject temporary overrides. Peaking
   has ONE colour/strength setting. Read it afresh to keep the other half. */
static unsigned body_check(unsigned kind,int initial) {
    if(kind>=BODY_COUNT || !photo_root()) return ~0u;
    /* 0x196ae78 selects 316 under Auto and 314 under Manual. */
    if(kind==BODY_EVF && (stock_param_get(323)!=1 || stock_setting(323,0)!=1))
        return ~0u;
    if((kind==BODY_PEAK_COLOR || kind==BODY_PEAK_STRENGTH) &&
       (live_word(0x284997c)!=2 || stock_setting(2258,0)!=3)) return ~0u;
    unsigned key=body_options[kind].key;
    unsigned i=stock_param_get(key);
    switch(kind) {
    case BODY_SHUTTER:
        /* 0x2e77ad8. Native index 2 is not offered on this body. */
        if((i>1 && i!=3) || live_word(0x28494cc)!=body_stored(kind,i)) return ~0u;
        break;
    case BODY_AF_LIGHT:
        if(i>1 || (live_word(0x288eba8)==3 && live_word(0x2849568)!=1-i))
            return ~0u;
        break;
    case BODY_MF_ASSIST:
        /* Split and microprism share mode 1. The prism branch at
           0x2e73dd4 also sets the split-image subtype to 2. */
        if(i>3 || live_word(0x284997c)!=(i>=2?i-1:i) ||
           (i==2 && live_word(0x2849980)!=2)) return ~0u;
        break;
    case BODY_PEAK_COLOR: case BODY_PEAK_STRENGTH:
        if(i>=8) return ~0u;
        break;
    case BODY_LCD:
        if(i<2 || i>12) return ~0u;
        break;
    default:
        if(i>=body_count(kind)) return ~0u;
        break;
    }
    unsigned saved=stock_setting(key,0);
    /* 0x13af89c returns factory byte 3. On a fresh 1.14 profile the
       active shutter and GET (0x2e82618) are both 0. This is distinct
       from the selectable M+E index 3, whose stored and live values
       are 2 (0x186e6d8). Never accept the factory mismatch after SET. */
    if(initial && kind==BODY_SHUTTER && !i && saved==3) return i;
    return saved==body_stored(kind,i)?i:~0u;
}

static inline unsigned body_index(unsigned kind) {
    return body_check(kind,1);
}

static inline unsigned body_read(unsigned kind) {
    unsigned i=body_index(kind);
    if(i==~0u) return i;
    switch(kind) {
    case BODY_SHUTTER: return i==3?2:i;
    case BODY_AF_LIGHT: case BODY_EVF_AUTO: return 1-i;
    case BODY_PEAK_COLOR: return i/2;
    case BODY_PEAK_STRENGTH: return i&1;
    case BODY_LCD: return i-2;
    default: return i;
    }
}

static unsigned body_target(unsigned kind,unsigned row,unsigned current) {
    switch(kind) {
    case BODY_SHUTTER: return row==2?3:row;
    case BODY_AF_LIGHT: case BODY_EVF_AUTO: return 1-row;
    case BODY_PEAK_COLOR: return row*2+(current&1);
    case BODY_PEAK_STRENGTH: return (current&~1u)+row;
    case BODY_LCD: return row+2;
    default: return row;
    }
}

static inline int body_allowed(unsigned kind,unsigned row) {
    if(row>=body_count(kind)) return 0;
    unsigned current=body_index(kind);
    return current!=~0u && !stock_param_allowed(body_options[kind].key,
                                                body_target(kind,row,current));
}

/* 0x2e73e30 writes both live peaking words. The getter only reports
   the saved pair, even if the active strength has been reset to zero. */
static int body_peak_active(unsigned index) {
    return live_word(0x2849988)==index/2 && live_word(0x2849984)==1+(index&1);
}

/* The native MF menu follows Split and Peaking with a second selection
   (0x1945f30 / 0x1945da8). Restore the user's saved subtype only when the
   mode switch left a different live value, e.g. Prism's subtype 2. */
static int body_mf_child(unsigned mode) {
    if(mode!=1 && mode!=3) return 1;
    if(mode==1 && live_word(0x2849980)<2) return 1;
    unsigned key=mode==1?2268:2261;
    unsigned saved=mode==1?stock_param_get(key):body_index(BODY_PEAK_COLOR);
    if(mode==1) {
        if(saved>1 || stock_setting(key,0)!=saved) return 0;
    } else {
        if(saved>=8) return 0;
        if(body_peak_active(saved)) return 1;
    }
    if(stock_param_allowed(key,saved) || body_index(BODY_MF_ASSIST)!=mode ||
       stock_param_get(key)!=saved || stock_setting(key,0)!=
       (mode==1?saved:body_stored(BODY_PEAK_COLOR,saved))) return 0;
    stock_param_set(key,saved);
    if(body_index(BODY_MF_ASSIST)!=mode) return 0;
    if(mode==3) return body_index(BODY_PEAK_COLOR)==saved && body_peak_active(saved);
    return live_word(0x2849980)==saved && stock_param_get(key)==saved &&
           stock_setting(key,0)==saved;
}

static inline int body_commit(unsigned kind,unsigned row) {
    if(row>=body_count(kind)) return 0;
    unsigned current=body_index(kind);
    if(current==~0u) return 0;
    unsigned key=body_options[kind].key,target=body_target(kind,row,current);
    if(stock_param_allowed(key,target) || body_index(kind)!=current) return 0;
    if(target!=current) {
        stock_param_set(key,target);
        if(body_check(kind,0)!=target) return 0;
    }
    if(kind==BODY_MF_ASSIST) return body_mf_child(target);
    if(key==2261) return body_peak_active(target);
    return 1;
}
#endif
