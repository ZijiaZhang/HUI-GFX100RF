/* cc -std=c11 -Wall -Wextra -Werror -O2 -Inative/.build -Inative \
      native/card/test_pages.c native/card/dashboard.c -o /tmp/gfx-test-pages && /tmp/gfx-test-pages
 * Tests only menu records, contacts and the control program's state. */
#include <assert.h>
#include <stdio.h>
#include "camera.c"
#include "controls.c"

#ifdef NDEBUG
#error "These tests need assertions enabled"
#endif

static uint32_t target[PANEL_W * PANEL_H];

static void tap(unsigned x, unsigned y, unsigned tx, unsigned ty) {
    struct Contact { uint8_t pad[4], flags, reserved; uint16_t xy[2]; };
    _Static_assert(offsetof(struct Contact, xy) == 6, "touch packet layout");
    for (int down = 1; down >= 0; --down) {
        struct Contact packet = {.flags = down ? 129 : 1, .xy = {x, y}};
        gfx_contact(&packet);
        assert(packet.xy[0] == tx && packet.xy[1] == ty);
        assert(packet.flags == (down ? 129 : 1));
    }
    assert(!screen.held);
}

static void settle(struct Menu menu) {
    unsigned count=0;
    int initial=gfx_shift_x();
    assert(initial==0 || initial==24 || initial==-24);
    while(gfx_repeat()) {
        int n=gfx_shift_x();
        assert(++count<=3 && (n>=0?n:-n)<(initial>=0?initial:-initial));
        initial=n;
        submit(target,menu);
    }
    assert(!gfx_shift_x() && (!count || count==3));
}

static void navigation(void) {
    const struct Menu q={PHOTO_Q,KEY_Q,1,MENU_ITEM,16};
    const struct Menu size={PHOTO_Q,KEY_Q,2,IMAGE_SIZE,5};
    const struct Menu live={PHOTO_LIVE,0,1,MENU_ITEM,16};
    /* Include output-control and both OSD bits in the mask. */
    const unsigned all=0x1111111u, overlays=0x1110000u;
    nav=(struct Navigation){0};
    screen=(struct DisplayState){0};
    dials=(struct Dials){.raw={4095,4095,4095,4095}};
    submit(target,live);
    assert(gfx_layers(REAR_LAYERS,all)==all);
    submit(target,q);
    assert(gfx_layers(0xff990008u,all)==all);  /* EVF */
    assert(gfx_layers(REAR_LAYERS,PICTURES)==PICTURES);
    assert(gfx_layers(REAR_LAYERS,all)==overlays);
    /* Exhaust every picture-group combination with active and idle OSD. */
    for(unsigned flags=0;flags<128;flags++) {
        unsigned request=0;
        for(unsigned i=0;i<7;i++)
            request|=((flags>>i)&1u)<<(4*i);
        unsigned filtered=gfx_layers(REAR_LAYERS,request);
        assert(filtered==((request&OSD_PRIMARY)?request&~PICTURES:request));
        assert(gfx_layers(0xff990008u,request)==request);
    }
    tap(864,621,384,305);
    submit(target,size);
    assert(screen.page==MAIN && nav.main_draws && nav.covered);
    settle(size);
    static const unsigned tile[8][4]={{2,14,15},{7,6,5},{4},{8,11,12},{3,9,10},{13},{16},{1}};
    static const unsigned row_y[]={181,305,428,551};
    for(unsigned i=0;i<11;i++) {
        tap(128+256*(i%4),172+198*(i/4),64,40);
        submit(target,q);
        assert(screen.page==CATEGORY && nav.category==i+1);
        settle(q);
        if(i==0) {
            for(unsigned row=0;row<4;row++) {
                tap(432,135+96*row,384,305);
                submit(target,size);
                assert(screen.page==PICK && screen.field==row+1);
                assert(gfx_layers(REAR_LAYERS,all)==overlays);
                tap(64,40,64,40);
                submit(target,q);
                assert(screen.page==CATEGORY && !screen.applied);
                settle(q);
            }
        } else if(i<9) {
            for(unsigned row=0;row<4 && tile[i-1][row];row++) {
                unsigned t=tile[i-1][row]-1;
                unsigned x=i==1 && row==2?704:380;
                unsigned y=i==1?(row?490:224):135+96*row;
                tap(x,y,128+256*(t%4),row_y[t/4]);
                struct Menu child={PHOTO_Q,KEY_Q,2,t==5?IMAGE_SIZE:1908,5};
                submit(target,child);
                assert(screen.page==PASS && !nav.covered && !screen.field);
                assert(gfx_layers(REAR_LAYERS,all)==all);
                tap(64,40,64,40);
                submit(target,q);
                assert(screen.page==CATEGORY && nav.category==i+1);
                settle(q);
            }
        }
        if(i>=9) tap(940,135,384,305);
        else tap(64,40,384,305);
        submit(target,size);
        assert(screen.page==MAIN);
        if(i==9) assert(nav.hide_badge);
        if(i==10) assert(nav.no_motion && !nav.remaining && !gfx_shift_x());
        settle(size);
    }
    assert(nav.categories==2047 && nav.routed==65535 && nav.native_opens==16);
    tap(884,552,64,40);
    submit(target,q);
    assert(screen.page==HOME && !nav.category && !nav.grid);
    submit(target,live);
    assert(!nav.covered && gfx_layers(REAR_LAYERS,all)==all);
    assert(nav.hidden && nav.restored && nav.animations && nav.extra_frames==3*nav.animations);
    /* A change of the native menu cancels a transition immediately. */
    nav.no_motion=0;
    submit(target,q);
    tap(854,622,384,305);
    submit(target,size);
    assert(nav.remaining);
    submit(target,live);
    assert(!gfx_repeat() && !nav.shift && !nav.grid && !nav.category);
    assert(screen.touches==screen.releases);
    puts("OK: all 11 categories, 16 stock routes, 4 exposure rows, layer masks, animation and cancellation");
}

static void focus(void) {
    const struct Menu root={PHOTO_Q,KEY_Q,1,MENU_ITEM,16};
    const unsigned items[]={AF_AREA,AF_FACE,AF_SUBJECT};
    const unsigned slots[]={1,13,14};
    const unsigned col[]={179,345,512,680,845};
    for(unsigned lang=0;lang<8;lang++) {
        editor=(struct Editor){.language=lang};
        nav=(struct Navigation){0};
        screen=(struct DisplayState){0};
        submit(target,root);
        assert(editor.english==(lang!=5 && lang!=6));
        struct HubContact { uint8_t pad[4], flags, reserved; uint16_t xy[2]; };
        struct HubContact packet={.flags=129,.xy={377,110}};
        gfx_contact(&packet);
        assert(packet.flags==1 && editor.hub && !screen.remapped);
        gfx_contact(&packet);
        submit(target,root);
        assert(screen.page==CATEGORY && nav.category==2);
        settle(root);
        for(unsigned k=0;k<3;k++) {
            unsigned item=items[k], n=focus_count(item);
            struct Menu child={PHOTO_Q,KEY_Q,2,item,5};
            for(unsigned i=0;i<n;i++) {
                tap(k==2?700:246,k?489:209,k==2?640:384,k?551:181);
                editor.focus_slot=slots[k];
                editor.first=i>4?i-4:0;
                editor.cursor=i;
                submit(target,child);
                assert(screen.page==FOCUS && nav.covered);
                if(item==AF_SUBJECT) {
                    tap(70,330,64,498);
                    tap(955,330,963,498);
                }
                unsigned j=i-editor.first;
                unsigned x=STRIP_LEFT+(2*j+1)*STRIP_W/(2*focus_visible(item));
                tap(x,303,col[j],k?498:205);
                assert(editor.requested==i && editor.last_item==item);
                submit(target,root);
                settle(root);
                submit(target,child);
                assert(!editor.mismatched);
                tap(64,40,64,40);
                submit(target,root);
                settle(root);
            }
        }
        assert(editor.picks==16 && editor.checked==16 && editor.focus_mask==7);
        editor.focus_slot=3;
        submit(target,(struct Menu){PHOTO_Q,KEY_Q,2,AF_AREA,5});
        assert(screen.page==PASS && !nav.covered);
        assert(screen.touches==screen.releases && !screen.applied);
    }
    puts("OK: both languages, unknown locale fallback, all 16 focus choices, window offsets and arrows");
}

int main(void) {
    const struct Menu q={PHOTO_Q,KEY_Q,1,MENU_ITEM,16};
    const struct Menu size={PHOTO_Q,KEY_Q,2,IMAGE_SIZE,5};
    const struct Menu film={PHOTO_Q,KEY_Q,2,1908,5};
    const struct Menu live={PHOTO_LIVE,0,1,MENU_ITEM,16};
    dials=(struct Dials){.raw={4095,4095,4095,4095}};
    submit(target, live);
    assert(screen.page==PASS && screen.live==1 && screen.menus==0);
    submit(target, q);
    assert(screen.page==HOME && screen.menus==1 && screen.values[FIELD_F]==4);
    assert(screen.values[FIELD_MODE]=='A' && screen.values[FIELD_SS]==0);
    tap(170,291,384,305);
    submit(target,q);  /* repeated refresh before the touch opens a child */
    submit(target,size);
    assert(screen.page==PICK && screen.field==IRIS);
    struct Move { uint8_t pad[4], flags, reserved; uint16_t xy[2]; };
    struct Move packet={.flags=129, .xy={1016,460}};
    gfx_contact(&packet);
    packet.flags=129;
    packet.xy[0]=8;
    gfx_contact(&packet);
    assert(editor.preview==10 && !screen.applied);
    submit(target,size);
    assert(editor.drawn==10 && !screen.applied);
    gfx_contact(&packet);
    assert(screen.applied==1 && screen.page==PICK && !screen.held);
    tap(64,40,64,40);
    submit(target,q);
    assert(screen.page==HOME && !screen.field && screen.values[FIELD_F]==11);
    tap(255,465,384,305);
    submit(target,size);
    assert(screen.page==PICK && screen.field==COMP);
    tap(64,40,64,40);
    submit(target,q);
    assert(screen.page==HOME && !screen.field && screen.applied==1);
    assert(screen.last_setting==IRIS && screen.last_index==10);
    tap(895,518,384,305);
    submit(target,size);
    assert(screen.page==PASS && screen.opens==3);
    tap(512,205,512,205);
    submit(target,q);
    tap(930,100,384,305);
    submit(target,film); /* a remapped tile must not become a dial selector */
    assert(screen.page==PASS && screen.field==0);
    tap(345,205,345,205);
    submit(target,q);
    tap(930,100,384,305);
    submit(target,size);
    assert(screen.page==PICK && screen.field==SENSITIVITY);
    submit(target,live); /* the stock stack retains its last item after Q exits */
    assert(screen.page==PASS && !screen.field && screen.applied==1 && screen.live==2);
    tap(200,200,200,200);
    submit(target,(struct Menu){PHOTO_Q,0,1,MENU_ITEM,16});
    assert(screen.page==PASS);
    submit(target,(struct Menu){99,KEY_Q,1,MENU_ITEM,16});
    assert(screen.page==PASS);
    submit(target,(struct Menu){53,18,2,2548,7}); /* DRIVE */
    assert(screen.page==PASS);
    submit(target,(struct Menu){0,0,1,1448,16}); /* hold Q to edit layout */
    assert(screen.page==PASS);
    for(unsigned count=4;count<=16;count+=4) {
        submit(target,(struct Menu){PHOTO_Q,KEY_Q,1,MENU_ITEM,count});
        assert(screen.page==HOME && screen.count==count && !screen.field);
    }
    dials=(struct Dials){0};
    submit(target,q);
    assert(!screen.values[FIELD_MODE] && !screen.values[FIELD_F] && screen.selected[0]==255);
    assert(screen.touches==screen.releases);
    puts("OK: Q records, pending touch, F11, return, native menus, exit, stale and unknown states");
    navigation();
    focus();
    return 0;
}
