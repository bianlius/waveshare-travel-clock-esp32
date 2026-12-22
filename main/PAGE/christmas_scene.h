#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { CHRISTMAS_SIDE = 240 };

void christmasSceneBegin(uint16_t *pixels);
void christmasSceneFrame(float seconds, float tilt);
void christmasSceneGift(int x);
void christmasSceneBlizzard(int direction);

// A positive event is a gift column. Negative events are left/right gusts.
enum { CHRISTMAS_GUST_LEFT = -1, CHRISTMAS_GUST_RIGHT = -2 };
void christmasMotionReset(void);
int christmasMotionSample(int x, int y, int z, uint32_t ms, int *tilt);

#ifdef __cplusplus
}
#endif
