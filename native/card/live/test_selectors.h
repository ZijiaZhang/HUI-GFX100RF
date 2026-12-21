/* Host tests for native Q routing. Never examine the LCD pixels. */
static void selector_ticks(unsigned n) {
    while(n--) selector_poll();
}
static void show_option(unsigned index,unsigned row,unsigned first) {
    const struct SelectorMenu *m=&selectors[index];
    unsigned visible=0;
    for(unsigned k=0;k<row;k++) visible+=qtest.status[k]!=3;
    editor.cursor=qtest.cursor=visible;
    editor.first=qtest.first=first;
    editor.focus_slot=m->slot;
    editor.code=selector_code(index,row);
    qtest.descriptor=m->key;
    qtest.raw=row;
    qtest.rows=m->count;
    qtest.shown=visible;
    for(unsigned k=row;k<m->count;k++) qtest.shown+=qtest.status[k]!=3;
    depth=2;
    submit(menu_canvas,(struct Menu){49,44,2,m->key,5});
    assert(screen.page==SELECT_PAGE && nav.covered && live_report.selector.index==index);
}
static void list_drag_test(unsigned i) {
    struct Selector *s=&live_report.selector;
    show_option(i,0,0);
    assert(!s->first && !s->offset);
    contact(1,440,420);
    for(int d=18;d<=66;++d) {
        contact(1,440,420-d);
        show_option(i,0,0);
        assert((int)s->first*LIST_STEP-s->offset==d);
        assert(!s->preview && !s->target && !s->requested);
    }
    assert(s->first==1 && s->offset==22);
    contact(0,0,0);
    assert(s->first==1 && !s->offset && !s->target);
    contact(1,440,220);contact(1,440,280);
    assert(!s->first && s->offset==-28);
    contact(0,0,0);
    assert(!s->first && !s->offset && !s->target);

    /* Clamp at the edge, reverse, then cross the origin sideways.
       A vertical drag never turns into a row tap or a Back gesture. */
    contact(1,440,220);contact(1,440,290);
    assert(!s->first && !s->offset);
    contact(1,440,192);contact(1,612,220);contact(0,0,0);
    assert(!s->first && !s->offset && !s->target);
    contact(1,440,420);contact(1,440,390);
    assert(s->offset==-30);
    contact(1,1024,389);contact(0,0,0);
    assert(!s->offset && !s->target && !s->gestures);
    unsigned last=selectors[i].count-1;
    show_option(i,last,last-4);
    contact(1,440,420);contact(1,440,150);contact(0,0,0);
    assert(s->first==last+1-LIST_ROWS && !s->offset && !s->target);
    /* Only one pixel of the last, highlighted row remains in the window. */
    contact(1,440,220);contact(1,440,220+LIST_STEP-1);
    show_option(i,last,last-4);
    assert(s->offset==-1 && s->first==last-LIST_ROWS);
    assert(!live_report.pager.clip_top && live_report.pager.clip_bottom==PANEL_H);
    contact(0,0,0);
    assert(!s->target && !s->offset);
}
static void list_inertia_test(struct Menu root) {
    struct Selector *s=&live_report.selector;
    struct ListScroll *g=&live_report.scroll;
    show_option(FILM,0,0);
    /* Same distance, different speeds. Only the flick passes more rows. */
    drag_samples(440,540,6,30);
    contact(0,0,0);
    assert(g->from==180 && g->target==176);
    assert(coast_to_rest()>=1 && s->first==2 && !s->offset);
    drag_samples(440,540,30,6);
    contact(0,0,0);
    assert(g->from==356 && g->target==528);
    assert(coast_to_rest()>8 && s->first==6 && !s->offset);

    /* Stationary hold brakes a fast drag, even without another packet. */
    drag_samples(440,540,30,6);
    live_report.view.ticks+=5;
    contact(0,0,0);
    assert(g->target==704 && coast_to_rest() && s->first==8);
    /* Reversing before lift discards old velocity. */
    drag_samples(440,540,40,4);
    ++live_report.view.ticks;
    contact(1,440,410);
    ++live_report.view.ticks;
    contact(1,440,440);
    contact(0,0,0);
    assert(g->target<g->from && coast_to_rest()>5 && s->first<9);

    /* A press on a moving row must only brake, even for an instant tap. */
    drag_samples(440,540,35,6);
    contact(0,0,0);
    assert(gfx_repeat() && g->frames && s->offset);
    int held=g->pos;
    contact(1,440,300);
    assert(!g->frames && !gfx_repeat() && g->pos==held);
    contact(0,0,0);
    assert(coast_to_rest() && !s->offset && !s->target);
    /* Re-grab without a jump, then drag back from the displayed position. */
    drag_samples(440,190,-40,5);
    contact(0,0,0);
    assert(gfx_repeat() && g->frames);
    held=g->pos;
    contact(1,440,400);
    ++live_report.view.ticks;
    contact(1,440,376);
    assert(g->pos==held+24);
    contact(0,0,0);
    assert(g->target>held && coast_to_rest());
    assert(!s->target && !s->requested && !s->gestures && !s->preview);

    drag_samples(440,590,60,7);
    contact(0,0,0);
    if(g->frames) coast_to_rest();
    assert(s->first==14 && !s->offset);
    drag_samples(440,180,-50,5);
    contact(0,0,0);
    assert(gfx_repeat() && gfx_repeat() && !gfx_repeat() && g->frames);
    live_report.view.ticks+=24;
    assert(gfx_repeat() && !g->frames && !s->offset);
    nav.no_motion=1;
    unsigned first=s->first;
    drag_samples(440,180,-30,6);
    contact(0,0,0);
    assert(!g->frames && !s->offset && s->first==first-2);
    nav.no_motion=0;
    drag_samples(440,540,30,4);
    contact(0,0,0);
    assert(g->frames);
    show_option(FILM,1,0);
    assert(!g->frames && !s->offset && s->prior==1);
    drag_samples(440,540,30,4);
    contact(0,0,0);
    assert(g->frames);
    depth=1;
    submit(menu_canvas,root);
    assert(!g->frames && !s->offset && !s->target && !s->requested);
}
static void wheel_confirm_test(struct Menu root) {
    struct Selector *s=&live_report.selector;
    const unsigned taps[][3]={{SIZE,WHEEL_MID-WHEEL_STEP/2,3},
                              {TIMER,WHEEL_MID,7},{RANGE_DR,WHEEL_MID+WHEEL_STEP/2-1,COLOR_MENU},
                              {QUALITY,WHEEL_MID,3},{FLASH,WHEEL_MID,8}};
    unsigned requested=s->requested,verified=s->verified;
    for(unsigned j=0;j<sizeof taps/sizeof taps[0];++j) {
        unsigned events=qtest.events;
        mock_timer.active=1;
        nav.category=s->category=taps[j][2];
        show_option(taps[j][0],1,0);
        /* A small drag that snaps back onto the highlight is not a tap. */
        contact(1,650,WHEEL_MID);
        contact(1,650,WHEEL_MID+22);
        contact(0,0,0);
        assert(!s->target && !s->offset && s->preview==1);
        level_tap(650,taps[j][1]);
        selector_ticks(6);
        assert(s->category==(nav.category|PARENT_REFRESH));
        assert(qtest.down && qtest.point==(64u|(40u<<16)));
        depth=1;
        submit(menu_canvas,root);
        assert(screen.page==CATEGORY && !nav.shift && !nav.remaining);
        selector_ticks(10);
        assert(!qtest.down && !s->target && !s->waiting && qtest.events==events+2);
        assert(s->requested==requested && s->verified==verified);
    }
    /* A dial preview changes the highlighted item without writing it.
       Do not send Back while the camera is still reporting Large. */
    mock_timer.active=0;
    nav.category=0;
    show_option(SIZE,0,0);
    assert(menu_command(1,0) && s->preview==1 && !s->prior);
    level_tap(650,WHEEL_MID);
    selector_ticks(6);
    assert(qtest.down && qtest.point==(512u|(205u<<16)));
    qtest.readback=32;
    show_option(SIZE,1,0);
    selector_ticks(24);
    assert(!qtest.down && s->waiting && !s->target && s->prior==0 && s->preview==1);
    qtest.readback=33;
    selector_ticks(7);
    assert(qtest.down && qtest.point==(64u|(40u<<16)));
    assert(!s->waiting && s->prior==1 && s->actual[SIZE]==33 && (s->verified&(1u<<SIZE)));
    depth=1;
    submit(menu_canvas,root);
    selector_ticks(10);
    assert(!qtest.down && !s->target);
}
static void format_flash_wheel_test(struct Menu root) {
    struct Selector *s=&live_report.selector;
    /* Format uses the upper native strip. A drag only previews until
       release, and a blocked position must not write anything. */
    nav.category=3;
    qtest.status[2]=1;
    show_option(QUALITY,1,0);
    level_tap(652,WHEEL_MID+WHEEL_STEP);
    assert(!s->target && s->preview==1 && (s->blocked&(1u<<QUALITY)));
    contact(1,652,WHEEL_MID);
    contact(1,652,WHEEL_MID+WHEEL_STEP-9);
    assert(!s->target && s->preview==0 && s->offset==-9);
    contact(0,0,0);
    assert(!s->offset && s->target==1 && s->desired[QUALITY]==0);
    selector_ticks(6);
    assert(qtest.down && qtest.point==(180u|(205u<<16)));
    qtest.readback=0;
    show_option(QUALITY,0,0);
    selector_ticks(16);
    assert(!qtest.down && !s->waiting && (s->verified&(1u<<QUALITY)));
    level_tap(148,WHEEL_MID);
    selector_ticks(6);
    assert(qtest.down && qtest.point==(64u|(40u<<16)));
    depth=1;
    submit(menu_canvas,root);
    selector_ticks(10);
    assert(screen.page==CATEGORY && !qtest.down && !s->target);

    /* In the sparse Flash menu only Manual and Off are available. A
       three-step drag lands on Manual; hidden rows take no Q columns. */
    nav.category=8;
    for(unsigned j=0;j<7;++j) qtest.status[j]=j==3 || j==6?0:3;
    show_option(FLASH,6,0);
    assert(s->allowed==((1u<<3)|(1u<<6)));
    contact(1,652,186);
    contact(1,652,498);
    assert(s->preview==3 && !s->target);
    contact(0,0,0);
    assert(s->target==4 && s->desired[FLASH]==3);
    selector_ticks(6);
    assert(qtest.down && qtest.point==(429u|(478u<<16)));
    qtest.readback=3;
    show_option(FLASH,3,0);
    selector_ticks(16);
    assert(!qtest.down && !s->waiting && (s->verified&(1u<<FLASH)));
    assert(menu_command(1,0) && s->preview==6 && s->prior==3);
    level_tap(652,WHEEL_MID);
    selector_ticks(6);
    assert(qtest.down && qtest.point==(595u|(478u<<16)));
    qtest.readback=6;
    show_option(FLASH,6,0);
    selector_ticks(23);
    assert(qtest.down && qtest.point==(64u|(40u<<16)));
    depth=1;
    submit(menu_canvas,root);
    selector_ticks(10);
    assert(!qtest.down && !s->target && !s->waiting && screen.page==CATEGORY);
    memset(qtest.status,0,sizeof qtest.status);
    nav.category=0;
    submit(menu_canvas,root);
}
static void profile_tests(struct Menu root) {
    struct Selector *s=&live_report.selector;
    qtest.rows=16;
    qtest.status[0]=1;
    qtest.edit=7;
    assert(selector_disabled(0));
    submit(menu_canvas,root);
    selector_ticks(1);
    assert(screen.page==SELECT_PAGE && s->empty==PROFILE_READY && !qtest.stored);
    level_tap(152,215);
    submit(menu_canvas,root);
    assert(s->prompt==1 && !qtest.stored);
    level_tap(310,375);
    assert(!s->prompt && !qtest.stored);
    level_tap(152,215);
    level_tap(695,375);
    selector_ticks(8);
    assert(qtest.registered==1 && qtest.stored==1 && qtest.edit==7);
    /* The blank-camera sheet can create several banks in one session. */
    level_tap(152,215);
    assert(!s->prompt && !s->target);
    level_tap(632,478);
    assert(s->prompt==7 && qtest.stored==1);
    level_tap(695,375);
    selector_ticks(8);
    assert(qtest.registered==65 && qtest.stored==2 && s->saved==2);
    assert(!save_profile(s,0,0) && !save_profile(s,7,0));
    level_tap(56,47);
    submit(menu_canvas,root);
    assert(screen.page==HOME && !screen.held);

    /* A partly populated, native chooser opens with None selected.
       An empty bank is creatable even though it cannot be loaded. */
    qtest.edit=3;
    for(unsigned i=0;i<7;++i) qtest.status[i]=stock_profile_exists(i)?0:3;
    qtest.readback=7;
    show_option(CUSTOM,7,0);
    selector_ticks(1);
    assert(s->empty==PROFILE_READY && s->registered==65);
    level_tap(392,218);
    assert(s->prompt==2);
    level_tap(56,47);
    assert(!s->prompt && !s->target);
    level_tap(392,218);
    level_tap(695,375);
    selector_ticks(8);
    assert(qtest.registered==67 && qtest.stored==3 && qtest.edit==3);
    /* Another writer fills C3 after the prompt. Never turn this into
       an update. Do not write to a bank when the body rejects the edit. */
    level_tap(632,218);
    assert(s->prompt==3);
    qtest.race=3;
    level_tap(695,375);
    selector_ticks(8);
    assert(s->error && s->registered==71 && qtest.stored==3 && qtest.edit==3);
    qtest.race=0;
    qtest.deny_save=1;
    level_tap(872,218);
    level_tap(695,375);
    selector_ticks(8);
    assert(s->error && qtest.stored==3 && qtest.edit==3);
    qtest.deny_save=0;
    /* Existing C7 loads directly through Q, not through the save API. */
    level_tap(632,478);
    selector_ticks(6);
    assert(!s->prompt && qtest.down && qtest.point==(512u|(205u<<16)));
    qtest.readback=6;
    show_option(CUSTOM,6,0);
    selector_ticks(17); /* release, readback, then one profile scan */
    assert(!s->waiting && s->actual[CUSTOM]==6 && s->empty==PROFILE_MANUAL);
    assert(qtest.stored==3 && qtest.registered==71);
    /* Save As from C7 does not change the active preset. */
    qtest.changed=1;
    level_tap(872,218);
    level_tap(695,375);
    selector_ticks(8);
    assert(qtest.stored==4 && qtest.registered==79 && qtest.changed);
    assert(stock_profile_active(0)==6 && qtest.edit==3);
    /* Update has a separate entry, an explicit confirmation and a
       last-moment permission check. Never update a different bank. */
    assert(!save_profile(s,0,1));
    level_tap(902,50);
    assert(s->prompt==(PROFILE_REPLACE|7));
    show_option(CUSTOM,6,0);
    level_tap(310,375);
    assert(!s->prompt && qtest.stored==4);
    level_tap(902,50);
    level_tap(695,375);
    qtest.changed=0;
    selector_ticks(8);
    assert(s->error && qtest.stored==4 && qtest.edit==3);
    qtest.changed=1;
    level_tap(902,50);
    level_tap(695,375);
    selector_ticks(8);
    assert(!s->error && qtest.stored==5 && s->saved==5 && qtest.edit==3);
    assert(!qtest.changed && s->empty==PROFILE_READY && qtest.registered==79);
    /* Leaving the menu between confirmation and dispatch cancels Save. */
    level_tap(152,478);
    assert(s->prompt==5);
    level_tap(695,375);
    depth=1;
    submit(menu_canvas,root);
    selector_ticks(8);
    assert(!s->prompt && !s->target && qtest.stored==5 && qtest.edit==3);
    memset(qtest.status,0,sizeof qtest.status);
}
/* Confirm that the value returned by the camera reaches the right
   category and survives reopening. Never assume a code is a row. */
static void selector_return_test(struct Menu root) {
    static const unsigned groups[]={3,3,3,4,4,4,4,4,4,7,8,11};
    struct Selector *s=&live_report.selector;
    unsigned events=qtest.events,checked=0;
    qtest.parent_fixture=1;
    for(unsigned i=0;i<SELECT_COUNT;i++) {
        nav.category=groups[i];
        for(unsigned row=0;row<selectors[i].count;row++) {
            unsigned first=row>4?row-4:0;
            qtest.readback=selector_code(i,row);
            if(i==TIMER) mock_timer.active=(unsigned[]){4,1,0}[row];
            show_option(i,row,first);
            selector_ticks(1);
            s->parent[i]=~0u;
            depth=1;
            submit(menu_canvas,root);
            selector_ticks(1);
            assert(screen.page==CATEGORY && s->category==groups[i]);
            assert(s->parent[i]==qtest.readback);
            show_option(i,row,first);
            assert(s->prior==row && s->preview==row && !s->error);
            ++checked;
        }
    }
    assert(qtest.events==events && !s->target && !s->waiting);
    qtest.parent_fixture=0;
    printf("OK: %u selector values on return and reopen, no extra gestures\n",checked);
}
static void selector_tests(void) {
    struct Selector *s=&live_report.selector;
    const struct Menu root={49,44,1,10,16};
    qtest.enabled=1;
    mode=49;key=44;depth=1;wb.mode=35;
    output=pending=target=1;
    nav.category=nav.grid=screen.field=0;
    submit(menu_canvas,root);
    for(unsigned i=0;i<SELECT_COUNT;++i) {
        unsigned len=selectors[i].count;
        for(unsigned k=0;k<len;++k) {
            if(i==TIMER) mock_timer.active=(unsigned[]){4,1,0}[k];
            unsigned first=k>=5?k-4:0;
            editor.language=1;
            show_option(i,k,first);
            assert(s->prior==k && s->preview==k);
            editor.language=5;
            show_option(i,k,first);
            assert(!selector_open(selectors[i].key,selectors[i].slot^1));
        }
    }
    assert(s->opened==4095 && !s->requested);
    list_drag_test(FILM);
    list_inertia_test(root);
    /* Scrolling a long list should have no effect. On selecting an
       offscreen entry the arrow must wait for native cursor feedback. */
    show_option(FILM,0,0);
    contact(1,440,540);contact(1,442,187);contact(0,0,0);
    assert(s->first==4 && !s->target && !s->gestures);
    level_tap(450,250);
    selector_ticks(6);
    assert(qtest.down && (qtest.point&65535)==963);
    selector_ticks(20);
    assert(!qtest.down && qtest.events==2 && !s->verified);
    /* During a native scroll the raw value, cursor and displayed code
       need not change in the same frame. Do not issue a stale tap. */
    qtest.raw=1;
    qtest.cursor=editor.cursor=1;
    submit(menu_canvas,(struct Menu){49,44,2,1908,5});
    assert(screen.page==SELECT_PAGE && s->target==6);
    selector_ticks(12);
    assert(!qtest.down && qtest.events==2 && !s->failed);
    show_option(FILM,1,1);
    selector_ticks(1);
    assert(qtest.down && qtest.point==(844u|(205u<<16)));
    depth=1;
    submit(menu_canvas,root);
    qtest.readback=13;
    selector_ticks(18);
    assert(!qtest.down && s->verified==(1u<<FILM) && !s->waiting);
    /* Only two DR choices on this body at ISO 80. Native positions are
       centred and the blocked choices stay inert. */
    qtest.status[2]=qtest.status[3]=3;
    show_option(RANGE_DR,1,0);
    level_tap(640,WHEEL_MID+WHEEL_STEP);
    assert(s->blocked==(1u<<RANGE_DR) && !s->target);
    level_tap(640,WHEEL_MID-WHEEL_STEP);
    selector_ticks(6);
    assert(qtest.down && qtest.point==(429u|(205u<<16)));
    depth=1;
    submit(menu_canvas,root);
    qtest.readback=1;
    selector_ticks(280);
    assert(s->failed==(1u<<RANGE_DR) && !(s->verified&(1u<<RANGE_DR)));
    qtest.status[2]=qtest.status[3]=0;
    show_option(NOISE,4,2);
    contact(1,674,451);contact(1,467,462);contact(1,1024,460);contact(0,0,0);
    assert(s->preview==4 && !s->target && !s->offset);
    contact(1,674,451);contact(1,467,462);
    assert(s->preview==6 && !s->target);
    contact(0,0,0);
    assert(s->target==7 && s->desired[NOISE]==2);
    /* A changed menu between lift and dispatch cannot receive a tap. */
    depth=1;
    submit(menu_canvas,root);
    selector_ticks(8);
    assert(!qtest.down && !s->target && (s->failed&(1u<<NOISE)));
    show_option(FILM,0,0);
    level_tap(218,250);
    show_option(QUALITY,1,0);
    selector_ticks(8);
    assert(!qtest.down && !s->target && (s->failed&(1u<<FILM)) && !(s->failed&1));
    depth=1;
    submit(menu_canvas,root);
    profile_tests(root);
    /* All four third-row menus place their native options in the
       middle band. Verify the event, then a readback without closing. */
    qtest.status[0]=0;
    for(unsigned j=0;j<4;++j) {
        unsigned i=(unsigned[]){COLOR,SHARPNESS,HIGHLIGHT,SHADOW}[j];
        unsigned first=j<2?0:4;
        unsigned current=first+4;
        qtest.readback=current-1;
        show_option(i,current,first);
        level_tap(406,498);
        selector_ticks(6);
        assert(qtest.down && qtest.point==(678u|(341u<<16)));
        show_option(i,current-1,first);
        selector_ticks(16);
        assert(!qtest.down && !s->waiting && (s->verified&(1u<<i)));
        assert(s->actual[i]==current-1);
        contact(1,200,50);contact(1,500,51);contact(0,0,0);
        selector_ticks(6);
        assert(qtest.down && qtest.point==(64u|(40u<<16)));
        depth=1;
        submit(menu_canvas,root);
        selector_ticks(10);
        assert(!qtest.down && !s->target);
    }
    wheel_confirm_test(root);
    format_flash_wheel_test(root);
    /* Slight drift and an invalid lift are still a tap. Confirming
       during the native press must upgrade it, not post a second edit. */
    show_option(SIZE,0,0);
    unsigned edges=qtest.events;
    contact(1,652,445);contact(1,657,459);contact(0,65535,65535);
    assert(s->target==2 && s->preview==1);
    selector_ticks(6);
    assert(qtest.down && s->waiting==VERIFY_OPTION);
    level_tap(652,341);
    assert(s->waiting==VERIFY_AND_CLOSE);
    qtest.readback=33;
    show_option(SIZE,1,0);
    selector_ticks(22);
    assert(qtest.down && qtest.events==edges+3 && qtest.point==(64u|(40u<<16)));
    depth=1;submit(menu_canvas,root);selector_ticks(10);
    assert(qtest.events==edges+4 && !qtest.down);
    /* Back during an outstanding film edit waits for its release. */
    show_option(FILM,0,0);
    level_tap(440,250);
    selector_ticks(6);
    assert(qtest.down && s->waiting);
    level_tap(56,46);
    assert(!s->waiting && s->target==OPTIONS+1);
    selector_ticks(16);
    assert(qtest.down && qtest.point==(64u|(40u<<16)));
    depth=1;submit(menu_canvas,root);selector_ticks(10);
    assert(!qtest.down && !s->target);
    /* A delayed or rejected 2 s timer must not override active Off.
       Verify the picker, its parent and a subsequent accepted edit. */
    nav.category=7;
    mock_timer.active=0;
    qtest.readback=1;
    memset(qtest.status,0,sizeof qtest.status);
    show_option(TIMER,0,0);
    assert(s->prior==2 && s->preview==2);
    level_tap(652,WHEEL_MID-2*WHEEL_STEP);
    selector_ticks(280);
    show_option(TIMER,0,0);
    assert(s->error && !s->waiting && s->prior==2 && s->preview==2);
    edges=qtest.events;
    mock_timer.active=4;
    selector_ticks(16);
    assert(!s->error && !s->prior && qtest.events==edges);
    mock_timer.active=0;
    depth=1;
    submit(menu_canvas,root);
    selector_ticks(1);
    assert(s->category==7 && s->parent[TIMER]==2);
    show_option(TIMER,0,0);
    level_tap(652,WHEEL_MID-2*WHEEL_STEP);
    selector_ticks(22);
    assert(s->waiting && s->prior==2);
    mock_timer.active=4;
    selector_ticks(2);
    assert(!s->waiting && !s->error && s->prior==0 && s->parent[TIMER]==1);
    selector_return_test(root);
    mock_timer.active=0;
    nav.category=0;
    depth=1;
    submit(menu_canvas,root);
    qtest.enabled=0;
}
