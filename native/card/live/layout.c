/* One native object traversal per display pass. The two discovery callbacks
   inspect layout records only. They never submit a drawing command. */
#include "preview.h"
#include "status.h"

struct Transform {
    uint32_t x, y, width, height, pivot, sx, sy, angle;
};
struct Item {
    struct Transform t;
    uint8_t padding[0x47-32], visible, flags, layer;
    uint8_t fields[0x74-0x4a];
    uint32_t id;
    uint8_t rest[0xc0-0x78];
    uintptr_t methods;
    uint8_t vector_state[0x108-0xc8];
    uint32_t kind, colours[24];
};
_Static_assert(offsetof(struct Item,id)==0x74 && offsetof(struct Item,colours)==0x10c,
               "Unexpected native item layout");
typedef int (*Visitor)(void *,struct Item *);
extern void *stock_walk(Visitor visit,void *context,int layer);
enum { ICON=0xff000000u, SVG_TABLE=0x2121500 };
enum { HIDE=GROUPS, KEEP, BACKING, CLOCK };
struct Label { unsigned x,y,h; };
struct Scene {
    Visitor draw;
    void *context;
    struct Label speed, iris, iso, card, date;
    unsigned layers, position, distance_shift;
    unsigned digits[GROUPS], columns, mode, wb, power, ac, hdri, other_wb, clean;
    struct DigitColumn { uint16_t x; uint8_t group, width; } column[24];
    unsigned slot,focus,bars,used,counter[5];
};

/* The draw ABI uses binary32. Avoid floating point state in the display task. */
static unsigned integer(uint32_t bits) {
    unsigned e=bits>>23;
    if(e<127 || e>142) return 0;
    return ((bits&0x7fffff)|0x800000)>>(150-e);
}
static uint32_t ratio(unsigned n,unsigned d) {
    if(!n || !d) return 0;
    unsigned v=(n<<16)/d;
    unsigned bit=31-__builtin_clz(v);
    unsigned sig=bit<23?v<<(23-bit):v>>(bit-23);
    return ((bit+111)<<23)|(sig&0x7fffff);
}
static int vector(const struct Item *o) {
    return o && o->methods==SVG_TABLE && (o->id>>16)==0xff00 &&
           o->visible && !o->t.angle;
}
static struct Label label(const struct Item *o) {
    return (struct Label){integer(o->t.x),integer(o->t.y),integer(o->t.height)};
}
static int aligned(struct Label l,unsigned y) {
    return l.h && y<l.y+l.h && l.y<y+l.h;
}
/* AUTO1..3, AUTO, H, L and manual ISO share the same digit run. */
static int iso_label(unsigned k) {
    return k>=0x67a && k<=0x680;
}
static int anchors(void *ctx,struct Item *o) {
    struct Scene *s=ctx;
    if(!vector(o)) return 0;
    unsigned k=o->id-ICON;
    if(o->layer==9) {
        if(k>=0x700 && k<=0x703) s->mode=1;
        if(k==0x779) s->speed=label(o);
        if(k==0x563) s->iris=label(o);
        if(iso_label(k)) s->iso=label(o);
    } else {
        if(k==0xea || k==0xf0) {
            s->card=label(o);
            s->slot|=k==0xea?1:2;
        }
        /* 1.14 ICO_MF / AF_C / AF_S and ICO_BATTERY_5 through _1.
           0x4dd is an error, never a sixth level. */
        if(k==0x598) s->focus=STATUS_MF;
        if(k==0x599) s->focus=STATUS_AFC;
        if(k==0x59b) s->focus=STATUS_AFS;
        if(k==0x4dc) s->bars=5;
        if(k>=0x4de && k<=0x4e1) s->bars=0x4e2-k;
        if(k==0x1c) s->date=label(o);
        if(k>=0x820 && k<=0x82c) s->other_wb=1;
        if(k>=0x534 && k<=0x538) s->hdri=1;
    }
    return 0;
}

/* Shared digit resources have no field tag. Assign them by their native text
   line and column labels, without any hardcoded source screen coordinates. */
static unsigned number(const struct Scene *s,const struct Item *o) {
    unsigned x=integer(o->t.x), y=integer(o->t.y);
    if(aligned(s->iso,y) && x>s->iso.x) return ISO_DIGITS;
    if(aligned(s->iris,y) && x>s->iris.x) return IRIS_DIGITS;
    if(aligned(s->speed,y) && x>s->speed.x) return TIME_DIGITS;
    if(aligned(s->date,y)) return CLOCK;
    if(aligned(s->card,y) && x>s->card.x) return REMAINING;
    return KEEP;
}
static unsigned advance(const struct Item *o) {
    return o->id==ICON+0x16?9:23;
}
/* The native digit objects may arrive in replacement order. Sort the
   actual text columns, rejecting partial, duplicated or nonnumeric runs. */
static void counter_digit(struct Scene *s,const struct Item *o) {
    unsigned i=s->used++,digit=o->id-ICON-1;
    if(i>=5 || digit>9) { s->used=6; return; }
    unsigned x=integer(o->t.x);
    while(i && (s->counter[i-1]>>4)>x) {
        s->counter[i]=s->counter[i-1];
        --i;
    }
    if(i && (s->counter[i-1]>>4)==x) s->used=6;
    s->counter[i]=(x<<4)|digit;
}
static void publish_status(const struct Scene *s) {
    unsigned remaining=~0u;
    if(s->slot && s->slot!=3 && s->used && s->used<=5) {
        remaining=0;
        for(unsigned i=0;i<s->used;i++)
            remaining=remaining*10+(s->counter[i]&15);
    }
    unsigned power=s->power==10 && s->ac==1?STATUS_AC:s->bars;
    unsigned sample=status_word(s->slot,remaining,s->focus,power);
    __atomic_store_n(&live_report.lcd_status,sample,__ATOMIC_RELEASE);
}
static int measure(void *ctx,struct Item *o) {
    struct Scene *s=ctx;
    if(vector(o) && o->id>ICON && o->id<=ICON+0x1d) {
        unsigned role=number(s,o);
        if(role==REMAINING) counter_digit(s,o);
        if(role<GROUPS) {
            unsigned width=advance(o);
            s->digits[role]+=width;
            if(s->columns<24)
                s->column[s->columns++]=(struct DigitColumn){integer(o->t.x),role,width};
        }
    }
    return 0;
}

/* Stock 1.14 status icons can change layers on half-press. Identify them
   by resource before routing any layer. Leave the INFO page, connection
   failures, transfer progress, focus confirmation and tracking frames alone. */
static int redundant_badge(unsigned k) {
    if(k>=0x5d1 && k<=0x5da) { /* ICO_CONNECTION_ETHER_OL .. SPHONE_OL, incl. BT */
        ++live_report.hidden_link;
    } else if(k==0x745 || (k>=0x747 && k<=0x74c) || k==0x9a2 || k==0x9a3) {
        /* ICO_STYPE_* only. 0x746 is the CMOS shooting indicator. */
        ++live_report.hidden_shutter;
    } else if(k>=0x557 && k<=0x559) { /* ICO_EYE_AF_{AUTO,RIGHT,LEFT}_OL */
        ++live_report.hidden_eye;
    } else return 0;
    return 1;
}

static unsigned classify(const struct Scene *s,const struct Item *o) {
    const unsigned k=o->id-ICON;
    const unsigned display=live_report.layout.display;
    const int live=display==8 || display==2;
    const uint32_t *paint=o->colours+4;
    if(k==0) {
        /* Only the exposure panel and the grey mode tile. Other native
           fills can represent focus, touch or warning state. */
        if(o->layer==15 && !paint[0] && !paint[1] && !paint[2] &&
           paint[3]==0x3eacacad) return BACKING;
        if(o->layer==11 && s->mode && paint[0]==0x3f4ccccd &&
           paint[1]==paint[0] && paint[2]==paint[0] && paint[3]==0x3f800000)
            return BACKING;
        return KEEP;
    }
    if(live && redundant_badge(k)) return HIDE;
    /* The 1.14 search glyph contains only two arcs. Keep the separate
       focus dot (0x597), any alert palette and all other screens. */
    if(live && o->layer==8 && k==0x596 && o->kind==2 &&
       paint[0]==0x3f800000 && paint[1]==paint[0] && paint[2]==paint[0] &&
       paint[3]==paint[0]) {
        unsigned mode=live_word(0x28e50ac);
        if(mode==17 || mode==15) return HIDE; /* half-press or touch AF */
    }
    if(o->layer==8 && k>=0x662 && k<=0x674) return POINTER;
    if(o->layer==9) {
        if(k>=0x700 && k<=0x703) return MODE;
        if(k==0x563) return APERTURE;
        if(k==0x779) return HIDE;
        if(iso_label(k)) return ISO_LABEL;
    }
    if(o->layer!=11) return KEEP;
    /* Only the drive settings on the left rail. Leave AEBKT counts
       (0x526..0x52e), interval progress and the stop prompt in place. */
    if(live && (k==0x784 || (k>=0x6d0 && k<=0x6d2) ||
                (k>=0x519 && k<=0x525) || (k>=0x52f && k<=0x533))) return HIDE;
    if(k<=0x1d) return number(s,o);
    if(k==0xea || k==0xf0) return s->digits[REMAINING]?CARD:HIDE;
    if(k==0x640 || k==0x642) return SCALE;
    if(k==0x54f) return AE_LOCK;
    if(k==0x4a4) return AF_LOCK;
    if(k==0x598 || k==0x599 || k==0x59b) return AF;
    /* Size and RAW badges share the Auto WB path in design.py. */
    if((k>=0x7c && k<=0x7e) ||
       (live && (k==0x7f || (k>=0xac && k<=0xae) || (k>=0x5c5 && k<=0x5c7))))
        return !s->wb && !s->other_wb?WB:HIDE;
    if(live && k==0x5cf) return HIDE; /* HEIF format, not a card status */
    if(k>=0x5cc && k<=0x5ce) return s->power==10 && s->ac==1?POWER:HIDE;
    if(k>=0x820 && k<=0x82c) return WB;
    if(k>=0x534 && k<=0x538) return HDR;
    if((k>=0x551 && k<=0x556) || k==0x55a || k==0x55b) return RECOGNITION;
    if(k>=0x4dc && k<=0x4e1 && k!=0x4dd) return POWER;
    if((k>=0x98 && k<=0x9b) || (k>=0x49d && k<=0x4a0) ||
       (k>=0x4d0 && k<=0x4d8) || (k>=0x59f && k<=0x5b6) ||
       (k>=0x79d && k<=0x7b0) || k==0x604 || k==0x605 ||
       k==0x1d2 || k==0x1d3) return HIDE;
    return KEEP;
}

struct Bounds {unsigned x,y,w,h;};
static struct Bounds destination(struct Scene *s,unsigned g,const struct Item *o) {
    unsigned remaining=s->digits[REMAINING], iso=s->digits[ISO_DIGITS];
    unsigned iso_w=o->id==ICON+0x680?56:103;
    switch(g) {
    case MODE: return (struct Bounds){4,630,52,39};
    case SCALE:
    case POINTER: return (struct Bounds){46,606,253,58};
    case APERTURE: return (struct Bounds){430,629,36,40};
    case ISO_LABEL: return (struct Bounds){991-iso-iso_w,74,iso_w,38};
    case AE_LOCK: return (struct Bounds){346,630,78,39};
    case AF_LOCK: return (struct Bounds){843,129,78,35};
    case AF: return (struct Bounds){927,114,71,65};
    case CARD: return (struct Bounds){969-remaining,629,28+remaining,42};
    case WB: return (struct Bounds){22,76,52,54};
    case POWER:
        if(o->id>=ICON+0x5cc) return (struct Bounds){957,7,30,34};
        return (struct Bounds){944,7,52,32};
    case RECOGNITION: return (struct Bounds){949,s->hdri?222:176,48,44};
    case HDR: return (struct Bounds){930,169,68,44};
    default: break;
    }
    unsigned w=advance(o);
    unsigned x=g==REMAINING?983-remaining:g==ISO_DIGITS?997-iso:
               g==TIME_DIGITS?632:468;
    /* During AF the stock renderer can replace just the middle digit,
       appending its object after the rightmost one. Follow the original
       text positions, independently of insertion order. */
    unsigned pos=integer(o->t.x);
    for(unsigned i=0;i<s->columns;++i)
        if(s->column[i].group==g && s->column[i].x<pos) x+=s->column[i].width;
    if(g==ISO_DIGITS) return (struct Bounds){x,74,w-1,38};
    return (struct Bounds){x,629,w-1,40};
}

/* Identify the application's existing primitives. The image handle is never
   accessed. In particular the graph is not an IconSource and has no palette. */
enum { CHART=1, PLATE, LINE, DISTANCE };
static int guide(const struct Item *o) {
    if(o->methods==0x20f1000 && o->layer==11 && o->id==0xfd000001) return CHART;
    if(o->methods!=SVG_TABLE) return 0;
    if(o->layer==13 && (o->id==ICON+0x591 || o->id==ICON+0x592)) return DISTANCE;
    if(o->id!=ICON) return 0;
    uint32_t alpha=o->colours[7];
    if(o->layer==16 && alpha==0x3efefeff &&
       (o->colours[4]==0 || o->colours[4]==0x3f800000) &&
       o->colours[4]==o->colours[5] && o->colours[4]==o->colours[6] &&
       (o->t.sx<0x3f800000 || o->t.sy<0x3f800000)) return LINE;
    if(o->layer==13 && alpha==0x3ecccccd && o->colours[4]==0x3ec8c8c9) return PLATE;
    if((o->layer==13 && alpha==0x3f32b2b3) ||
       (o->layer==15 && alpha==0x3e989899)) return DISTANCE;
    return 0;
}
/* The metric and imperial rulers share three aligned objects at y=574..621.
   Move them together, leaving room for the level and a draggable histogram. */
static unsigned distance_shift(const struct Scene *s) {
    unsigned top=(s->layers & (1u<<LEVEL))?470:510;
    unsigned graph_y=s->position>>16;
    if((s->layers & (1u<<GRAPH)) && graph_y<top+60 && graph_y+GRAPH_H+12>top)
        top=graph_y-60;
    return 574-top;
}
static int present_guide(struct Scene *s,struct Item *o,int kind) {
    struct LayoutReport *r=&live_report.layout;
    struct Guides *view=&live_report.view;
    unsigned mode=kind<=PLATE?GRAPH:kind==LINE?THIRDS:RANGE;
    if(!(s->layers & (1u<<mode))) {
        ++r->other;
        ++r->hidden;
        return 0;
    }
    uint32_t x=o->t.x,y=o->t.y,sx=o->t.sx,sy=o->t.sy;
    if(kind<=PLATE) {
        o->t.x=ratio(s->position&65535,1);
        o->t.y=ratio(s->position>>16,1);
        o->t.sx=ratio(GRAPH_W,kind==CHART?140:20);
        o->t.sy=ratio(GRAPH_H,kind==CHART?72:24);
        ++view->graph_items;
    } else if(kind==LINE) {
        if(sx<0x3f800000) o->t.sx=ratio(1,20);
        else o->t.sy=ratio(1,24);
        ++view->lines;
    } else {
        unsigned top=integer(y);
        if(top>s->distance_shift) o->t.y=ratio(top-s->distance_shift,1);
        ++view->scale_items;
    }
    int status=s->draw(s->context,o);
    o->t.x=x; o->t.y=y; o->t.sx=sx; o->t.sy=sy;
    ++view->layout_passes;
    ++r->passed;
    return status;
}

static int present(void *ctx,struct Item *o) {
    struct Scene *s=ctx;
    struct LayoutReport *r=&live_report.layout;
    ++r->visits;
    /* The stock horizon can itself be rotated. Match just its native
       paths before the unrotated-vector gate. Grid lines use ICO_PAINT. */
    if(o && o->visible && (r->display==8 || r->display==2) &&
       (o->layer==15 || o->layer==16) && o->methods==SVG_TABLE &&
       o->id>=ICON+0x694 && o->id<=ICON+0x69c) {
        ++r->other;
        ++r->hidden;
        return 0;
    }
    if(o && o->visible && !o->t.angle && r->display==8) {
        int kind=guide(o);
        if(kind) return present_guide(s,o,kind);
    }
    if(!vector(o)) {
        if(o && !o->visible) ++r->stock_hidden;
        ++r->passed;
        return s->draw(s->context,o);
    }
    unsigned g=classify(s,o);
    /* RAW+JPEG can publish both a size and a format object. Only one WB
       shortcut owns the top-left slot, or the level when it is shown. */
    if(g==WB && ((s->layers & (1u<<LEVEL)) || r->frame_counts[WB])) g=HIDE;
    if(g==KEEP) {
        ++r->passed;
        return s->draw(s->context,o);
    }
    /* OSD_OFF is the body's image + focus display. Native warnings and
       frame/guide objects outside the exposure set always retain priority. */
    if(s->clean && g<GROUPS) g=HIDE;
    if(g>=GROUPS) {
        if(g==BACKING) ++r->paint;
        else if(g==CLOCK) ++r->date;
        else ++r->other;
        ++r->hidden;
        return 0;
    }
    struct Bounds b=destination(s,g,o);
    unsigned w=integer(o->t.width), h=integer(o->t.height);
    if(!w || !h || b.x+b.w>1024 || b.y+b.h>682) {
        ++r->passed;
        return s->draw(s->context,o);
    }
    uint32_t x=o->t.x,y=o->t.y,sx=o->t.sx,sy=o->t.sy;
    o->t.x=ratio(b.x,1);
    o->t.y=ratio(b.y,1);
    o->t.sx=ratio(b.w,w);
    o->t.sy=ratio(b.h,h);
    ++r->moved;
    ++r->groups[g];
    if(!r->frame_counts[g]++) r->last[g]=b.x|(b.y<<16);
    r->roles|=1u<<g;
    int result=s->draw(s->context,o);
    o->t.x=x;
    o->t.y=y;
    o->t.sx=sx;
    o->t.sy=sy;
    ++r->restored;
    return result;
}

void *live_walk(Visitor draw,void *context,int layer) {
    if(!live_display() || layer!=-1) return stock_walk(draw,context,layer);
    struct LayoutReport *r=&live_report.layout;
    struct Scene scene;
    unsigned char *p=(unsigned char *)&scene;
    for(unsigned i=0;i<sizeof scene;++i) p[i]=0;
    scene.draw=draw;
    scene.context=context;
    r->display=live_word(0x2849518);
    struct Guides *view=&live_report.view;
    if(r->display==2) view->preset=0;
    scene.layers=r->display==8?live_layers(view->preset):(1u<<BASIC);
    struct Spirit *level=&live_report.spirit;
    level->visible=0;
    live_report.level_ready=(scene.layers & (1u<<LEVEL)) && spirit_snapshot();
    scene.position=__atomic_load_n(&view->hist,__ATOMIC_ACQUIRE);
    if(!scene.position) scene.position=GRAPH_HOME;
    scene.distance_shift=distance_shift(&scene);
    view->graph_items=view->lines=view->scale_items=0;
    scene.clean=r->display==2 || !(scene.layers & (1u<<BASIC));
    scene.wb=r->wb=live_word(0x284943c);
    scene.power=r->power=live_word(0x288ef34);
    scene.ac=r->ac=live_word(0x288ef4c);
    stock_walk(anchors,&scene,9);
    stock_walk(anchors,&scene,11);
    stock_walk(measure,&scene,11);
    publish_status(&scene);
    ++r->lcd_frames;
    r->roles=0;
    for(unsigned i=0;i<GROUPS;++i) r->frame_counts[i]=r->last[i]=0;
    void *result=stock_walk(present,&scene,layer);
    __atomic_store_n(&view->shown,view->graph_items==2?scene.position:0,__ATOMIC_RELEASE);
    unsigned targets=(r->frame_counts[WB]?1u<<16:0) |
        (r->frame_counts[ISO_LABEL] && r->frame_counts[ISO_DIGITS]?r->last[ISO_LABEL]&65535:0);
    __atomic_store_n(&live_report.input.targets,targets,__ATOMIC_RELEASE);
    return result;
}
