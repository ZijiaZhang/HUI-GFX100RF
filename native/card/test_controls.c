/* Host-only test. Run from the project root after generating native/.build headers:
   cc -std=c11 -Wall -Wextra -Werror -O2 -Inative/.build native/card/test_controls.c \
      -o .work/checks/controls && .work/checks/controls
 */
#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "controls.c"

#ifdef NDEBUG
#error "These tests need assertions enabled"
#endif

struct DisplayState screen;
struct Packet {
    uint8_t pad[4], flags, reserved;
    uint16_t xy[2];
};
_Static_assert(offsetof(struct Packet, xy)==6, "contact alignment");

static void reset(void) {
    screen=(struct DisplayState){.page=HOME};
    editor=(struct Editor){0};
    dials=(struct Dials){.raw={4095,4095,4095,4095}};
    read_choices(screen.selected);
    assert(screen.selected[0]==1 && screen.selected[1]==0);
    assert(screen.selected[2]==1 && screen.selected[3]==0);
}

/* Check the initial edge, a held sample at a different point, and release.
   A redraw during the gesture cannot redirect the second or third sample. */
static void tap(unsigned x,unsigned y,unsigned tx,unsigned ty) {
    unsigned before=screen.touches, remaps=screen.remapped, ups=screen.releases;
    unsigned page=screen.page;
    for(unsigned k=0;k<3;k++) {
        struct Packet p={.flags=k==2?1:129, .xy={k?(x^3):x,k?(y^3):y}};
        gfx_contact(&p);
        assert(p.flags==(k==2?1:129) && p.xy[0]==tx && p.xy[1]==ty);
        assert(screen.touches==before+1 && screen.remapped==remaps+1);
        assert(screen.last_x==x && screen.last_y==y);
        screen.page=PASS;
    }
    assert(!screen.held && screen.releases==ups+1);
    screen.page=page;
}

static void ignored(unsigned x,unsigned y) {
    struct Packet p={.flags=129,.xy={x,y}};
    unsigned before=screen.applied, remaps=screen.remapped;
    gfx_contact(&p);
    assert(p.flags==1);
    p.flags=1;
    gfx_contact(&p);
    assert(!screen.held && screen.applied==before && screen.remapped==remaps);
}

static void routes(void) {
    reset();
    screen.page=PASS;
    gfx_contact(NULL);
    struct Packet raw={.flags=129,.xy={930,100}};
    gfx_contact(&raw);
    assert(raw.flags==129 && raw.xy[0]==930 && raw.xy[1]==100);
    screen.page=HOME;
    gfx_contact(&raw);
    assert(raw.xy[0]==930 && raw.xy[1]==100 && screen.touches==1);
    raw.flags=1;
    gfx_contact(&raw);
    assert(!screen.held && !screen.remapped && !screen.applied);
    screen.page=HOME;
    tap(18,58,896,181); tap(141,160,896,181);    /* white balance */
    tap(229,110,384,181);
    tap(665,414,896,305); tap(1004,482,896,305); /* film */
    tap(820,487,384,305); tap(900,514,384,305); tap(1004,554,384,305); /* crop, size, value */
    assert(!screen.field && !screen.applied);
    ignored(17,58); ignored(142,160); ignored(664,414); ignored(1005,482);
    ignored(819,487); ignored(1005,554); ignored(968,555);
    ignored(1024,200); ignored(450,682);
    const unsigned boxes[][5]={
        {0,164,511,410,IRIS},{512,164,1023,410,SPEED},
        {445,57,1023,163,SENSITIVITY},{0,411,553,562,COMP},
    };
    for(unsigned i=0;i<4;i++) {
        const unsigned *b=boxes[i];
        tap(b[0],b[1],384,305);
        assert(screen.field==b[4]);
        tap(b[2],b[3],384,305);
        assert(screen.field==b[4]);
    }
}

/* Release coordinates deliberately differ from the final sample. */
static void gesture(int from,int to,unsigned y) {
    unsigned before=screen.applied, routes=screen.remapped;
    for(unsigned i=0;i<5;i++) {
        struct Packet p={.flags=i==4?1:129,.xy={i==4?0:from+(to-from)*(int)i/3,y}};
        gfx_contact(&p);
        assert(p.flags==1 && screen.remapped==routes);
        if(i<4) assert(screen.applied==before);
    }
    assert(!screen.held && !editor.tracking && !editor.offset);
}

static void choose(unsigned field,unsigned option) {
    static const unsigned x[]={0,170,793,930,255}, y[]={0,291,288,100,465};
    screen.page=HOME;
    read_choices(screen.selected);
    unsigned applied=screen.applied;
    tap(x[field],y[field],384,305);
    assert(screen.field==field && screen.applied==applied);
    screen.page=PICK;
    slider_begin(field);
    do {
        int delta=(int)option-(int)editor.preview;
        if(delta>7) delta=7;
        if(delta<-7) delta=-7;
        if(!delta) gesture(512,512,460);
        else {
            int x0=delta>0?904:120;
            gesture(x0,x0-delta*112,460);
        }
        ++applied;
        assert(screen.applied==applied && screen.last_setting==field &&
               screen.last_index==editor.preview);
        read_choices(screen.selected);
        assert(screen.selected[field-1]==editor.preview);
    } while(editor.preview!=option);
    screen.page=HOME;
}

static void pages(void) {
    reset();
    struct Packet p={.flags=129,.xy={920,281}};
    gfx_contact(&p);
    assert(screen.field==SPEED && p.xy[0]==384);
    p.xy[0]=248; p.xy[1]=270;
    gfx_contact(&p);
    assert(!screen.field && nav.grid && editor.switched && !screen.applied);
    p.flags=1;
    gfx_contact(&p);
    screen.page=MAIN;
    p=(struct Packet){.flags=129,.xy={145,192}};
    gfx_contact(&p);
    assert(nav.next==1);
    p.xy[0]=829; p.xy[1]=190;
    gfx_contact(&p);
    assert(!nav.next && editor.switched && screen.to_x==64 && screen.to_y==40);
    p.flags=1;
    gfx_contact(&p);
    nav=(struct Navigation){0};
}

static int inside(unsigned v,struct Interval r) {return v>=r.lo && v<=r.hi;}

static void options(void) {
    const unsigned counts[]={0,17,14,22,19};
    unsigned total=0;
    for(unsigned field=1;field<=4;field++) {
        reset();
        for(unsigned i=0;i<counts[field];i++) {
            choose(field,i);
            if(field==IRIS) assert(inside(dials.iris,table_F[i?i-1:17]));
            if(field==COMP) assert(inside(dials.ev,table_EV[19-i]));
            ++total;
        }
        unsigned applied=screen.applied,pair=dials.pair, aperture=dials.iris, ev=dials.ev;
        screen.page=PICK;
        slider_begin(field);
        ignored(936,52);
        ignored(512,60);
        ignored(412,285);
        tap(56,50,64,40);
        assert(screen.applied==applied && dials.pair==pair && dials.iris==aperture && dials.ev==ev);
        gesture(421,420,460);
        assert(editor.preview==counts[field]-2);
        gesture(995,0,480);
        assert(editor.preview==counts[field]-1);
        gesture(72,975,450);
        assert(editor.preview==counts[field]-9);
    }
    assert(total==72);
}

static void compensation(void) {
    reset();
    choose(SPEED,7);  /* manual 1/60, f/4 and fixed ISO 80 */
    ignored(255,465);
    screen.page=PICK;
    screen.field=COMP;
    slider_begin(COMP);
    gesture(904,120,460);
    assert(screen.applied==1 && !dials.ev);
    choose(SENSITIVITY,0); /* automatic ISO */
    choose(COMP,9);
    choose(SENSITIVITY,1);
    ignored(255,465);
    choose(IRIS,0);  /* shutter priority */
    choose(COMP,10);
}

/* The reference is an offline copy of the stock position measurements. It
   provides the ISO label directly, independent of the implementation's math. */
static void paired_controls(void) {
    static const char *labels[]={"Auto","80","100","125","160","200","250","320","400",
        "500","640","800","1000","1250","1600","2000","2500","3200","4000","5000","6400","8000"};
    FILE *f=fopen("native/card/iso_pairs.csv","r");
    char line[512], label[32];
    unsigned s,r,rows=0, pairs=0;
    unsigned char seen[16][23]={0};
    assert(f && fgets(line,sizeof line,f));
    while(fgets(line,sizeof line,f)) {
        assert(sscanf(line,"%u,%u,%31[^,\r\n]",&s,&r,label)==3);
        assert(s>=1 && s<=16 && r>=1 && r<=23 && !seen[s-1][r-1]);
        seen[s-1][r-1]=1;
        ++rows;
        unsigned iso=0;
        while(iso<22 && strcmp(label,labels[iso])) ++iso;
        if(iso==22) assert(!strcmp(label,"C"));
        unsigned speed=s==16?0:s<3?255:s-2;
        reset();
        dials.raw[1]=table_SS[s-1].lo;
        dials.raw[2]=table_ISO[r-1].hi;
        read_choices(screen.selected);
        assert(screen.selected[1]==speed && screen.selected[2]==(iso==22?255:iso));
        if(speed==255 || iso==22) continue; /* B/T and ISO C have no touch cell */
        for(unsigned order=0;order<2;order++) {
            reset();
            if(order) {choose(SPEED,speed);choose(SENSITIVITY,iso);}
            else {choose(SENSITIVITY,iso);choose(SPEED,speed);}
            assert(screen.selected[1]==speed && screen.selected[2]==iso);
            assert(inside(dials.pair&65535,table_SS[s-1]));
            assert(inside(dials.pair>>16,table_ISO[r-1]));
        }
        ++pairs;
    }
    assert(!ferror(f) && fclose(f)==0);
    assert(rows==368 && pairs==308);
}

int main(void) {
    routes();
    pages();
    options();
    compensation();
    paired_controls();
    puts("OK: Q routing, held/release, drag, snap, tap, M lock, 72 stops, 368 stock rows, 308 pairs in both orders");
    return 0;
}
