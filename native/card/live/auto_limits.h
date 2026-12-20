#ifndef GFX_LIVE_AUTO_LIMITS_H
#define GFX_LIVE_AUTO_LIMITS_H

#include "limits_values.h"

extern unsigned stock_param_get(unsigned key);
extern unsigned stock_param_allowed(unsigned key,unsigned index);
extern void stock_param_set(unsigned key,unsigned index);
extern unsigned stock_setting(unsigned key,unsigned factory);

/* Call on the photo Q task in PSAM. The display callback only needs
   limits_values.h. The current Auto ISO selector (0x1419b2c) returns
   37..39 for AUTO1..3. 0x11f6870 maps other selectors to bank zero. */
static inline unsigned limits_active(void) {
    unsigned bank=stock_param_get(2193)-37u;
    return bank<3?bank:0;
}

/* The program tables at 0x19a5998, 0x19a5548 and 0x19a5770 map PSAM
   to the three consecutive keys starting seven past each menu key.
   Field order here is maximum, default, minimum shutter speed. */
static inline unsigned limits_key(unsigned field) {
    return field==0?2217:field==1?2204:2230;
}

/* The ISO tables at 0x1860148 and 0x185fe08 start at code 0. The
   speed menu at 0x18bb340 exposes only codes 2..26 of 0x185ff88. */
static inline unsigned limits_read(unsigned bank,unsigned field) {
    if(bank>=3 || field>=3) return ~0u;
    unsigned code=stock_setting(limits_key(field)+7+bank,0);
    unsigned row=code-(field==2?2u:0u);
    return row<limits_count(field)?row:~0u;
}

static inline int limits_allowed(unsigned bank,unsigned field,unsigned row) {
    if(bank>=3 || row>=limits_count(field)) return 0;
    if(field<2) {
        unsigned other=limits_read(bank,1-field);
        /* Descending scales. Never change the other member of the pair. */
        if(other==~0u || (field?row<3*other:3*row>other)) return 0;
    }
    return !stock_param_allowed(limits_key(field),row+(field==2?2u:0u));
}

static inline int limits_commit(unsigned bank,unsigned field,unsigned row) {
    unsigned old=limits_read(bank,field);
    if(old==~0u || !limits_allowed(bank,field,row)) return 0;
    if(old==row) return 1;
    /* Active keys dispatch through 0x2e75798..0x2e75834 and update AE.
       Other banks use the indexed PSAM setting path at 0x2e7ac70.
       Editing a preset must never select it or move the ISO dial. */
    unsigned key=limits_key(field);
    if(bank!=limits_active()) key+=7+bank;
    stock_param_set(key,row+(field==2?2u:0u));
    return limits_read(bank,field)==row;
}

#endif
