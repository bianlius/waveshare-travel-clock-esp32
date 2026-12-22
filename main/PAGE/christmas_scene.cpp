#include "christmas_scene.h"
#include "Scene.h"
#include "Motion.h"
#include "Shake.h"

static_assert(Scene::Side == CHRISTMAS_SIDE, "PointSanta must render at panel resolution");

void christmasSceneBegin(uint16_t *pixels) {
    Scene::begin(pixels);
}

void christmasSceneFrame(float seconds, float tilt) {
    Scene::frame(seconds, tilt);
}

void christmasSceneGift(int x) {
    Scene::snowfallBurst(x);
}

void christmasSceneBlizzard(int direction) {
    Scene::startBlizzard(direction);
}

static Motion motion;
static Shake shake;

void christmasMotionReset(void) {
    motion = Motion{};
    shake = Shake{};
}

int christmasMotionSample(int x, int y, int z, uint32_t ms, int *tilt) {
    const float ax = x / 8192.f, ay = y / 8192.f, az = z / 8192.f;
    int gust = shake.sample(ax, ay, az, ms);
    bool tapped = motion.sample(ax, ay, az, ms) && !shake.inSwing(ms);
    *tilt = static_cast<int>(motion.tilt * 8192.f);
    if (gust) return gust < 0 ? CHRISTMAS_GUST_LEFT : CHRISTMAS_GUST_RIGHT;
    return tapped ? motion.tap.column : 0;
}
