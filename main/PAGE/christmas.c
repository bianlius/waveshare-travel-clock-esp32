#include "sdkconfig.h"
#if !defined(CONFIG_GVIEW_AI_PASSPORT)
#include "christmas.h"
#include "christmas_scene.h"
#include "winter.h"
#include "pageDraw.h"
#include "HOME/home.h"
#include "GVIEW/gview.h"
#include "sound.h"
#include "esp_timer.h"
#include <math.h>
#ifdef ESP_PLATFORM
#include "imu_rotation.h"
#endif

_Static_assert(WS_UI_WIDTH == CHRISTMAS_SIDE, "PointSanta uses a 240 x 240 viewport");

static bool sceneStarted;
static int64_t lastFrameUs;
static int64_t steerUntilUs;
static float keyTilt;

void christmasDrop(int x) {
    if ((unsigned)x < CHRISTMAS_SIDE) christmasSceneGift(x);
}

static void steerAndDrop(int direction) {
    keyTilt = direction * .32f;
    steerUntilUs = esp_timer_get_time() + 850000;
    christmasDrop(direction < 0 ? CHRISTMAS_SIDE / 4 : CHRISTMAS_SIDE * 3 / 4);
}

static void leftDrop(void) { steerAndDrop(-1); }
static void rightDrop(void) { steerAndDrop(1); }
static void blizzard(void) { christmasSceneBlizzard(1); }

static void renderChristmas(void) {
    rendWin(WS_UI_LEFT, 0, WS_UI_RIGHT, CHRISTMAS_SIDE, BGColor);
    int64_t now = esp_timer_get_time();
    float dt = fminf(.1f, (now-lastFrameUs) * .000001f);
    lastFrameUs = now;

    float tilt = 0;
#ifdef ESP_PLATFORM
    int gesture = imuChristmasTakeGesture();
#endif
    if (aClockTimes) return;
#ifdef ESP_PLATFORM
    if (gesture > 0) christmasDrop(gesture);
    else if (gesture < 0) christmasSceneBlizzard(gesture == CHRISTMAS_GUST_LEFT ? -1 : 1);
    tilt = imuChristmasTilt() / 8192.f;
#endif
    if (now < steerUntilUs) tilt = keyTilt;

    // PointSanta writes native RGB565 to the contiguous GVIEW crop.
    christmasSceneFrame(dt, tilt);
    for (unsigned i = 0; i < CHRISTMAS_SIDE * CHRISTMAS_SIDE; ++i)
        picCache[i] = __builtin_bswap16(picCache[i]);
}

void christmasInit(void) {
    homeState = 6;
    pageNow = PAGE_CHRISTMAS;
    BGColor = 0;
    resetPageView(renderChristmas);
    if (!sceneStarted) {
        christmasSceneBegin(picCache);
        sceneStarted = true;
    }
    lastFrameUs = esp_timer_get_time() - 40000;
    steerUntilUs = 0;
#ifdef ESP_PLATFORM
    imuChristmasTakeGesture();
#endif
    mainViewBindKeys(winterInit,renderHomeInit);
    mainViewBindShowKeys(leftDrop, rightDrop, blizzard);
}
#endif
