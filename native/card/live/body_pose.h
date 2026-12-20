/* 1.14 "levelsens" publishes two circular angles in tenths of a degree
   before posting LEVEL_SENS_UPDATE. Read the producer, since the UI copy
   can remain at its initial (0,0) when Fuji's horizon is disabled. */
enum {
    LEVEL_FAULT=0x20ed2bc, LEVEL_PITCH_FAULT=0x20ed2c0,
    LEVEL_TIMER=0x20ed318, LEVEL_ROLL=0x20ed324,
    LEVEL_PITCH=0x20ed358, LEVEL_STATUS=0x20ed35c
};
static int circular_angle(unsigned value) {
    return value>=1800?(int)value-3600:(int)value;
}
static unsigned body_sample(void) {
    struct BodyPose *p=&live_report.body;
    unsigned packed=0;
    ++p->reads;
    p->timer=live_word(LEVEL_TIMER);
    p->ready=(live_word(LEVEL_STATUS)>>8)&255;
    p->fault=live_word(LEVEL_FAULT);
    p->pitch_fault=live_word(LEVEL_PITCH_FAULT);
    p->roll=live_word(LEVEL_ROLL);
    p->pitch=live_word(LEVEL_PITCH);
    if(p->timer && p->ready==1 && !p->fault && !p->pitch_fault &&
       p->roll<3600 && p->pitch<3600) {
        if(p->roll!=live_word(LEVEL_ROLL) || p->pitch!=live_word(LEVEL_PITCH) ||
           p->timer!=live_word(LEVEL_TIMER) || live_word(LEVEL_FAULT) ||
           live_word(LEVEL_PITCH_FAULT) || ((live_word(LEVEL_STATUS)>>8)&255)!=1) {
            ++p->unstable;
            return live_report.spirit.observed;
        }
        int roll=-circular_angle(p->roll),pitch=circular_angle(p->pitch);
        /* Landscape LCD only. Do not turn wraparound or sentinel values
           into an apparent level indication. */
        if(roll>=-900 && roll<=900 && pitch>=-900 && pitch<=900) {
            packed=(POSE_TAG<<24) | (unsigned)(pitch+900)<<12 | (unsigned)(roll+900);
            ++p->accepted;
        }
    }
    if(!packed) ++p->unavailable;
    __atomic_store_n(&p->packed,packed,__ATOMIC_RELEASE);
    /* The optional test mailbox is zero on hardware. Valid body data
       always takes precedence, including when both axes are centered. */
    unsigned sim=live_report.spirit.sample;
    p->source=packed?1u:(sim>>24)==POSE_TAG?2u:0u;
    return packed?packed:sim;
}
