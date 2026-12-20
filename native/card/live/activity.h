/* 1.14 restarts its own inactivity timers on physical motion (0x2dd4d7c).
   The power-off setting, also changed on this scan, calls the same routine
   at 0x2e7a530. Never alter the selected intervals or synthesize key input. */
enum { ACTIVITY_GAP=30 };
extern void stock_reset_power_off(void);
extern void stock_reset_standby(void);
extern void stock_reset_power_save(void);

static int activity_ready(void) {
    return nav.covered && screen.page!=PASS && photo_program() &&
           live_word(0x288eba8)==3 && live_word(0x288ebd0)!=1 &&
           live_word(0x20f0e08)==1 && live_word(0x20f0e04)==1 && live_word(0x21217c8)==1 &&
           (in_menu() || drive_menu_ready());
}

/* Only the Q scan drains input. Do not wake on a redraw, inertia or a
   held contact. Retain the photo/suspend guards from 0x2da3348. */
static void activity_poll(void) {
    struct MenuActivity *a=&live_report.activity;
    if(!__atomic_exchange_n(&a->requested,0,__ATOMIC_ACQ_REL)) return;
    unsigned now=live_report.view.ticks;
    if(((a->power_off || a->standby || a->power_save) && now-a->last<ACTIVITY_GAP) ||
       !activity_ready()) return;
    /* 0x2da06d4/0x2da079c store timer handles at 0x288de60 + 4*id.
       A zero handle means the body has disabled or suspended that timer. */
    a->last=now;
    if(live_word(0x288de6c)) { stock_reset_power_off(); ++a->power_off; }
    if(live_word(0x288def0)) { stock_reset_power_save(); ++a->power_save; }
    if(live_word(0x288de78)) { stock_reset_standby(); ++a->standby; }
}
