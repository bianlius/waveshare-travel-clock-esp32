"""Compare forest run caching pixel-for-pixel with the existing rasterizer."""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
harness = r'''
#include <assert.h>
#include <stdio.h>
#include <time.h>
#include "gview.c"
#include "main/pic_data/home/senlinBTop.h"
static void discard_strip(uint16_t x,uint16_t y,uint16_t w,uint16_t h,const uint16_t *p){
    (void)x;(void)y;(void)w;(void)h;(void)p;
}
int main(int argc,char **argv){
    (void)argv;
    if(argc>1) gviewSetStripRenderer(16,discard_strip,NULL);
    viewInit(320,240,10,100,20,20,25);
    assert(gviewIsReady());
    DisplayObject *tree=newPic((uint8_t *)senlinBTop,0,0);
    addChild(1,tree);
    if(argc>1){
        gviewPrepareFast1BitSprite(tree);
        assert(!fast1_cache.source);
        puts("PASS: strip rendering does not allocate the full-frame forest cache");
        return 0;
    }
    // Reject overly fragmented assets rather than exceeding the cache budget.
    uint8_t *noise=calloc(9+256*256/8,1);
    assert(noise);
    noise[0]=1;noise[1]=1;noise[2]=1;noise[4]=1;noise[6]=noise[7]=127;
    memset(noise+9,0x55,256*256/8);
    DisplayObject *fragmented=newPic(noise,0,0);
    gviewPrepareFast1BitSprite(fragmented);
    assert(!fast1_cache.source);
    gviewPrepareFast1BitSprite(tree);
    assert(fast1_cache.source==tree->p && fast1_cache.rows[240]==1230);
    const Fast1Cache cached=fast1_cache;
    uint16_t *reference=malloc(320*240*2);
    assert(reference);
    const short xs[]={-400,-170,-1,0,39,80,200,319,340};
    const short ys[]={-240,-30,0,40,239,300};
    const uint16_t colors[]={0,0x1234,0xffff};
    DisplayObject *mask=newRect(0,170,110,70,45);
    unsigned comparisons=0;
    for(unsigned window=0;window<2;++window)
    for(unsigned m=0;m<3;++m)
    for(unsigned x=0;x<sizeof(xs)/sizeof(*xs);++x)
    for(unsigned y=0;y<sizeof(ys)/sizeof(*ys);++y)
    for(unsigned c=0;c<sizeof(colors)/sizeof(*colors);++c)
    for(unsigned mode=0;mode<3;++mode){
        tree->x=xs[x];tree->y=ys[y];tree->color=colors[c];
        tree->alpha=mode==1 ? 7 : 15;tree->dir=mode==2 ? 1 : 0;
        stage.movieclipArr[1].Mask=m ? mask : NULL;
        stage.movieclipArr[1].MaskFollow=m==2;
        stage.movieclipArr[1].x=m==2 ? -11 : 0;
        stage.movieclipArr[1].y=m==2 ? 7 : 0;
        fast1_cache=(Fast1Cache){0};
        rendWin(window ? 40 : 0,0,window ? 280 : 320,240,0xa69c);
        size_t bytes=(size_t)rendW*rendH*2;
        memcpy(reference,picCache,bytes);
        fast1_cache=cached;
        rendWin(window ? 40 : 0,0,window ? 280 : 320,240,0xa69c);
        assert(memcmp(reference,picCache,bytes)==0);
        ++comparisons;
    }
    // A changed frame offset/geometry must not reuse incompatible cached data.
    tree->x=tree->y=0;tree->alpha=15;tree->dir=0;
    ++tree->frameOffset;assert(!render_fast1_image(tree,0,0,1));--tree->frameOffset;
    --tree->width;assert(!render_fast1_image(tree,0,0,1));++tree->width;
    // Timings are host-only; they are not ESP32 frame-rate measurements.
    stage.movieclipArr[1].Mask=NULL;stage.movieclipArr[1].x=stage.movieclipArr[1].y=0;
    double times[2];
    for(unsigned mode=0;mode<2;++mode){
        fast1_cache=mode ? cached : (Fast1Cache){0};
        clock_t start=clock();
        for(unsigned n=0;n<2000;++n) rendWin(40,0,280,240,0xa69c);
        times[mode]=(double)(clock()-start)/CLOCKS_PER_SEC;
    }
    printf("PASS: %u pixel-identical forest cases; 5884-byte shared cache; host baseline=%.4fs cached=%.4fs\n",
           comparisons,times[0],times[1]);
    free(reference);free(noise);
}
'''
with tempfile.TemporaryDirectory(prefix="travel-forest-cache-") as directory:
    path = Path(directory)
    (path / "sdkconfig.h").write_text("")
    (path / "gview.c").write_bytes((ROOT / "components/GVIEW/gview.c").read_bytes().replace(
        b'#define FAST_CODE __attribute__((section(".iram1")))', b'#define FAST_CODE'))
    (path / "test.c").write_text(harness)
    subprocess.run([
        "cc", "-std=gnu11", "-O2", "-g", "-funsigned-char",
        "-Wno-invalid-source-encoding", "-Wno-incompatible-pointer-types",
        "-Wno-pointer-sign", "-Wno-pointer-to-int-cast", "-Wno-int-to-pointer-cast",
        "-Wno-format-security", "-Wno-parentheses-equality", "-Wno-constant-conversion",
        "-Wno-nonportable-include-path", "-Wno-deprecated-declarations", "-fsanitize=address,undefined",
        "-I", str(path), "-I", str(ROOT), "-I", str(ROOT / "components/GVIEW"),
        str(path / "test.c"), "-lm", "-o", str(path / "test")], check=True)
    subprocess.run([str(path / "test")], check=True)
    subprocess.run([str(path / "test"), "strip"], check=True)
