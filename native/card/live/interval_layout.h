#ifndef GFX_LIVE_INTERVAL_LAYOUT_H
#define GFX_LIVE_INTERVAL_LAYOUT_H

/* Both pages use the same three touch columns. Only the centre strip
   slides. The header, page indicators and Start/Stop stay in place. */
enum {
    INTERVAL_LEFT=62, INTERVAL_CELL=300,
    INTERVAL_TIME_Y=318, INTERVAL_TIME_HALF=134, INTERVAL_DOTS_Y=507,
    INTERVAL_ACTION_X=212, INTERVAL_ACTION_Y=566,
    INTERVAL_ACTION_W=600, INTERVAL_ACTION_H=104
};

#endif
