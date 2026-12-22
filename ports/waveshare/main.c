#ifdef GVIEW_UI_AUDIT
void uiAuditBeforeFrame(void);
void uiAuditAfterFrame(void);
#endif


#include "esp_sleep.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <inttypes.h>
#include "sdkconfig.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "esp_task_wdt.h"
#include "esp_chip_info.h"
#include "esp_flash.h"
#include "driver/spi_master.h"

#include "LCD/backLight.h"
#include "LCD/lcd_init.h"
#include "GVIEW/gview.h"

#include "NET/connect.h"
#include "NET/RTC_Internet.h"

#include "config.h"
#include "rom.h"
#include "app_runtime.h"
#include "adc.h"
#include "imu_rotation.h"
#include "sound.h"
#include "freertos/queue.h"
#include "esp_timer.h"           // 主要头文件
#include "soc/rtc.h"            // RTC相关
#include "driver/rtc_cntl.h"    // RTC控制
#include "PAGE/HOME/home.h"
#include "PAGE/pageDraw.h"    // RTC控制


u8 randHd;
// spi_device_handle_t spi;
u8 FrameRateHd;//帧率限制

void lcd_spi_pre_transfer_callback(spi_transaction_t *t)
{
    //printf("spi complete\n");
}


void gpioInit(void){
    gpio_reset_pin(20);
    gpio_pullup_en(20);
    gpio_set_direction(20, GPIO_MODE_INPUT);
    gpio_reset_pin(21);
    gpio_pullup_en(21);
    gpio_set_direction(21, GPIO_MODE_INPUT);
}


//1S / 次
// u32 localeTime = 0;
void OneSecFunction(void *arg){
    while(1){
        localeTime ++;
        //天气及时钟逻辑
        update_rtc_Txt();
        backLightScheduleTick();
        //闹钟逻辑
        checkAlarmClock();
        // printf("Sec:%d,F,%d\n",tStruct->tm_sec,(int)FrameRateTemp);//打印帧率
        FrameRateTemp = 0;
        vTaskDelay(1000 / portTICK_PERIOD_MS);

        //----------打印相关-----------
        static uint8_t diagnosticsSeconds;
        if(++diagnosticsSeconds >= 60){
            diagnosticsSeconds = 0;
            printf("free_RAM:%d,Frame:%d\n",(int)esp_get_free_heap_size(),(int)FrameRateTemp);
            printf("K:%d  V:%d\n",KeyBtn_Val,(int)VoltageVal);
        }
    }
}

TaskHandle_t spiTaskHandle = NULL;
static SemaphoreHandle_t lcd_buffer_available;
// Published before giving lcd_buffer_available; read only while holding it.
static uint32_t lcd_last_send_us;

static void waitForFrameDeadline(TickType_t *next, TickType_t period){
    if((TickType_t)(xTaskGetTickCount() - *next) >= period){
        // Drop expired deadlines instead of rendering a burst of stale frames.
        vTaskDelay(1);
        *next = xTaskGetTickCount();
    }else{
        vTaskDelayUntil(next, period);
    }
}

typedef struct {
    int64_t started;
    uint64_t render, prepare, wait, send, forest_render;
    uint32_t frames, forest_frames, max_render, late;
} FrameTiming;

static void recordFrameTiming(FrameTiming *timing, int64_t started, int64_t rendered,
                              int64_t acquired, int64_t prepared, uint8_t forest,
                              uint32_t send_us, uint8_t late){
    uint32_t render_us = rendered - started;
    // Measure completed-frame intervals, excluding the startup partial interval.
    if(!timing->started){ timing->started = prepared; return; }
    ++timing->frames;
    timing->render += render_us;
    timing->prepare += prepared - acquired;
    timing->wait += acquired - rendered;
    timing->send += send_us;
    timing->late += late;
    if(render_us > timing->max_render) timing->max_render = render_us;
    if(forest){ ++timing->forest_frames; timing->forest_render += render_us; }
    uint64_t elapsed = prepared - timing->started;
    if(elapsed < 5000000) return;
    uint32_t rate = (uint64_t)timing->frames * 10000000 / elapsed;
    printf("[travel_perf] page=%u fps=%lu.%lu render_us=%lu max_render_us=%lu "
           "prepare_us=%lu spi_wait_us=%lu send_us=%lu forest_frames=%lu "
           "forest_render_us=%lu late_frames=%lu\n", pageNow,
           (unsigned long)(rate / 10), (unsigned long)(rate % 10),
           (unsigned long)(timing->render / timing->frames),
           (unsigned long)timing->max_render,
           (unsigned long)(timing->prepare / timing->frames),
           (unsigned long)(timing->wait / timing->frames),
           (unsigned long)(timing->send / timing->frames),
           (unsigned long)timing->forest_frames,
           (unsigned long)(timing->forest_frames ? timing->forest_render / timing->forest_frames : 0),
           (unsigned long)timing->late);
    *timing = (FrameTiming){.started = prepared};
}

void rendLcd(void *arg){
    const TickType_t period = pdMS_TO_TICKS(1000 / fps);
    TickType_t next = xTaskGetTickCount();
    FrameTiming timing = {0};
    while(1){
        int64_t started = esp_timer_get_time();
#ifdef GVIEW_UI_AUDIT
        uiAuditBeforeFrame();
#else
        keyCheckC();
#endif
        uint8_t forest = homeForestVisible();
        update();
        imuChristmasSetActive(pageNow == PAGE_CHRISTMAS);
        wifiProcessSavedConnection();
        drawPageReturnHint();
        int64_t rendered = esp_timer_get_time();
        // Rendering uses picCache while SPI owns its separate prepared image.
        // Only replace that image after the LCD task has finished reading it.
        if(xSemaphoreTake(lcd_buffer_available, portMAX_DELAY) != pdTRUE) abort();
        int64_t acquired = esp_timer_get_time();
        uint32_t send_us = lcd_last_send_us;
        LCD_SetSkipUnchanged(pageNow != PAGE_HOME && pageNow != PAGE_GARDEN &&
                             pageNow != PAGE_SHOP && pageNow != PAGE_GARDENSHOP);
        LCD_PrepareFrame(rendSX, rendSY, rendEX, rendEY);
#ifdef GVIEW_UI_AUDIT
        uiAuditAfterFrame();
#endif
        int64_t prepared = esp_timer_get_time();
        xTaskNotifyGive(spiTaskHandle);
        FrameRateTemp ++;
        recordFrameTiming(&timing, started, rendered, acquired, prepared, forest,
                          send_us, (TickType_t)(xTaskGetTickCount() - next) > period);
        waitForFrameDeadline(&next, period);
    }
}

#include "esp_log.h"
void SceneTask(void *arg){
    while(1){
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        int64_t started = esp_timer_get_time();
        LCD_SendPrepared();
        lcd_last_send_us = esp_timer_get_time() - started;
        xSemaphoreGive(lcd_buffer_available);
    }
}

void app_main(void)
{
    // 将所有组件的日志级别设置为“无”，关闭所有日志
    // close(STDOUT_FILENO);
    printf("version 2.1\n");

    // 1. 配置慢速时钟源
    //rtc_clk_slow_freq_set(RTC_SLOW_FREQ_RTC);       // 内部RTC
    // 2. 启用时钟校准（如果使用内部RC）
    //rtc_clk_cal(RTC_CAL_32K_XTAL, 100);  // 校准周期


    //DelayMs(10);
    update_rtc_Txt();


    romInit();
    appRuntimeRememberSavedBalance();
    //DelayMs(10);
    //LCD初始化
    LCD_Init();
    LCD_SetPrismMode(dataSaveInfo.prismMode == PRISM_MODE_ON);
    //DelayMs(10);
    viewInit(320,240,10,1200,50,40,25);
    gviewSetNativeTextHooks(LCD_NativeTextBegin,LCD_NativeTextDraw);
    // Every page now draws images in the 1:1 framebuffer; no icon overlay is needed.
    gviewSetNativeIconHooks(NULL,NULL);

    rtcInit();
    lcd_buffer_available = xSemaphoreCreateBinary();
    if(!lcd_buffer_available) abort();
    if(xTaskCreate(SceneTask,"SPCT",4096,NULL,5,&spiTaskHandle) != pdPASS) abort();
    renderHomeInit();
    // renderWifihomeInit();
    rendWin(0,0,winW,winH,BGColor);
    LCD_PrepareFrame(rendSX, rendSY, rendEX, rendEY);
    xTaskNotifyGive(spiTaskHandle);
    //-----背光pwm控制------
    backLightInit();
    // setBackLightVal(dataSaveInfo.brightnessNum);
    resetBackLightVal();

    //----------------------
    // gpioInit();
    adcInit();
#ifndef GVIEW_UI_AUDIT
    imuRotationSetEnabled(dataSaveInfo.autoRotationEnabled != 0);
    imuRotationStart(waveshare_i2c_bus());
#endif
    soundInit();

     //-----任务-----
    xTaskCreate(adc_task,"ADCT",4096,NULL,5,NULL);
    xTaskCreate(soundTask,"SDCT",4096,NULL,5,NULL);
    // xTaskCreate(GXTHC3Task,"GXCT",2048,NULL,5,NULL);//温湿度
    xTaskCreate(OneSecFunction,"OSCT",8192,NULL,5,NULL);

    wifi_Init();
    if(xTaskCreate(rendLcd,"REDT",4096,NULL,6,NULL) != pdPASS) abort();

    // The render task owns its absolute frame clock; app_main can return.
}
