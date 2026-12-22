// Independent square-screen rendition of the HoloCubic Fireworks Clock effects.
#include "sdkconfig.h"
#if !defined(CONFIG_GVIEW_AI_PASSPORT)
#include "fireworks.h"
#include "winter.h"
#include "pageDraw.h"
#include "HOME/home.h"
#include "GVIEW/gview.h"
#include "NET/RTC_Internet.h"
#include "sound.h"
#include "esp_random.h"
#include "esp_timer.h"
#include <math.h>
#include <string.h>
#ifdef ESP_PLATFORM
#include "imu_rotation.h"
#endif

enum { WIDTH = WS_UI_WIDTH, SKY = 184, SHELLS = 6, RAYS = 48, ASCENT = 620 };
typedef enum {
    PEONY, WILLOW, SPINNER, CHRYSANTHEMUM, COMET, STROBE, MULTIBREAK,
    WATERFALL, RAPID, BROCADE, KINDS
} Pattern;
typedef struct {
    int64_t start;
    int x, y, from, radius;
    Pattern kind;
    unsigned color;
} Shell;
static Shell shells[SHELLS];
static float dx[RAYS], dy[RAYS];
static int64_t nextLaunch;
static unsigned serial, slot;
static int lastHour;
#ifdef ESP_PLATFORM
static unsigned lastShake;
#endif

// Bright core, colored trail, dark tip. RGB565 is swapped only at the pixel boundary.
static const uint16_t colors[][3] = {
    {0xfffb,0xfe24,0xa2a0}, {0xff7f,0xfb34,0x980a}, {0xcfff,0x36df,0x1954},
    {0xffff,0xbc7f,0x5011}, {0xeff5,0x37f4,0x0349}, {0xffda,0xfac3,0x8800}
};

static void pixel(int x, int y, uint16_t rgb){
    if((unsigned)x >= WIDTH || (unsigned)y >= 240) return;
    picCache[(y-rendSY)*rendW + WS_UI_LEFT+x-rendSX] = __builtin_bswap16(rgb);
}

static void spark(int x, int y, uint16_t color){
    if((unsigned)y < SKY) pixel(x,y,color);
}

static void launch(int64_t now, int x, int y){
    unsigned seed = esp_random();
    Shell *s = &shells[slot++ % SHELLS];
    s->start = now;
    s->kind = (Pattern)(serial++ % KINDS);
    s->color = seed % 6;
    if(s->kind == BROCADE || s->kind == WATERFALL) s->color = 0;
    s->x = x < 18 ? 18 : x > WIDTH-19 ? WIDTH-19 : x;
    s->y = y < 18 ? 18 : y > SKY-26 ? SKY-26 : y;
    s->from = WIDTH/2 + ((s->x-WIDTH/2)*3)/4 + (int)(seed%31)-15;
    int radius = 55 + (int)((seed>>8)%17);
    if(radius > s->x-3) radius = s->x-3;
    if(radius > WIDTH-4-s->x) radius = WIDTH-4-s->x;
    if(radius > s->y-3) radius = s->y-3;
    s->radius = radius;
}

static void salvo(int64_t now){
    for(int i=0;i<3;i++) launch(now+i*190, 53+i*67, i==1 ? 57 : 82);
    nextLaunch = now+1600;
}

static int64_t nowMs(void){ return esp_timer_get_time()/1000; }
void fireworksTouch(int x, int y){ launch(nowMs(),x,y); }
static void burst(void){ salvo(nowMs()); }

static void drawShell(const Shell *s, int64_t now){
    int64_t age = now-s->start;
    if(!s->radius || age<0 || age>=ASCENT+2000) return;
    const uint16_t *palette = colors[s->color];
    if(age<ASCENT){
        for(int i=16;i>=0;i--){
            float t = (age-i*4)/(float)ASCENT;
            if(t<0) continue;
            int x = s->from+(s->x-s->from)*t;
            if(s->kind==SPINNER) x += (int)(9*sinf(t*25.13f)*(1-t));
            int y = s->y+(SKY-1-s->y)*(1-t)*(1-0.55f*t);
            spark(x,y,palette[i>8 ? 2 : i>1 ? 1 : 0]);
            if(i==0) spark(x+1,y,0xffff);
        }
        return;
    }

    int ms = (int)age-ASCENT;
    if(ms<100){
        int size = 6-ms/17;
        for(int j=-size;j<=size;j++){
            spark(s->x+j,s->y,0xffff);
            spark(s->x,s->y+j,0xffff);
        }
    }
    // Evaluate short trails analytically. No per-particle allocation or frame history.
    int step = s->kind==COMET ? 6 : s->kind==WILLOW ? 2 : 1;
    for(int i=0;i<RAYS;i+=step){
        int group = i/16;
        int delay = s->kind==RAPID ? group*190 : s->kind==MULTIBREAK ? group*300 : 0;
        int life = 1080+(i*97)%420;
        if(s->kind==WILLOW || s->kind==BROCADE || s->kind==WATERFALL) life+=450;
        if(ms<delay || ms-delay>=life) continue;
        if(s->kind==STROBE && ms>180 && (ms/85+i*7)%4<2) continue;
        const uint16_t *c = (s->kind==RAPID || s->kind==MULTIBREAK)
            ? colors[(s->color+group)%6] : palette;
        int index = (s->kind==RAPID || s->kind==MULTIBREAK) ? (i*3)%RAYS : i;
        float vx = dx[index], vy = dy[index];
        float r = s->radius*(0.69f+0.01f*((i*23)%32));
        float gravity = 31;
        int cx=s->x, cy=s->y, tail=13;
        switch(s->kind){
            case WILLOW: gravity=92; tail=23; break;
            case WATERFALL: vx=(i-24)/24.f; vy=-0.45f-0.3f*dy[i]; gravity=129; tail=20; break;
            case CHRYSANTHEMUM: r=s->radius*(i%2 ? 0.64f : 1.f); tail=18; break;
            case COMET: tail=32; break;
            case BROCADE: gravity=62; tail=22; break;
            case RAPID: cx+=(group-1)*17; cy-=group*5; r*=0.62f; break;
            case MULTIBREAK:
                if(group){ cx+=(group==1 ? -1 : 1)*s->radius/2; cy+=10; r*=0.52f; }
                break;
            default: break;
        }
        float t=(ms-delay)/(float)life;
        for(int j=tail;j>=0;j--){
            float u=t-j*0.008f;
            if(u<0) continue;
            float travel=r*u*(2-u);
            int x=cx+(int)(vx*travel), y=cy+(int)(vy*travel+gravity*u*u);
            int shade = (j>tail*2/3 || t>0.91f) ? 2 : (j>1 || t>0.74f) ? 1 : 0;
            spark(x,y,c[shade]);
            if(!j && t<0.75f){
                spark(x+1,y,c[1]);
                spark(x,y+1,c[1]);
                if(i%3==0) spark(x+1,y+1,c[0]);
            }
        }
    }
}

// Five by seven bitmap numerals, drawn at two sizes for HH:MM and seconds.
static const uint8_t digits[10][7] = {
    {14,17,17,17,17,17,14},{4,12,4,4,4,4,14},{14,17,1,6,8,16,31},
    {30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
    {14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},
    {14,17,17,15,1,1,14}
};

static void digit(int n, int x, int y, int scale, uint16_t color){
    for(int row=0;row<7*scale;row++)
        for(int col=0;col<5*scale;col++)
            if(digits[n][row/scale] & (16>>(col/scale))) pixel(x+col,y+row,color);
}

static void drawTime(const struct tm *clock){
    int x=(WIDTH-174)/2;
    digit(clock->tm_hour/10,x,190,5,0xffff);
    digit(clock->tm_hour%10,x+31,190,5,0xffff);
    for(int i=0;i<25;i++){
        pixel(x+63+i%5,198+i/5,0x77df);
        pixel(x+63+i%5,212+i/5,0x77df);
    }
    digit(clock->tm_min/10,x+75,190,5,0xffff);
    digit(clock->tm_min%10,x+106,190,5,0xffff);
    digit(clock->tm_sec/10,x+141,204,3,0x77df);
    digit(clock->tm_sec%10,x+159,204,3,0x77df);
}

static void renderFireworks(void){
    int64_t now=nowMs();
    rendWin(0,0,winW,winH,0);
    if(aClockTimes) return; // Leave the alarm overlay unobstructed.
    struct tm clock=*tStruct;
    if(lastHour!=clock.tm_hour && !clock.tm_min) salvo(now);
    lastHour=clock.tm_hour;
#ifdef ESP_PLATFORM
    unsigned shake=imuShakeCount();
    if(shake!=lastShake){ lastShake=shake; salvo(now); }
#endif
    if(now>=nextLaunch){
        unsigned seed=esp_random();
        launch(now,56+seed%(WIDTH-112),63+(seed>>16)%34);
        nextLaunch=now+610+seed%190;
    }
    for(int i=0;i<SHELLS;i++) drawShell(&shells[i],now);
    drawTime(&clock);
}

static void launchLeft(void){ fireworksTouch(WIDTH/4,75); }
static void launchRight(void){ fireworksTouch(WIDTH*3/4,75); }

void fireworksInit(void){
    homeState=4;
    pageNow=PAGE_FIREWORKS;
    BGColor=0;
    resetPageView(renderFireworks);
    memset(shells,0,sizeof(shells));
    for(int i=0;i<RAYS;i++){
        float angle=6.2831853f*i/RAYS;
        dx[i]=cosf(angle);
        dy[i]=sinf(angle);
    }
    slot=serial=0;
    lastHour=tStruct->tm_hour;
#ifdef ESP_PLATFORM
    lastShake=imuShakeCount();
#endif
    int64_t now=nowMs();
    launch(now-ASCENT-240,WIDTH/2,78);
    nextLaunch=now+220;
    mainViewBindKeys(weatherInit,winterInit);
    mainViewBindShowKeys(launchLeft,launchRight,burst);
}
#endif
