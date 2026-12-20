/* cc -std=c11 -Wall -Wextra -Werror test_about.c -o /tmp/test-about */
#include <assert.h>
#include <stdint.h>

static unsigned ready,present,levels,wear,unplug,cycles;
static unsigned live_word(uintptr_t p) {
    switch(p) {
        case 0x29a87bc:return cycles;
        case 0x20ec614:return ready;
        case 0x20ec638:return present;
        case 0x20ec6d8:return levels;
        case 0x20ec6f0:if(unplug) present=0; return wear;
        default:assert(0); return 0;
    }
}
#include "about.h"

int main(void) {
    unsigned percent,age;
    assert(about_cycles()==0);
    cycles=1234567;
    assert(about_cycles()==1234567);
    cycles=~0u;
    assert(about_cycles()==~0u);
    assert(!about_battery(&percent,&age));
    ready=1;
    wear=4;
    assert(!about_battery(&percent,&age)); /* external supply */
    present=1;
    levels=(95u<<16)|61;
    for(wear=0;wear<=4;++wear) {
        assert(about_battery(&percent,&age));
        assert(percent==61 && age==wear);
    }
    levels=100;
    assert(about_battery(&percent,&age) && percent==100 && age>4);
    wear=0;
    levels=0xffff;
    assert(about_battery(&percent,&age) && !percent && !age);
    unplug=1;
    assert(!about_battery(&percent,&age));
    return 0;
}
