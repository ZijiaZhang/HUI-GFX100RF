/* Distinct from Live's counters so a missing firmware call fails the test. */
static unsigned activity_off,activity_standby,activity_save;
/* Changing Never to a duration must also establish a new timer. */
void stock_reset_power_off(void) { ++activity_off; }
void stock_reset_standby(void) { assert(activity_timers&2); ++activity_standby; }
void stock_reset_power_save(void) { assert(activity_timers&4); ++activity_save; }
static void activity_test(void) {
    struct MenuActivity *a=&live_report.activity;
    *a=(struct MenuActivity){0};
    activity_off=activity_standby=activity_save=0;
    qtest.enabled=1;
    wb.mode=35;
    output=pending=target=raw=rear_raw=1;
    nav=(struct Navigation){0};
    live_report.menu=(struct MenuInput){0};
    nav_root(HOME);
    for(unsigned n=0;n<120;++n) {
        live_refresh();
        assert(live_switch(Q_LINE));
    }
    assert(!activity_off);
    assert(!contact(1,864,621));
    assert(!activity_off && live_switch(Q_LINE) && activity_off==1);
    /* A resting finger and slight panel jitter must not defeat sleep. */
    for(unsigned n=0;n<120;++n) {
        assert(!contact(1,861+n%7,621));
        assert(live_switch(Q_LINE));
    }
    assert(activity_off==1);
    assert(!contact(1,730,620) && live_switch(Q_LINE));
    assert(activity_off==2);
    assert(!contact(1,633,620) && live_switch(Q_LINE));
    contact(0,0,0);
    for(unsigned n=0;n<120;++n) assert(live_switch(Q_LINE));
    assert(activity_off==2 && !activity_standby && !activity_save);

    /* Only the active timers are reset. Coalesce simultaneous inputs. */
    live_report.pager=(struct Pager){0};
    nav=(struct Navigation){0};
    nav_root(HOME);
    live_turn(129,0);
    live_turn(135,1);
    assert(!a->requested);
    activity_timers=7;
    live_turn(129,1);
    live_turn(132,1);
    assert(live_switch(Q_LINE));
    assert(activity_off==3 && activity_standby==1 && activity_save==1);
    live_report.view.ticks+=ACTIVITY_GAP;
    assert(live_menu_ok(3461)==4095 && a->requested);
    activity_timers=2;
    activity_poll();
    assert(activity_off==3 && activity_standby==2 && activity_save==1);
    assert(live_menu_ok(3461)==4095 && !a->requested);
    assert(live_menu_ok(4095)==4095);
    live_report.view.ticks+=ACTIVITY_GAP;
    rear_raw=0;
    assert(live_rear_press(13) && a->requested);
    activity_timers=4;
    activity_poll();
    assert(live_rear_press(13) && !a->requested && activity_save==2);
    rear_raw=1;
    assert(live_rear_press(13));
    live_report.menu=(struct MenuInput){0};

    /* Stale covered frames, a switch away from the LCD and suspended
       timers cannot lead to a delayed reset after control returns. */
    live_report.view.ticks+=ACTIVITY_GAP;
    activity_timers=7;
    live_turn(133,1);
    mode=8; key=0;
    activity_poll();
    nav_root(HOME);
    menu_activity(); activity_suspend=1; activity_poll(); activity_suspend=0;
    menu_activity(); activity_state=4; activity_poll(); activity_state=3;
    menu_activity(); output=2; activity_poll(); output=1;
    menu_activity(); activity_timers=0; activity_poll(); activity_timers=1;
    activity_poll();
    assert(!a->requested && activity_off==3 && activity_standby==2 && activity_save==2);

    mode=53; key=18; depth=2;
    qtest.enabled=0;
    mock_drive.item=2548;
    mock_drive.descriptor=0x18a3778;
    mock_drive.ready=1;
    mock_drive.child=0;
    screen.page=INTERVAL_PAGE;
    live_report.view.ticks+=ACTIVITY_GAP;
    assert(!contact(1,512,220));
    activity_poll();
    assert(activity_off==4 && a->power_off==4 && a->standby==2 && a->power_save==2);
    contact(0,0,0);
}
