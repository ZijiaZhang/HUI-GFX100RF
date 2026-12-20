#ifndef GFX_EXPOSURE_VALUE_H
#define GFX_EXPOSURE_VALUE_H

#include <stdint.h>

unsigned live_word(uintptr_t address);

/* X2D II pp. 24–25, 66–67. The number next to the scale is Av + Tv.
   The scale itself shows compensation or a manual-mode meter deviation. */
struct ExposureValue {
    int ev10, ev100_10, meter10;
    unsigned iso, valid, meter_valid, f10, denominator;
};

static inline int exposure_tenths(int hundredths) {
    return (hundredths + (hundredths < 0 ? -5 : 5)) / 10;
}

/* Follow 1.14's Sv thresholds (0x1613cd4) and ISO labels (0x1617028).
   The final threshold skips directly from 25600 to 51200. */
static inline unsigned exposure_iso(unsigned sv) {
    if (sv < 400 || sv > 1400) return 0;
    unsigned step = sv / 10, thresholds = 0;
    for (unsigned i = 0; i < 31; ++i) {
        if (!(i & 3)) thresholds = live_word(0x1ba7b38 + i);
        if (step < (thresholds & 255))
            return live_word(0x1ba8ee8 + 4 * (6 + i));
        thresholds >>= 8;
    }
    return live_word(0x1ba8ee8 + 4 * 37);
}

static inline struct ExposureValue live_exposure_value(void) {
    struct ExposureValue out = {0};
    /* Stock 1.14 computes Av at 0x161f320 and stores it at 0x15c967c.
       Both Av and the Tv getter 0x15c67c0 use hundredths of a stop.
       Check Tv against the paired AE result and reject changing samples. */
    unsigned f = live_word(0x23320b8) & 65535;
    unsigned ss = live_word(0x24ec3a0);
    unsigned ae = live_word(0x26b97e8);
    int av = (int32_t)live_word(0x23320bc);
    int tv = (int32_t)live_word(0x24ec398);
    if (av < 400 || av > 900 || tv < -1200 || tv > 1500 ||
        tv != (int16_t)ae || av != (int32_t)live_word(0x23320bc) ||
        ae != live_word(0x26b97e8) || tv != (int32_t)live_word(0x24ec398)) return out;
    out.ev10 = exposure_tenths(av + tv);
    out.valid = 1;
    /* Show the actual AUTO values in grey only for settled readbacks.
       A long exposure has no integer reciprocal on the control screen. */
    if (f >= 400 && f <= 2200 && f == (live_word(0x23320b8) & 65535))
        out.f10 = (f + 5) / 10;
    if (tv > 0 && ss >= 200 && ss <= 9999900 && !(ss % 100) &&
        ss == live_word(0x24ec3a0)) out.denominator = ss / 100;
    unsigned sv = ae >> 16;
    out.iso = exposure_iso(sv);
    /* At ISO 100 the APEX sensitivity value is 5. Normalizing this
       exposure does not establish the brightness of the metered scene. */
    if (out.iso) out.ev100_10 = exposure_tenths(av + tv + 500 - (int)sv);
    /* In M, 1.14 publishes the signed deviation in 0.01 EV at AE +0x14
       (0x3211868). +0x29 is cleared on reset and checked at 0x32117ec.
       The native scale stores the same value followed by its signed
       third-stop index (0x15c85e8, table 0x1b86e20). Cross-check both
       before reporting even a zero reading. The caller checks fixed ISO. */
    if (out.iso && live_word(0x2849358) == 36) {
        unsigned published = live_word(0x26b9808);
        unsigned pair = live_word(0x26b97f4);
        unsigned scale = live_word(0x24ec3cc);
        int delta = (int16_t)pair;
        int magnitude = delta < 0 ? -delta : delta;
        int thirds = magnitude >= 500 ? 15 : (3 * magnitude + 50) / 100;
        if ((uint8_t)(published >> 8) == 1 && magnitude < INT16_MAX &&
            delta == (int16_t)scale &&
            (int8_t)(scale >> 16) == (delta < 0 ? -thirds : thirds) &&
            pair == live_word(0x26b97f4) && ae == live_word(0x26b97e8) &&
            published == live_word(0x26b9808)) {
            out.meter10 = exposure_tenths(delta);
            out.meter_valid = 1;
        }
    }
    return out;
}

#endif
