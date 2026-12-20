#ifndef GFX100RF_CANVAS_H
#define GFX100RF_CANVAS_H
#include <stdint.h>

/* The menu computes straight ARGB colours, as used by QImage::Format_RGB32.
   The rear LCD converter takes 0xRRGGBBAA (A,B,G,R bytes on the A53).
   Pack on store, after tinting and antialiasing. Native OpenVG objects
   carry separate float channels and never pass through this adapter. */
static inline uint32_t gfx_canvas_word(uint32_t argb) {
#ifdef GFX_CAMERA_OSD
    return (argb<<8) | (argb>>24);
#else
    return argb;
#endif
}
#endif
