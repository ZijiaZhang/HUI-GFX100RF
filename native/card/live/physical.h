/* A touch override lasts until its corresponding physical dial changes
   detent. A single transient, contact bounce, or an unrecognised position
   must not clear a software selection. The ISO ring is relative to SS. */
void dial_poll(void) {
    /* Keep the old baseline while the user's finger owns a control. */
    if(screen.held) return;
    struct MenuInput *m=&live_report.menu;
    unsigned f=slot(table_F,18,dials.raw[0]),ss=slot(table_SS,16,dials.raw[1]);
    unsigned iso=slot(table_ISO,23,dials.raw[2]),ev=slot(table_EV,20,dials.raw[3]);
    unsigned physical[4]={f,ss,ss && iso?1+(iso-1+offset(ss))%23:0,ev};
    unsigned changed=0;
    for(unsigned i=0;i<4;i++) {
        unsigned detent=physical[i];
        if((i==1 || i==2) && (!ss || !iso)) detent=0;
        if(detent && m->sample[i]==detent && m->stable[i]!=detent) {
            if(m->stable[i]) changed|=1u<<i;
            m->stable[i]=detent;
        }
        m->sample[i]=detent;
    }
    if(!changed) return;
    if(nav.covered) menu_activity();
    /* Either physical control can change PSAM while a picker is returning. */
    if(changed&3) exposure_cancel();
    if(changed&1) dials.iris=0;
    if(changed&8) dials.ev=0;
    if((changed&6) && ss && iso && dials.pair) {
        unsigned pair=effective_pair();
        unsigned old_ss=slot(table_SS,16,pair&65535);
        unsigned old_iso=slot(table_ISO,23,pair>>16);
        if(old_ss && old_iso) {
            unsigned speed=changed&2?ss:old_ss;
            unsigned gain=changed&4?physical[2]:1+(old_iso-1+offset(old_ss))%23;
            unsigned r=1+(gain-1+23-offset(speed))%23;
            unsigned next=speed==ss && r==iso?0:
                center(table_SS[speed-1])|(center(table_ISO[r-1])<<16);
            __atomic_store_n(&dials.pair,next,__ATOMIC_RELEASE);
        }
    }
    ++m->physical;
    if(screen.page==PICK && screen.field>=1 && screen.field<=4 && (changed&(1u<<(screen.field-1)))) editor.active=0;
    if(nav.covered) live_refresh();
}
