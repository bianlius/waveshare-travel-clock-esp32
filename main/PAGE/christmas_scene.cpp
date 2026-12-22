#include "christmas_scene.h"
#include "Scene.h"
#include <math.h>
#include "Motion.h"
#include "Shake.h"

static_assert(Scene::Side == CHRISTMAS_SIDE, "PointSanta must render at panel resolution");

namespace {
uint16_t *scenePixels;
constexpr int StarX = CHRISTMAS_SIDE / 2, StarY = 22;
struct Mote { int8_t x, y; uint8_t brightness, phase; };
Mote motes[300];

// Scatter once so the glow twinkles without flickering between random shapes.
void makeTreeGlow() {
    uint32_t seed = 924;
    auto randomUnit = [&seed]() {
        seed = seed * 1664525u + 1013904223u;
        return (seed >> 8) / 16777216.f;
    };
    for (auto &m : motes) {
        float angle = randomUnit()*6.2831853f;
        float distance = randomUnit();
        float radius = (16.f + 2.8f*cosf(5*angle))*distance;
        m.x = lroundf(radius*sinf(angle));
        m.y = -lroundf(radius*cosf(angle));
        m.brightness = (1.f-.56f*distance)*(125+130*randomUnit());
        m.phase = randomUnit()*16;
    }
}

// Add warm light to the existing treetop, preserving its central sparkle.
void glow(int x, int y, int level) {
    auto &dst = scenePixels[y*CHRISTMAS_SIDE+x];
    int r = (dst >> 11) + (level >> 3);
    int g = ((dst >> 5) & 63) + level*45/255;
    int b = (dst & 31) + level*6/255;
    dst = ((r>31?31:r)<<11) | ((g>63?63:g)<<5) | (b>31?31:b);
}

void drawTreeGlow(float dt) {
    static float phase;
    phase = fmodf(phase + dt*2.f, 6.2831853f);
    int lights[16];
    for (int i=0;i<16;++i) lights[i] = 168 + 86*sinf(phase+i*.3926991f);
    for (const auto &m : motes) {
        int x=StarX+m.x, y=StarY+m.y;
        int light=m.brightness*lights[m.phase]/256;
        glow(x,y,light);
        glow(x-1,y,light/6);
        glow(x+1,y,light/6);
        glow(x,y-1,light/6);
        glow(x,y+1,light/6);
    }
}
} // namespace

void christmasSceneBegin(uint16_t *pixels) {
    scenePixels = pixels;
    makeTreeGlow();
    Scene::begin(pixels);
}

void christmasSceneFrame(float seconds, float tilt) {
    Scene::frame(seconds, tilt);
    drawTreeGlow(seconds);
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
