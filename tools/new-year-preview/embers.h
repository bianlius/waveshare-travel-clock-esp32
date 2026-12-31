// Quadratic paths in 50px squares
typedef struct {int g,x,y,u,v,a,b;} Stroke;
static const Stroke strokes[]={
{0,10,1,14,3,15,6},{0,2,12,14,10,24,8},{0,6,15,9,17,9,20},{0,19,12,18,16,14,21},
{0,0,24,10,22,23,20},{0,3,31,13,29,22,27},{0,13,24,13,37,11,46},{0,11,46,9,45,6,42},
{0,7,34,4,39,0,41},{0,17,33,20,34,22,37},{0,45,2,40,6,29,10},{0,29,10,31,33,19,45},
{0,29,21,39,18,49,17},{0,40,20,39,39,39,49},
{1,15,0,12,10,2,19},{1,12,10,25,9,43,6},{1,9,22,23,19,40,18},{1,12,23,11,27,10,33},
{1,0,35,24,31,49,30},{1,28,10,26,29,26,50},
{2,4,16,4,22,0,26},{2,12,1,10,22,9,48},{2,15,13,18,15,19,18},
{2,21,14,32,12,41,11},{2,41,11,41,17,39,25},{2,17,28,34,25,49,24},
{2,31,1,33,36,15,47},{2,31,27,40,41,50,45},
{3,40,1,31,6,11,9},{3,11,9,9,20,6,25},{3,6,25,26,22,46,20},
{3,27,12,27,40,24,47},{3,24,47,20,46,16,42},{3,14,30,9,37,1,41},{3,35,29,42,32,48,39}
};
static unsigned mix(unsigned x){ x^=x>>16;x*=0x7feb352d;x^=x>>15;x*=0x846ca68b;return x^(x>>16); }
static float heat[184][240];
static void light(int x,int y,float v){
    if((unsigned)x<240 && (unsigned)y<184 && v>0)heat[y][x]+=v;
}
static void brush(int age){
    if(age<0 || age>6200)return;
    memset(heat,0,sizeof heat);
    for(int i=0;i<sizeof strokes/sizeof *strokes;i++){
        Stroke s=strokes[i]; int g=s.g, ms=age-100*g;
        if(ms<0)continue;
        int cx=36+g*56, cy=(int[]){89,82,83,88}[g];
        int n=hypotf(s.a-s.x,s.b-s.y)*.69f+1;
        for(int k=0;k<n;k++){
            unsigned h=mix(i*83+k+41);
            float t=(k+(h%100)/100.f)/n,r=1-t;
            float x=r*r*s.x+2*r*t*s.u+t*t*s.a-25;
            float y=r*r*s.y+2*r*t*s.v+t*t*s.b-25;
            float ax=x-.089f*y+((int)((h>>8)%101)-50)*.016f;
            float ay=y+x*(float[]){-.07f,-.045f,.045f,.095f}[g]+((int)((h>>16)%101)-50)*.018f;
            unsigned z=mix(h+425);
            float sec=.001f*ms;
            // Expanding burst and slow drift of burning points with quadratic time under gravity.
            float tau=.18f+.0006f*(h%135);
            float expansion=1-expf(-sec/tau);
            float airTime=(1-expf(-.58f*sec))/.58f;
            float rise=-(9.5f+.012f*(z%180))*airTime;
            float sway=3.3f*sec-3.3f*airTime;
            float posx=cx-4+ax*expansion+sway+.018f*((int)((z>>9)%100)-50)*airTime;
            float posy=cy-10+ay*expansion+rise+(12.4f+.017f*((z>>17)%100))*(sec-airTime);
            float phase=h%97+.004f*ms;
            float life=2.95f+.001f*(mix(i+777)%480)+.001f*(mix(h+13)%1060);
            float hot=fminf(1,fmaxf(0,(life-sec)/.85f));
            float strength=hot*hot*(.92f+.31f*sinf(phase*2.9f)+.19f*cosf(phase*5.f));
            int px=lroundf(posx),py=lroundf(posy);
            if(strength>.003f)
            for(int b=-5;b<=5;b++)for(int j=-5;j<=5;j++){
                float xx=px+j-posx,yy=py+b-posy,d=xx*xx+yy*yy;
                light(px+j,py+b,strength*(1.9f/(1+4*d*d)+.099f/(1+d*.24f)));
            }
            // Each ember continues from its emission point even after the parent burns out.
            for(int e=0;e<4;e++){
                unsigned q=mix(h+e*7471);
                float born=e==3 ? life-.62f-.0004f*(q%920) : .42f+e*.77f+.00073f*(q%1000);
                float u=sec-born;
                float duration=.56f+.001f*((q>>12)%740)+(e==3?(q%5==0?.61f:.39f):0);
                if(u<0 || u>=duration || (e!=3 && q%3==1))continue;
                float A=(1-expf(-.58f*born))/.58f;
                float E=expf(-born/tau);
                float sx=cx-4+ax*(1-E)+3.3f*(born-A)+.018f*((int)((z>>9)%100)-50)*A;
                float sy=cy-10+ay*(1-E)-(9.5f+.012f*(z%180))*A+(12.4f+.017f*((z>>17)%100))*(born-A);
                float vx=ax*E/tau+3.3f*.58f*A+((int)((q>>3)%61)-30)*.71f;
                float vy=ay*E/tau+13.2f*.58f*A-10.5f*(1-.58f*A)+((int)((q>>20)%53)-31)*.7f;
                float drag=1.1f+.0013f*(mix(q)%1000);
                float heatLeft=(1-u/duration);
                float intensity=heatLeft*(.28f+.72f*heatLeft)*(e==3?(q%5==0?3.7f:1.6f):.96f)*(.86f+.14f*sinf(u*19+q%33));
                for(int j=0;j<10;j++){
                    float w=u-j*.009f;
                    if(w<0)break;
                    float D=(1-expf(-drag*w))/drag;
                    float X=sx+vx*D+5*(w-D), Y=sy+vy*D+112*(w-D)/drag;
                    int ix=floorf(X),iy=floorf(Y);
                    float fx=X-ix,fy=Y-iy, b=intensity*(j==0?.97f:.40f-.04f*j);
                    light(ix,iy,b*(1-fx)*(1-fy));light(ix+1,iy,b*fx*(1-fy));
                    light(ix,iy+1,b*(1-fx)*fy);light(ix+1,iy+1,b*fx*fy);
                }
            }
            if(strength>1.29f && h%6==0 && ms>360)
                for(int j=-4;j<=4;j++){light(px+j,py,.85f/(1+abs(j)));light(px,py+j,.8f/(1+abs(j)));}
        }
    }
    for(int y=0;y<184;y++)for(int x=0;x<240;x++){
        float v=heat[y][x];
        if(v<.013f)continue;
        int rr=fminf(31,v*64),gg=fminf(63,v*51),bb=fminf(31,v*v*9);
        uint16_t col=rr*2048+gg*32+bb;
        if(col>__builtin_bswap16(picCache[y*240+x]))spark(x,y,col);
    }
}
