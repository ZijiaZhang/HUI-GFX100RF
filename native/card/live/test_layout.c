/* Exercise the 1.14 object callbacks without a display or frame buffer. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "layout.c"

struct LiveReport live_report;
static struct Item items[64], snapshot[64];
static int enabled=1;
static unsigned shooting_mode=8;
static unsigned count, draws, wb, ac=1, battery=10, last_role, nonzero, display;
static unsigned seen[64],dest[64][2];
int live_display(void) {return enabled;}
unsigned live_word(uintptr_t a) {
    switch(a) {
    case 0x28e50ac:return shooting_mode;
    case 0x2849518:return display;
    case 0x284943c:return wb;
    case 0x288ef34:return battery;
    case 0x288ef4c:return ac;
    default:assert(0);
    }
}

void *stock_walk(Visitor v,void *ctx,int layer) {
    for(unsigned i=0;i<count;++i)
        if((layer==-1 || items[i].layer==layer) && v(ctx,items+i)) return items+i;
    return NULL;
}
static int draw(void *ctx,struct Item *o) {
    assert(ctx==&draws);
    unsigned k=o-items;
    ++draws;
    assert(!seen[k]++);
    dest[k][0]=integer(o->t.x);
    dest[k][1]=integer(o->t.y);
    return nonzero;
}
static unsigned add(unsigned layer,unsigned id,unsigned x,unsigned y) {
    assert(count<sizeof items/sizeof items[0]);
    struct Item *o=items+count;
    o->layer=layer;
    o->methods=SVG_TABLE;
    o->id=ICON+id;
    o->visible=1;
    o->t=(struct Transform){ratio(x,1),ratio(y,1),ratio(14,1),ratio(30,1),
                            0,ratio(1,1),ratio(1,1),0};
    return count++;
}
static void pass(void) {
    memcpy(snapshot,items,sizeof items);
    memset(seen,0,sizeof seen);
    draws=0;
    assert(live_walk(draw,&draws,-1)==(nonzero?items:NULL));
    assert(!memcmp(snapshot,items,sizeof items));
    assert(live_report.layout.moved==live_report.layout.restored);
    last_role=live_report.layout.roles;
}
static void focus_search(void) {
    count=0;
    memset(items,0,sizeof items);
    display=8;
    unsigned arcs=add(8,0x596,117,578);
    unsigned dot=add(8,0x597,117,578);
    unsigned alert=add(8,0x596,117,578);
    unsigned other=add(11,0x596,117,578);
    for(unsigned i=0;i<count;++i) {
        items[i].kind=2;
        for(unsigned j=4;j<8;++j) items[i].colours[j]=0x3f800000;
    }
    items[alert].colours[5]=items[alert].colours[6]=0;
    pass();
    assert(seen[arcs] && seen[dot] && seen[alert] && seen[other]);
    for(shooting_mode=15;shooting_mode<=17;shooting_mode+=2) {
        display=8;
        pass();
        assert(!seen[arcs] && seen[dot] && seen[alert] && seen[other]);
        assert(dest[dot][0]==117 && dest[dot][1]==578);
        items[dot].colours[4]=items[dot].colours[6]=0;
        display=2;
        pass();
        assert(!seen[arcs] && seen[dot] && seen[alert]);
        display=5;
        pass();
        assert(draws==count);
    }
    display=8;
    shooting_mode=8;
}
static void drawn_at(unsigned index,unsigned x,unsigned y) {
    assert(seen[index] && dest[index][0]==x && dest[index][1]==y);
}
static void drive_and_level(void) {
    count=0;
    memset(items,0,sizeof items);
    add(11,0x784,3,105);
    for(unsigned k=0x6d0;k<=0x6d2;k++) add(11,k,3,105);
    for(unsigned k=0x519;k<=0x525;k++) add(11,k,3,503);
    for(unsigned k=0x52f;k<=0x533;k++) add(11,k,3,503);
    add(15,0x694,334,338);
    for(unsigned k=0x695;k<=0x69c;k++) add(16,k,115,99);
    items[add(15,0x694,334,338)].t.angle=ratio(4,1);
    unsigned end=count;
    /* Progress while shooting, confirmation, error and tracking controls. */
    for(unsigned k=0x526;k<=0x52e;k++) add(11,k,3,503);
    add(11,0xa4e,71,142);
    add(8,0x182,259,512);
    add(8,0x597,117,578);
    add(11,0x4a3,117,578);
    add(11,0x7e9,953,28);
    add(11,0x7ed,953,28);
    items[add(16,0x696,115,99)].methods=0x2121650;
    for(unsigned preset=BASIC;preset<=COMBINED;preset++) {
        display=8;
        live_report.view.preset=preset;
        pass();
        assert(draws==count-end);
        for(unsigned i=0;i<end;i++) assert(!seen[i]);
        for(unsigned i=end;i<count;i++)
            drawn_at(i,integer(items[i].t.x),integer(items[i].t.y));
    }
    display=2;
    pass();
    assert(draws==count-end);
    display=5;
    pass();
    assert(draws==count);
    display=8;
    enabled=0;
    pass();
    assert(draws==count);
    enabled=1;
}
static void format_white_balance(void) {
    static const unsigned ids[]={0x7c,0x7d,0x7e,0x7f,0xac,0xad,0xae,0x5c5,0x5c6,0x5c7};
    count=wb=0;
    memset(items,0,sizeof items);
    display=8;
    live_report.view.preset=BASIC;
    unsigned size=add(11,0x7c,808,10);
    for(unsigned i=0;i<sizeof ids/sizeof ids[0];i++) {
        items[size].id=ICON+ids[i];
        pass();
        drawn_at(size,22,76);
        assert(live_report.input.targets==1u<<16);
    }
    items[size].id=ICON+0xad; /* RAW M */
    add(11,0x7f,859,10);
    add(11,0x5cf,910,10);
    pass();
    assert(draws==1 && live_report.layout.frame_counts[WB]==1);
    assert(live_report.input.targets==1u<<16);
    live_report.view.preset=LEVEL;
    pass();
    assert(!draws && !live_report.input.targets);
    live_report.view.preset=BASIC;
    wb=3;
    pass();
    assert(!draws && !live_report.input.targets);
    unsigned day=add(11,0x826,970,188);
    pass();
    assert(draws==1 && live_report.input.targets==1u<<16);
    drawn_at(day,22,76);
    wb=0;
    pass();
    assert(draws==1 && seen[day]);
    display=2;
    pass();
    assert(!draws && !live_report.input.targets);
    display=5;
    pass();
    assert(draws==count);
    drawn_at(size,808,10);
    display=8;
}
/* Native icons can be republished on a different layer during AF. Exercise
   the three conflicts in the same frame, alongside the objects we retain. */
static void status_badges(void) {
    static const unsigned shutters[]={0x745,0x747,0x748,0x749,0x74a,0x74b,0x74c,0x9a2,0x9a3};
    static const unsigned layers[]={8,9,11},modes[]={8,15,17};
    static const struct { unsigned display,enabled,preset,filter; } cases[]={
        {8,1,BASIC,1},{8,1,LEVEL,1},{2,1,BASIC,1}, /* live, level, clean */
        {5,1,BASIC,0},{8,0,BASIC,0}               /* INFO, outside live LCD */
    };
    static const unsigned keep[]={
        0x5db,0x5e0,0x5e1, /* smartphone failure, transfer progress and error */
        0x746,0x74d,0x4dd,0x4a3,0x59e,0x5ee,0x1234
    };
    count=wb=0;
    memset(items,0,sizeof items);
    for(unsigned k=0x5d1;k<=0x5da;k++) add(11,k,31,80);
    for(unsigned i=0;i<sizeof shutters/sizeof shutters[0];i++) add(11,shutters[i],15,570);
    for(unsigned k=0x557;k<=0x559;k++) add(11,k,210,640);
    const unsigned badges=count;
    for(unsigned i=0;i<sizeof keep/sizeof keep[0];i++) add(11,keep[i],210,640);
    unsigned dot=add(8,0x597,117,578);
    items[dot].kind=2;
    items[dot].colours[5]=items[dot].colours[7]=0x3f800000;
    /* A focus path, rotated resource and invisible object do not belong
       to the live vector pass, even when their IDs resemble a badge. */
    unsigned frame=add(0,0x557,461,290);
    items[frame].methods=0x2121650;
    items[add(11,0x5d5,31,80)].t.angle=ratio(90,1);
    items[add(11,0x748,15,570)].visible=0;
    unsigned mode=add(9,0x703,154,638);
    unsigned scale=add(11,0x640,6,213),pointer=add(8,0x66b,6,213);
    unsigned ae=add(11,0x54f,231,580),af=add(11,0x4a4,42,570);
    unsigned focus=add(11,0x599,22,550),face=add(11,0x55a,210,640);
    unsigned awb=add(11,0x7c,10,0);
    struct LayoutReport *r=&live_report.layout;
    for(unsigned l=0;l<sizeof layers/sizeof layers[0];l++) {
        for(unsigned i=0;i<badges;i++) items[i].layer=layers[l];
        for(unsigned m=0;m<sizeof modes/sizeof modes[0];m++) {
            shooting_mode=modes[m];
            for(unsigned c=0;c<sizeof cases/sizeof cases[0];c++) {
                display=cases[c].display;
                enabled=cases[c].enabled;
                live_report.view.preset=cases[c].preset;
                unsigned hide=cases[c].filter,level=cases[c].preset==LEVEL;
                unsigned links=live_report.hidden_link,shutter=live_report.hidden_shutter;
                unsigned eyes=live_report.hidden_eye,hidden=r->hidden;
                pass();
                assert(live_report.hidden_link-links==10*hide);
                assert(live_report.hidden_shutter-shutter==9*hide);
                assert(live_report.hidden_eye-eyes==3*hide);
                unsigned suppressed=r->hidden-hidden;
                assert(suppressed==badges*hide+(display==2?count-mode:level));
                assert(draws+suppressed==count);
                for(unsigned i=0;i<mode;i++) {
                    if(i<badges && hide) assert(!seen[i]);
                    else drawn_at(i,integer(items[i].t.x),integer(items[i].t.y));
                }
                if(display==2) {
                    assert(!last_role && !live_report.input.targets);
                    for(unsigned i=mode;i<count;i++) assert(!seen[i]);
                } else if(hide) {
                    drawn_at(mode,4,630);
                    drawn_at(scale,46,606);
                    drawn_at(pointer,46,606);
                    drawn_at(ae,346,630);
                    drawn_at(af,843,129);
                    drawn_at(focus,927,114);
                    drawn_at(face,949,176);
                    assert(r->frame_counts[RECOGNITION]==1);
                    if(level) assert(!seen[awb] && !live_report.input.targets);
                    else drawn_at(awb,22,76);
                }
            }
        }
    }
    enabled=1;
    shooting_mode=display=8;
}
static void iso_layout(void) {
    /* 250, f/5.6, ISO 12800. A missing ISO anchor previously appended
       all five digits to the aperture and ran into the shutter speed. */
    count=0;
    memset(items,0,sizeof items);
    display=8;
    live_report.view.preset=BASIC;
    add(9,0x779,160,634);
    add(9,0x563,338,634);
    unsigned iso=add(9,0x67c,650,634);
    unsigned speed=add(11,3,199,634);
    add(11,6,213,634);
    add(11,1,227,634);
    unsigned aperture=add(11,6,374,634);
    add(11,0x16,388,634);
    add(11,7,402,634);
    unsigned numbers[]={2,3,9,1,1};
    unsigned first=count;
    for(unsigned i=0;i<5;++i) add(11,numbers[i],686+14*i,634);
    for(unsigned k=0x67a;k<=0x680;++k) {
        items[iso].id=ICON+k;
        pass();
        unsigned x=k==0x680?820:773;
        assert(seen[iso] && dest[iso][0]==x && dest[iso][1]==74);
        assert(live_report.input.targets==x);
        assert(live_report.layout.frame_counts[IRIS_DIGITS]==3);
        assert(live_report.layout.frame_counts[TIME_DIGITS]==3);
        assert(live_report.layout.frame_counts[ISO_DIGITS]==5);
        assert(dest[aperture][0]==468 && dest[speed][0]==632);
        for(unsigned i=0;i<5;++i) {
            assert(seen[first+i] && dest[first+i][0]==882+23*i);
            assert(dest[first+i][1]==74);
        }
    }
}
/* The LCD painter owns the rails and discs. Traversal prepares the two
   angles and clears the previous frame's visibility report. */
static void level_pass(int roll,int pitch,unsigned both) {
    struct Spirit *s=&live_report.spirit;
    s->visible=0x3f;
    pass();
    assert(!s->visible && s->both==both);
    assert(s->delta[0]==roll && s->delta[1]==pitch);
    assert(!(live_report.input.targets>>16));
}
static void level_layout(void) {
    struct Guides *v=&live_report.view;
    struct Spirit *s=&live_report.spirit;
    count=0;
    memset(items,0,sizeof items);
    display=8;
    wb=0;
    unsigned awb=add(11,0x7c,10,0);
    unsigned normal=add(9,0x779,160,580);
    unsigned custom=add(11,0x605,204,78);
    unsigned roll=add(11,0x49d,37,40);
    unsigned pitch=add(11,0x59f,48,48);
    unsigned roll_ok=add(11,0x98,50,56);
    unsigned pitch_ok=add(11,0x4d2,32,36);
    unsigned grid[4];
    for(unsigned i=0;i<4;++i) {
        unsigned slot=grid[i]=add(16,0,50+i,100+i);
        items[slot].colours[7]=0x3efefeff;
        if(i<2) items[slot].t.sx=ratio(3,20);
        else items[slot].t.sy=ratio(3,24);
    }
    v->preset=LEVEL;
    level_pass(0,0,0);
    assert(!draws && !v->lines);
    for(unsigned i=0;i<4;++i) assert(!seen[grid[i]]);

    /* The dead band is per axis. Raw tenths survive at both limits. */
    s->sample=POSE_TAG<<24 | 897u<<12 | 903u;
    level_pass(3,-3,1);
    assert(!draws);
    s->sample=POSE_TAG<<24 | 900u<<12 | 920u;
    level_pass(20,0,0);
    assert(!draws);
    s->sample=POSE_TAG<<24 | 880u<<12 | 900u;
    level_pass(0,-20,0);
    assert(!draws);

    s->custom=s->valid=1;
    s->zero[0]=900;s->zero[1]=-900;
    s->sample=POSE_TAG<<24 | 1800u<<12;
    level_pass(-1800,1800,0);
    assert(!draws);
    s->sample=POSE_TAG<<24 | 1800u;
    level_pass(0,0,1);
    assert(!draws);
    s->sample=0;
    level_pass(0,0,0);
    assert(!draws);

    v->preset=COMBINED;
    pass();
    assert(!s->visible && seen[awb] && !seen[normal] && !seen[custom]);
    assert(live_report.input.targets>>16 && v->lines==4 && dest[grid[0]][0]==50);

    /* Exercise each non-empty selection on the same native objects.
       In particular the level must work without the exposure readout. */
    unsigned mode=add(9,0x703,154,638);
    unsigned image=add(11,0,740,483);
    items[image].methods=0x20f1000;
    items[image].id=0xfd000001;
    unsigned plate=add(13,0,740,483);
    items[plate].colours[4]=0x3ec8c8c9;
    items[plate].colours[7]=0x3ecccccd;
    unsigned ruler=add(13,0x591,228,574);
    unsigned rule=add(13,0,228,619);
    items[rule].colours[7]=0x3f32b2b3;
    unsigned backing=add(15,0,228,608);
    items[backing].colours[7]=0x3e989899;
    v->hist=0;
    s->sample=POSE_TAG<<24 | 1800u;
    for(unsigned mask=1;mask<32;++mask) {
        live_report.shot.mix=mask;
        pass();
        unsigned graph=!!(mask&2), thirds=!!(mask&4), range=!!(mask&8), level=!!(mask&16);
        assert(seen[mode]==(mask&1) && seen[awb]==((mask&1) && !level));
        assert((live_report.input.targets>>16)==seen[awb]);
        assert(seen[image]==graph && seen[plate]==graph && v->graph_items==2*graph);
        assert(v->shown==(graph?GRAPH_HOME:0) && v->lines==4*thirds);
        for(unsigned i=0;i<4;++i) {
            assert(seen[grid[i]]==thirds);
            if(thirds) assert(dest[grid[i]][0]==50+i && dest[grid[i]][1]==100+i);
        }
        assert(!seen[normal] && !seen[custom] && !s->visible);
        assert(!seen[roll] && !seen[pitch] && !seen[roll_ok] && !seen[pitch_ok]);
        if(level) assert(s->both && !s->delta[0] && !s->delta[1]);
        assert(v->scale_items==range*3 && seen[ruler]==range);
        assert(seen[rule]==range && seen[backing]==range);
        if(range) {
            unsigned top=dest[ruler][1];
            assert(top==(graph?394u:level?470u:510u));
            assert(dest[rule][1]==top+45 && dest[backing][1]==top+34);
        }
    }
    /* Once the histogram is dragged away the ruler can move back down. */
    v->hist=401|(289u<<16);
    pass();
    assert(v->shown==v->hist && dest[ruler][1]==470 && !seen[custom] && !s->visible);
    live_report.shot.mix=0;
    pass();
    assert(v->shown==v->hist && v->lines==4 && !seen[ruler] && !s->visible && seen[mode]);
    v->preset=LEVEL;display=2;
    pass();
    assert(!s->visible && v->preset==BASIC && !live_report.input.targets);
}

static void level_missing_icons(void) {
    struct Spirit *s=&live_report.spirit;
    count=0;
    memset(items,0,sizeof items);
    display=8;
    wb=0;
    live_report.view.preset=LEVEL;
    s->custom=s->valid=0;
    unsigned awb=add(11,0x7c,10,0);
    unsigned mode=add(9,0x703,154,638);
    unsigned warning=add(11,0x4dd,100,38);
    unsigned base=count;
    /* Exercise all subsets, including missing metering and DR with film
       and aspect still present. A stale simulated tilt must never override
       the body reading, even when both real axes are centred. */
    static const unsigned ids[]={0x779,0x605,0x49d,0x59f,0x98,0x4d2};
    s->sample=POSE_TAG<<24 | 865u<<12 | 950u;
    for(unsigned mask=0;mask<64;++mask) {
        count=base;
        for(unsigned i=0;i<6;++i)
            if(mask&(1u<<i)) add(i?11:9,ids[i],40+i*40,140);
        live_report.body.packed=POSE_TAG<<24 | 900u<<12 | 920u;
        level_pass(20,0,0);
        assert(draws==2 && seen[mode] && seen[warning] && !seen[awb]);
        assert(dest[warning][0]==100 && dest[warning][1]==38);
        live_report.body.packed=POSE_TAG<<24 | 900u<<12 | 900u;
        level_pass(0,0,1);
        assert(draws==2 && seen[mode] && seen[warning] && !seen[awb]);
        live_report.body.packed=POSE_TAG<<24 | 925u<<12 | 860u;
        level_pass(-40,25,0);
        assert(draws==2 && seen[mode] && seen[warning] && !seen[awb]);
    }
    s->sample=live_report.body.packed=0;
    live_report.view.preset=BASIC;
    pass();
    assert(seen[awb] && seen[mode] && seen[warning] && live_report.input.targets>>16);
}

int main(void) {
    unsigned m=add(9,0x703,122,579);
    unsigned ss=add(9,0x779,160,580);
    unsigned f=add(9,0x563,338,580);
    unsigned iso=add(9,0x680,600,580);
    unsigned bracket=add(11,0xea,430,61);
    unsigned remaining=add(11,2,466,64);
    unsigned date=add(11,8,200,133);
    unsigned colon=add(11,0x1c,359,133);
    unsigned speed=add(11,7,199,580);
    unsigned units=add(11,1,239,580);
    unsigned tens=add(11,5,219,580);
    unsigned iris=add(11,9,374,580);
    unsigned gain=add(11,9,645,580);
    unsigned gain2=add(11,1,663,580);
    unsigned aff=add(11,0x599,22,550);
    unsigned wb_slot=add(11,0x7c,10,0);
    unsigned power=add(11,0x5cd,72,0);
    unsigned dr=add(11,0x98,880,202);
    unsigned other=add(11,0x4dd,100,38);
    unsigned bg=add(15,0,10,501);
    items[bg].colours[7]=0x3eacacad;
    unsigned backup=add(15,0,30,200);
    unsigned slider=add(8,0x66b,40,211);
    unsigned base=add(11,0x640,40,211);
    unsigned hidden=add(11,0x59b,14,188);
    items[hidden].visible=0;
    pass();pass();
    assert(seen[m] && !seen[ss] && seen[f] && seen[iso] && !seen[bg] && seen[backup]);
    assert(!seen[date] && !seen[colon] && seen[bracket] && seen[remaining]);
    assert(dest[bracket][0]<dest[remaining][0] && dest[remaining][1]==dest[m][1]-1);
    assert(dest[f][0]<dest[iris][0] && dest[iris][0]<dest[speed][0]);
    assert(dest[tens][0]==dest[speed][0]+23 && dest[units][0]==dest[tens][0]+23);
    assert(dest[iso][0]<dest[gain][0] && dest[gain][0]<dest[gain2][0]);
    assert(dest[iso][1]<dest[aff][1] && dest[gain][1]==dest[iso][1]);
    assert(seen[slider] && seen[base] && dest[slider][0]==dest[base][0]);
    assert(!seen[dr] && seen[other] && seen[wb_slot] && seen[power]);
    assert(dest[hidden][0]==14 && live_report.layout.frame_counts[AF]==1);
    assert(!(last_role & (1u<<HDR)));
    assert(live_report.input.targets==(65536|dest[iso][0]));
    wb=3; ac=0; battery=0;
    unsigned day=add(11,0x826,72,119);
    unsigned hdr=add(11,0x534,43,91);
    unsigned face=add(11,0x55a,58,28);
    pass();
    assert(!seen[wb_slot] && !seen[power] && seen[day]);
    assert(dest[hdr][1]<dest[face][1] && dest[face][1]<dest[iris][1]);
    unsigned el=add(11,0x54f,231,580);
    unsigned fl=add(11,0x4a4,42,570);
    pass();
    assert(seen[el] && seen[fl] && dest[el][0]<dest[f][0] && dest[fl][0]<dest[aff][0]);
    display=2; pass();
    assert(!live_report.input.targets);
    assert(!last_role && !seen[wb_slot] && !seen[hdr] && !seen[el] && seen[other]);
    display=8;pass();
    assert(last_role && seen[el] && seen[iso]);
    nonzero=1;pass();nonzero=0;
    enabled=0;pass();
    assert(draws==count && dest[iris][0]==374 && dest[speed][0]==199);
    enabled=1;count=0;
    pass();assert(!last_role && !draws);
    unsigned img=add(11,0,740,480);
    items[img].methods=0x20f1000;
    items[img].id=0xfd000001;
    unsigned plate=add(13,0,740,480);
    items[plate].colours[4]=0x3ec8c8c9;
    items[plate].colours[7]=0x3ecccccd;
    unsigned line=add(16,0,405,100);
    items[line].colours[7]=0x3efefeff;
    items[line].t.sx=ratio(3,20);
    unsigned ruler=add(13,0x591,228,574);
    struct Guides *v=&live_report.view;
    pass();
    assert(!seen[line] && !seen[img] && !seen[ruler] && !v->shown);
    v->preset=GRAPH;
    pass();
    assert(v->shown==GRAPH_HOME && seen[img] && seen[plate] && !seen[line]);
    v->hist=401|(289u<<16);
    v->preset=COMBINED;
    pass();
    assert(dest[img][0]==401 && dest[img][1]==289 && v->shown==v->hist);
    assert(seen[line] && dest[plate][1]==289 && !seen[ruler]);
    v->preset=RANGE;
    pass();
    assert(!seen[img] && !seen[line] && seen[ruler] && dest[ruler][1]==510);
    display=5;
    pass();
    assert(seen[img] && dest[img][0]==740 && !v->shown);
    focus_search();
    status_badges();
    drive_and_level();
    format_white_balance();
    iso_layout();
    level_layout();
    level_missing_icons();
    puts("OK: 1.14 roles, status and drive icons, AF and alerts, RAW/WB, number groups, 31 layer combinations, level angles, restoration");
}
