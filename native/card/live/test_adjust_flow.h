/* Exercise the photo Q touch path. The switch scan owns all actual writes. */
static void adjust_scan(unsigned page) {
    assert(live_switch(Q_LINE));
    nav_root(page);
    assert(!live_report.adjust.request && !live_report.menu.target && !qtest.down);
}

static void adjust_category(unsigned tile,unsigned category) {
    if(screen.page==CATEGORY) {
        level_tap(48,48);
        adjust_scan(MAIN);
    }
    assert(screen.page==MAIN);
    level_tap(151+241*(tile%4),136+196*(tile/4));
    nav_root(CATEGORY);
    adjust_scan(CATEGORY);
    assert(nav.category==category && live_report.adjust.category==category);
    if(category==1) {
        drag_samples(430,620,43,12);
        live_report.view.ticks+=8;
        contact(0,0,0);
        adjust_scan(CATEGORY);
    } else if(category==2) {
        /* Position the first wheel near the top of the scrolling list. */
        int distance=category_y(category,5)-230;
        while(distance>0) {
            int delta=distance>420?420:distance;
            drag_samples(430,600,delta,1);
            live_report.view.ticks+=4;
            contact(0,0,0);
            if(live_report.scroll.frames) coast_to_rest();
            adjust_scan(CATEGORY);
            distance-=delta;
        }
    }
}

static void adjust_tap_row(unsigned row,unsigned k) {
    int y=category_y(nav.category,row)-live_report.category_y;
    unsigned writes=mock_adjust.writes;
    assert(screen.page==CATEGORY && y>=CATEGORY_TOP && y<682);
    assert(preference(nav.category,row)==PREF_ADJUST+k);
    level_tap(720,y);
    assert(mock_adjust.writes==writes);
}

static void adjust_enter(unsigned row,unsigned k,unsigned value) {
    struct Adjustment *a=&live_report.adjust;
    adjust_tap_row(row,k);
    assert(a->request==ADJUST_OPEN && a->kind==k);
    adjust_scan(ADJUST_PAGE);
    assert(a->preview==value && a->values[k]==value);
}

static void adjust_choose(int delta) {
    struct Adjustment *a=&live_report.adjust;
    unsigned k=a->kind,row=a->preview+delta,writes=a->written;
    level_tap(650,WHEEL_MID+delta*WHEEL_STEP);
    assert(a->request==row+1 && a->written==writes);
    adjust_scan(CATEGORY);
    assert(!a->error && a->values[k]==row);
    if(k==ISO_BANK) assert(a->written==writes && a->bank==row);
    else assert(a->written==writes+1 && a->last==k && a->verified[k]==row+1);
}

static void test_adjust_flow(void) {
    struct Adjustment *a=&live_report.adjust;
    reset_adjust_mock();
    qtest.enabled=1;
    nav_root(HOME);
    nav_grid();
    adjust_category(1,2);
    /* The display can change outputs while the original Q menu is
       active. Keep the tap for that menu and let Back cancel a queued edit. */
    adjust_tap_row(5,BODY_MF_ASSIST);
    output=0;
    for(unsigned i=0;i<5;++i) adjust_poll();
    assert(a->request==ADJUST_OPEN && !mock_adjust.writes);
    output=1;
    adjust_scan(ADJUST_PAGE);
    level_tap(650,WHEEL_MID-WHEEL_STEP);
    settings_busy=1;
    for(unsigned i=0;i<5;++i) adjust_poll();
    assert(a->request && !mock_adjust.writes);
    level_tap(56,46);
    adjust_scan(CATEGORY);
    settings_busy=0;
    assert(!mock_adjust.writes && !live_report.adjust_wait);
    /* Microprism disables both peaking controls. Re-enabling Peaking
       restores the colour and strength stored together under key 2261. */
    adjust_enter(5,BODY_MF_ASSIST,3);
    adjust_choose(-1);
    assert(mock_body_param(2258)->index==2 && a->values[BODY_PEAK_COLOR]==~0u &&
           a->values[BODY_PEAK_STRENGTH]==~0u);
    adjust_tap_row(6,BODY_PEAK_COLOR);
    adjust_scan(CATEGORY);
    adjust_tap_row(7,BODY_PEAK_STRENGTH);
    adjust_scan(CATEGORY);
    assert(mock_adjust.writes==1);
    adjust_enter(5,BODY_MF_ASSIST,2);
    adjust_choose(1);
    adjust_enter(6,BODY_PEAK_COLOR,0);
    adjust_choose(2);
    assert(mock_body_param(2261)->index==5);
    adjust_enter(7,BODY_PEAK_STRENGTH,1);
    adjust_choose(-1);
    assert(mock_body_param(2261)->index==4 && a->values[BODY_PEAK_COLOR]==2);

    /* A late denial and a lost write must both preserve the last verified
       value. Only the second case should reach the camera's setter. */
    unsigned writes=mock_adjust.writes,accepted=a->written,failed=a->failed;
    for(unsigned dropped=0;dropped<2;dropped++) {
        adjust_enter(6,BODY_PEAK_COLOR,2);
        level_tap(650,WHEEL_MID-WHEEL_STEP);
        assert(a->request==2);
        if(dropped) mock_adjust.drop=2261;
        else mock_adjust.deny=2261;
        adjust_scan(CATEGORY);
        mock_adjust.drop=mock_adjust.deny=0;
        assert(a->error==BODY_PEAK_COLOR+1 && a->failed==failed+dropped+1);
        assert(a->written==accepted && mock_adjust.writes==writes+dropped);
        assert(a->values[BODY_PEAK_COLOR]==2 && a->verified[BODY_PEAK_COLOR]==3);
        /* Only the body may publish a delayed change. The shared colour
           and strength must both refresh without issuing another write. */
        if(dropped) {
            mock_body_param(2261)->index=3;
            mock_adjust.peak_busy=1;
        }
        for(unsigned t=0;t<16;t++) adjust_poll();
        assert(a->error && live_report.adjust_retry);
        mock_adjust.peak_busy=0;
        for(unsigned t=16;t<64;t++) adjust_poll();
        assert(!live_report.adjust_retry && mock_adjust.writes==writes+dropped);
        if(dropped) assert(!a->error && a->values[BODY_PEAK_COLOR]==1 &&
                          a->values[BODY_PEAK_STRENGTH]==1);
        else assert(a->error && a->values[BODY_PEAK_COLOR]==2);
    }

    adjust_category(6,POWER_MENU);
    writes=mock_adjust.writes;
    unsigned resets=activity_off-live_report.activity.power_off;
    adjust_enter(0,BODY_POWER,1);
    level_tap(650,WHEEL_MID-WHEEL_STEP/2);
    adjust_scan(CATEGORY);
    assert(!nav.shift && !nav.remaining);
    assert(!a->error && a->values[BODY_POWER]==1 && mock_adjust.writes==writes);
    assert(activity_off-live_report.activity.power_off==resets);
    adjust_enter(0,BODY_POWER,1);
    assert(menu_command(1,0) && a->preview==2);
    level_tap(650,WHEEL_MID);
    adjust_scan(CATEGORY);
    assert(!nav.shift && !nav.remaining);
    assert(!a->error && a->values[BODY_POWER]==2 && mock_adjust.writes==writes+1);
    assert(activity_off-live_report.activity.power_off==resets+1);
    /* Switching back from Never must not depend on a prior timer handle. */
    adjust_enter(0,BODY_POWER,2);
    for(unsigned i=3;i<=5;i++) assert(menu_command(1,0) && a->preview==i);
    adjust_choose(0);
    activity_timers=0;
    resets=activity_off;
    adjust_enter(0,BODY_POWER,5);
    for(unsigned i=4;i>=2;i--) assert(menu_command(-1,0) && a->preview==i);
    adjust_choose(0);
    assert(activity_off==resets+1);
    activity_timers=1;

    adjust_category(5,10);
    int y=category_y(10,0)+INLINE_TOP;
    assert(!contact(1,512,y));
    contact(1,686,y);
    adjust_scan(CATEGORY);
    assert(a->dragging==BODY_LCD+1 && a->position==7 && a->values[BODY_LCD]==5);
    contact(0,0,0);
    adjust_scan(CATEGORY);
    assert(a->values[BODY_LCD]==7 && !a->dragging && a->verified[BODY_LCD]==8);
    adjust_tap_row(1,BODY_EVF_AUTO);
    adjust_scan(CATEGORY);
    assert(a->values[BODY_EVF_AUTO]==1 && a->values[BODY_EVF]==~0u);
    writes=mock_adjust.writes;
    adjust_tap_row(2,BODY_EVF);
    adjust_scan(CATEGORY);
    assert(mock_adjust.writes==writes);
    adjust_tap_row(1,BODY_EVF_AUTO);
    adjust_scan(CATEGORY);
    adjust_enter(2,BODY_EVF,7);
    assert(!contact(1,512,BRIGHT_Y));
    contact(1,BRIGHT_LEFT+BRIGHT_WIDTH,BRIGHT_Y);
    adjust_scan(ADJUST_PAGE);
    assert(a->preview==12 && mock_body_param(314)->index==7);
    contact(0,0,0);
    adjust_scan(CATEGORY);
    assert(mock_body_param(314)->index==12 && a->verified[BODY_EVF]==13);

    /* Leaving the category before the Q scan cancels a pending toggle. */
    writes=mock_adjust.writes;
    adjust_tap_row(1,BODY_EVF_AUTO);
    assert(a->request==ADJUST_OPEN);
    level_tap(48,48);
    nav_root(MAIN);
    adjust_scan(MAIN);
    assert(mock_adjust.writes==writes && mock_body_param(323)->index==1);

    adjust_category(0,1);
    assert(a->bank==2 && a->values[ISO_MAX]==2);
    adjust_enter(2,ISO_BANK,2);
    adjust_choose(-2);
    assert(mock_adjust.selector==39 && mock_adjust.writes==writes && a->values[ISO_MAX]==4);
    adjust_enter(3,ISO_MAX,4);
    adjust_choose(1);
    assert(mock_adjust.last==2224 && mock_iso_param(2217)->bank[0]==5);
    /* ISO 400 ceiling. Rows 0..14 exceed it. Move the default from 80
       to 400 and verify that neither wheel permits crossing the other. */
    for(int start=22;start>15;) {
        adjust_enter(4,ISO_BASE,start);
        assert(a->allowed==(1u<<23)-(1u<<15));
        int steps=start-15>4?4:start-15;
        assert(!contact(1,650,145));
        contact(1,650,145+steps*WHEEL_STEP);
        adjust_scan(ADJUST_PAGE);
        assert(a->preview==(unsigned)(start-steps) && a->values[ISO_BASE]==(unsigned)start);
        contact(0,0,0);
        adjust_scan(CATEGORY);
        assert(mock_adjust.last==2211 && a->values[ISO_BASE]==(unsigned)(start-steps));
        start-=steps;
    }
    writes=mock_adjust.writes;
    adjust_enter(4,ISO_BASE,15);
    level_tap(650,WHEEL_MID-WHEEL_STEP);
    adjust_scan(ADJUST_PAGE);
    level_tap(48,48);
    adjust_scan(CATEGORY);
    adjust_enter(3,ISO_MAX,5);
    assert(a->allowed==0x3f);
    level_tap(650,WHEEL_MID+WHEEL_STEP);
    adjust_scan(ADJUST_PAGE);
    level_tap(48,48);
    adjust_scan(CATEGORY);
    assert(mock_adjust.writes==writes);
    adjust_enter(2,ISO_BANK,0);
    adjust_choose(1);
    assert(a->values[ISO_MAX]==3 && a->values[ISO_BASE]==22);
    adjust_enter(2,ISO_BANK,1);
    adjust_choose(1);
    assert(mock_adjust.writes==writes && mock_adjust.selector==39);
    assert(a->values[ISO_MAX]==2 && a->values[ISO_BASE]==22);
    adjust_enter(5,ISO_SLOW,24);
    adjust_choose(-1);
    assert(mock_adjust.last==2230 && mock_iso_param(2230)->bank[2]==25 &&
           mock_iso_param(2230)->bank[0]==26);

    /* Q left its photo root after release but before the next scan. */
    writes=mock_adjust.writes;
    accepted=a->written;
    adjust_enter(5,ISO_SLOW,23);
    level_tap(650,WHEEL_MID+WHEEL_STEP);
    assert(a->request==25);
    depth=2;
    assert(live_switch(Q_LINE) && !a->request && !a->loaded);
    mode=8; key=0; depth=0;
    submit(NULL,(struct Menu){8,0,0,0,0});
    nav_root(HOME);
    adjust_scan(HOME);
    assert(mock_adjust.writes==writes && a->written==accepted && mock_adjust.selector==39);
    assert(mock_iso_param(2230)->bank[2]==25 && !screen.held && screen.touches==screen.releases);
    qtest.enabled=0;
    reset_adjust_mock();
}
