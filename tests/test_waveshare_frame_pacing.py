"""Exercise the production tasks with preemption and delayed SPI completion."""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
source = (ROOT / "ports/waveshare/main.c").read_bytes().decode("gb18030")


def function(signature):
    start = source.index(signature)
    end = source.index("{", start) + 1
    depth = 1
    while depth:
        depth += (source[end] == "{") - (source[end] == "}")
        end += 1
    return source[start:end] + "\n"


harness = r'''
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <setjmp.h>
typedef uint32_t TickType_t;
typedef int SemaphoreHandle_t;
#define pdMS_TO_TICKS(ms) ((ms)/10)
#define pdTRUE 1
#define portMAX_DELAY UINT32_MAX
#define PAGE_HOME 0
#define PAGE_GARDEN 1
#define PAGE_SHOP 2
#define PAGE_GARDENSHOP 3
typedef struct { int unused; } FrameTiming;
static uint8_t fps=25, pageNow;
static unsigned FrameRateTemp, rendSX, rendSY, rendEX=320, rendEY=240;
static int lcd_buffer_available=1, spiTaskHandle=2;
static uint32_t lcd_last_send_us;
static uint32_t tick, work_ticks=1, first_work_ticks=1, spi_ticks=3, finish_tick;
static unsigned prepared_version, reading_version, frames, frame_limit=120;
static uint32_t starts[120];
static int available, pending, cpu_owns, read_finished;
static jmp_buf frame_done, spi_blocked;
static TickType_t xTaskGetTickCount(void){ return tick; }
static int64_t esp_timer_get_time(void){ return (int64_t)tick*10000; }
static void vTaskDelay(TickType_t delay){ assert(delay==1); tick+=delay; }
static void vTaskDelayUntil(TickType_t *next,TickType_t delay){
    *next+=delay;
    assert((int32_t)(*next-tick)>0);
    tick=*next;
}
static void keyCheckC(void){
    if(frames==frame_limit) longjmp(frame_done,1);
    starts[frames++]=tick;
}
static uint8_t homeForestVisible(void){ return frames%2; }
static void update(void){ tick+=frames==1 ? first_work_ticks : work_ticks; }
static void wifiProcessSavedConnection(void){}
static void drawPageReturnHint(void){}
static void LCD_SetSkipUnchanged(int enabled){ (void)enabled; }
static void LCD_PrepareFrame(unsigned a,unsigned b,unsigned c,unsigned d){
    (void)a;(void)b;(void)c;(void)d;
    assert(cpu_owns && !pending);
    ++prepared_version;
}
static void xTaskNotifyGive(int task){
    assert(task==spiTaskHandle && cpu_owns && !pending);
    reading_version=prepared_version;
    pending=1; cpu_owns=0; read_finished=0; finish_tick=tick+spi_ticks;
}
static unsigned ulTaskNotifyTake(int clear,unsigned timeout){
    assert(clear==pdTRUE && timeout==portMAX_DELAY);
    if(!pending) longjmp(spi_blocked,1);
    return 1;
}
static void LCD_SendPrepared(void){
    assert(pending && !cpu_owns && prepared_version==reading_version);
    if((int32_t)(finish_tick-tick)>0) tick=finish_tick;
    read_finished=1;
}
static void xSemaphoreGive(int handle){
    assert(handle==lcd_buffer_available && pending && read_finished);
    assert(prepared_version==reading_version);
    available=1; pending=0;
}
void SceneTask(void *arg);
static int xSemaphoreTake(int handle,unsigned timeout){
    assert(handle==lcd_buffer_available && timeout==portMAX_DELAY && !cpu_owns);
    if(pending && !setjmp(spi_blocked)) SceneTask(NULL);
    assert(available);
    available=0; cpu_owns=1;
    return pdTRUE;
}
static void recordFrameTiming(FrameTiming *timing,int64_t started,int64_t rendered,
                              int64_t acquired,int64_t prepared,uint8_t forest,
                              uint32_t send_us,uint8_t late){
    (void)timing;(void)forest;(void)send_us;(void)late;
    assert(started<=rendered && rendered<=acquired && acquired<=prepared);
}
__PRODUCTION__
static void run(unsigned render_ticks,unsigned send_ticks,unsigned first_ticks){
    tick=0;frames=0;FrameRateTemp=0;available=0;cpu_owns=0;
    pending=1;read_finished=0;finish_tick=send_ticks;
    prepared_version=reading_version=0;
    work_ticks=render_ticks;first_work_ticks=first_ticks;spi_ticks=send_ticks;
    if(!setjmp(frame_done)) rendLcd(NULL);
    assert(FrameRateTemp==frame_limit);
    for(unsigned i=1;i<frame_limit;++i){
        // An overloaded pipeline must never burst to catch up stale frames.
        assert(starts[i]-starts[i-1]>=4);
        if(render_ticks==1 && send_ticks==3 && first_ticks==1) assert(starts[i]==i*4);
    }
}
int main(void){
    run(1,3,1);  // Rendering takes 10 ms, SPI 30 ms: still 25 FPS, not 20 FPS.
    run(1,7,1);  // The prepared buffer remains immutable through delayed SPI.
    run(7,3,7);  // A slow renderer drops deadlines without a catch-up burst.
    run(1,3,7);  // Recovery also maintains spacing after a single slow frame.
    TickType_t next=UINT32_MAX-2;
    tick=UINT32_MAX-1;
    waitForFrameDeadline(&next,4);
    assert(tick==1 && next==1);
    puts("PASS: absolute 40 ms pacing, deadline overrun, tick wrap and 480 delayed SPI handoffs");
}
'''
production = "\n".join(function(signature) for signature in (
    "static void waitForFrameDeadline(", "void rendLcd(", "void SceneTask("))
with tempfile.TemporaryDirectory(prefix="travel-frame-pacing-") as directory:
    path = Path(directory)
    (path / "test.c").write_text(harness.replace("__PRODUCTION__", production))
    subprocess.run(["cc", "-std=c11", "-Wall", "-Wextra", "-Werror",
                    "-Wno-unused-parameter", "-fsanitize=address,undefined",
                    str(path / "test.c"), "-o", str(path / "test")], check=True)
    subprocess.run([str(path / "test")], check=True)

# Five-second windows count complete frame intervals, without startup FPS bias.
timing_type = source[source.index("typedef struct {", source.index("static void waitForFrameDeadline(")):source.index("} FrameTiming;") + len("} FrameTiming;")]
timing_harness = r'''
#include <stdint.h>
#include <stdio.h>
static unsigned pageNow;
__TYPE__
__RECORD__
int main(void){
    FrameTiming timing={0};
    for(unsigned i=0;i<=250;++i){
        int64_t start=(int64_t)i*40000;
        recordFrameTiming(&timing,start,start+10000,start+10000,start+12000,i>125,26000,0);
    }
}
'''
with tempfile.TemporaryDirectory(prefix="travel-frame-timing-") as directory:
    path=Path(directory)
    (path/"test.c").write_text(timing_harness.replace("__TYPE__",timing_type).replace("__RECORD__",function("static void recordFrameTiming(")))
    subprocess.run(["cc","-std=c11","-Wall","-Wextra","-Werror",str(path/"test.c"),"-o",str(path/"test")],check=True)
    output=subprocess.check_output([str(path/"test")],text=True).splitlines()
    assert len(output)==2 and all("fps=25.0 " in line for line in output), output
    assert all("render_us=10000 " in line and "prepare_us=2000 " in line and "spi_wait_us=0 " in line for line in output),output
    assert "forest_frames=0 forest_render_us=0 " in output[0],output
    assert "forest_frames=125 forest_render_us=10000 " in output[1],output
    print("PASS: unbiased FPS windows and separate forest timing")
