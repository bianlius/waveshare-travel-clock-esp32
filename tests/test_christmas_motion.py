"""Exercise Waveshare tilt mapping with the actual PointSanta motion filter."""

from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from fetch_christmas_scene import fetch_scene


def function(source, signature):
    start = source.index(signature)
    brace = source.index("{", start)
    depth = 1
    end = brace + 1
    while depth:
        depth += (source[end] == "{") - (source[end] == "}")
        end += 1
    return source[start:end] + "\n"


imu = (ROOT / "ports/waveshare/imu_rotation.c").read_text()
scene = (ROOT / "main/PAGE/christmas_scene.cpp").read_text()
production = "\n".join([
    function(scene, "void christmasMotionReset(void)"),
    function(scene, "int christmasMotionSample("),
    function(imu, "static void publishChristmasMotion("),
])
harness = r'''
#include <assert.h>
#include <atomic>
#include <stdint.h>
#include <stdio.h>
#include "christmas_scene.h"
#include "Motion.h"
#include "Shake.h"
#define LCD_PRISM_HORIZONTAL 4
static Motion motion;
static Shake shake;
static std::atomic<int> christmasTilt{0}, christmasGesture{0};
static int64_t clockUs;
static int64_t esp_timer_get_time(void){ return clockUs; }
__PRODUCTION__
static int settle(int x,int y,int z,int transform){
    for(int i=0;i<150;++i){
        clockUs+=10000;
        publishChristmasMotion(x,y,z,transform);
    }
    return christmasTilt.load();
}
static void neutral(int transform){
    christmasMotionReset();
    christmasGesture.store(0);
    assert(settle(0,0,8192,transform)==0);
}
int main(void){
    // In the standard prism mount, lowering the viewer's right edge gives
    // negative sensor X. The reflected sled must move right (positive tilt).
    neutral(LCD_PRISM_HORIZONTAL);
    const int prismRight=settle(-4096,0,7094,LCD_PRISM_HORIZONTAL);
    assert(prismRight>3500 && prismRight<4100);
    assert(settle(0,0,8192,LCD_PRISM_HORIZONTAL)==0);
    const int prismLeft=settle(4096,0,7094,LCD_PRISM_HORIZONTAL);
    assert(prismLeft< -3500 && prismLeft> -4100);
    assert(prismRight== -prismLeft);

    // Ordinary screen orientations retain their calibrated physical axes.
    const int right[4][2]={{-4096,0},{0,4096},{4096,0},{0,-4096}};
    for(int transform=0;transform<4;++transform){
        neutral(transform);
        assert(settle(right[transform][0],right[transform][1],7094,transform)==prismRight);
        assert(settle(-right[transform][0],-right[transform][1],7094,transform)==prismLeft);
    }

    neutral(LCD_PRISM_HORIZONTAL);
    assert(settle(-200,0,8190,LCD_PRISM_HORIZONTAL)==0);
    assert(settle(200,0,8190,LCD_PRISM_HORIZONTAL)==0);
    assert(settle(0,4096,7094,LCD_PRISM_HORIZONTAL)==0);
    assert(settle(-8192,0,0,LCD_PRISM_HORIZONTAL)>8000);
    assert(settle(8192,0,0,LCD_PRISM_HORIZONTAL)< -8000);
    puts("PASS: prism sled follows left/right tilt, recentres and retains the dead zone; all ordinary rotations retain their direction");
}
'''

with tempfile.TemporaryDirectory(prefix="gview-christmas-motion-") as directory:
    source = Path(directory) / "motion.cpp"
    binary = Path(directory) / "motion"
    source.write_text(harness.replace("__PRODUCTION__", production))
    subprocess.run([
        "c++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
        "-fsanitize=address,undefined", "-I", str(fetch_scene()),
        "-I", str(ROOT / "main/PAGE"), str(source), "-o", str(binary),
    ], check=True)
    subprocess.run([str(binary)], check=True)
