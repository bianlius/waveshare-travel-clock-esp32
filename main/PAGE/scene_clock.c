#include "sdkconfig.h"
#if !defined(CONFIG_GVIEW_AI_PASSPORT)
#include "scene_clock.h"
#include "pageDraw.h"
#include "GVIEW/gview.h"

static void pixel(int x, int y, uint16_t color){
    if((unsigned)x >= WS_UI_WIDTH || (unsigned)y >= 240) return;
    picCache[(y-rendSY)*rendW + WS_UI_LEFT+x-rendSX] = __builtin_bswap16(color);
}

// Shared five by seven numerals: large HH:MM and smaller cyan seconds.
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

void sceneClockDraw(const struct tm *clock){
    int x=(WS_UI_WIDTH-174)/2;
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
#endif
