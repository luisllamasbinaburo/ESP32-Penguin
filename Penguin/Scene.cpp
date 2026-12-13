// SPDX-License-Identifier: Apache-2.0
#include "Scene.h"
#include <algorithm>
#include <cmath>
#include <new>

namespace demo {
namespace {
constexpr float tau=6.283185307f;
int sat(int n) { return std::max(0,std::min(255,n)); }
uint16_t rgb(int r,int g,int b) {
    return uint16_t((sat(r)>>3)<<11 | (sat(g)>>2)<<5 | (sat(b)>>3));
}
uint16_t blend(uint16_t a,uint16_t b,int t) {
    t=sat(t);
    int s=256-t;
    return uint16_t((((a&0xf800)*s+(b&0xf800)*t)>>8 & 0xf800) |
                    (((a&31)*s+(b&31)*t)>>8 & 31) |
                    (((a&0x07e0)*s+(b&0x07e0)*t)>>8 & 0x07e0));
}
const uint16_t ink=rgb(12,7,26),gold=rgb(255,188,55);
const uint16_t red=rgb(227,35,69),wine=rgb(147,19,58),ice=rgb(166,213,248),white=0xffff;
}
bool Scene::begin(int w,int h) {
    if (w<160 || w>480 || h<90 || h>270) return false;
    pixels_.reset(new(std::nothrow) uint16_t[W*H]);
    if (!pixels_) return false;
    w_=w; h_=h; carry_=tick_=0; gx_=gy_=0; paused_=false; theme_=burst_=0;
    draw();
    return true;
}
void Scene::tilt(float x,float y) {
    if (paused_) return;
    gx_=std::max(-1.f,std::min(1.f,x*config::TiltGain));
    gy_=std::max(-1.f,std::min(1.f,y*config::TiltGain));
}
void Scene::action() { if (!paused_) burst_=112; }
void Scene::update(uint32_t dt) {
    if (!paused_) {
        // A full cycle clears any manual burst.
        if (dt>=8000) burst_=0;
        carry_+=dt%8000;
        while (carry_>=25) {
            carry_-=25;
            tick_=(tick_+1)%320;
            if (burst_) --burst_;
        }
    }
    if (pixels_) draw();
}
void Scene::composeRows(int y,int count,uint16_t* out,bool swap) const {
    if (!out || !pixels_ || y<0 || y>=h_ || count<1 || count>h_-y) return;
    for (int j=y;j<y+count;j++) {
        const auto* row=pixels_.get()+(j*H/h_)*W;
        for (int i=0;i<w_;i++) {
            uint16_t c=row[i*W/w_];
            *out++=swap?uint16_t((c<<8)|(c>>8)):c;
        }
    }
}
void Scene::dot(int x,int y,uint16_t c) {
    if (unsigned(x)<W && unsigned(y)<H) pixels_[y*W+x]=c;
}
void Scene::box(int x,int y,int w,int h,uint16_t c) {
    int a=std::max(0,x),b=std::min(W+0,x+w);
    if (a>=b) return;
    for (int j=std::max(0,y);j<std::min(H+0,y+h);j++)
        std::fill(pixels_.get()+j*W+a,pixels_.get()+j*W+b,c);
}
void Scene::line(int x,int y,int u,int v,uint16_t c,int width) {
    int n=std::max(1,std::max(std::abs(x-u),std::abs(y-v)));
    for (int i=0;i<=n;i++) box(x+(u-x)*i/n-width/2,y+(v-y)*i/n-width/2,width,width,c);
}
void Scene::oval(int x,int y,int rx,int ry,uint16_t c) {
    for (int j=-ry;j<=ry;j++) {
        int r=int(rx*std::sqrt(1.f-float(j*j)/(ry*ry))+.4f);
        box(x-r,y+j,2*r+1,1,c);
    }
}

void Scene::landscape(float p) {
    const uint16_t skies[]={rgb(57,128,204),rgb(119,87,188),rgb(28,138,169)};
    const uint16_t horizon[]={rgb(255,209,187),rgb(255,167,182),rgb(175,241,222)};
    for (int j=0;j<90;j++) box(0,j,W,1,blend(skies[theme_],horizon[theme_],j*3));
    oval(186,27,19,19,rgb(255,216,153));
    oval(186,27,16,16,rgb(255,244,197));
    for (int i=0;i<5;i++) {
        int x=(int(tick_)+i*69)%320-40,y=12+i*13%27;
        for (int d=-1;d<=1;d++) oval(x+13*d,y,14,d?4:8,blend(white,horizon[theme_],52));
    }
    for (int i=0;i<7;i++) {
        int x=i*43-5,h=28+(i*19)%34;
        for (int j=0;j<h;j++) {
            int w=j*5/6;
            uint16_t c=blend(skies[theme_],ice,86+i%3*43);
            box(x-w,84-h+j,w+1,1,j<12?white:blend(c,white,90));
            box(x+1,84-h+j,w,1,j<9?ice:c);
        }
    }
    oval(17,92,145,20,white); oval(222,94,126,21,white);
    for (int i=0;i<13;i++) {
        int x=(i*67)%241,h=13+i*11%22;
        for (int j=0;j<h;j++) {
            int w=1+j/6+j%8/3;
            box(x-w,87-h+j,2*w+1,1,j%8<2?white:rgb(36,94,133));
        }
    }
    box(0,86,W,6,white);
    for (int j=92;j<H;j++) box(0,j,W,1,blend(rgb(81,172,215),rgb(199,244,255),5*(j-92)));
    for (int j=0;j<43;j++) {
        int x=(j*83)%240,y=94+(j*13)%41;
        box(x,y,6+j%17,1,blend(ice,white,106+int(97*std::sin(p*3+j))));
    }
    oval(9,137,45,17,white); oval(227,136,59,12,white);
}
void Scene::skater(float p) {
    const float t=tick_*.025f;
    auto ease=[](float v) { v=std::max(0.f,std::min(1.f,v)); return v*v*(3-2*v); };
    // Push off, lose traction, land on the back, rock up and skate home.
    float travel=ease((t-.45f)/3.6f)-ease((t-5.4f)/2.6f);
    float fall=ease((t-2.25f)/.68f),rise=ease((t-4.1f)/.8f);
    float down=fall-rise;
    float angle=.16f*std::sin(5*p)*(1-down)-1.48f*down+
                .12f*down*std::sin(p*15)+.25f*std::sin(rise*tau);
    float c=std::cos(angle),s=std::sin(angle);
    int x=52+int(119*travel),ground=109;
    float bounce=t>2.93f && t<3.36f?5*std::sin((t-2.93f)*tau/.86f):0;
    int y=ground-36+int(12*down-bounce-2*std::abs(std::sin(p*5))*(1-down));
    oval(x,ground+1,26+int(11*down),5,rgb(81,154,201));
    const uint16_t navy=rgb(21,34,73),blue=rgb(35,58,98),rose=rgb(255,149,150);
    // Rotate each local ellipse around the torso, including its axes.
    auto part=[&](int u,int v,int rx,int ry,uint16_t color) {
        float a=x+c*u-s*v,b=y+s*u+c*v;
        int w=int(std::abs(c)*rx+std::abs(s)*ry)+1;
        int h=int(std::abs(s)*rx+std::abs(c)*ry)+1;
        for (int j=-h;j<=h;j++) for (int i=-w;i<=w;i++) {
            float dx=c*i+s*j,dy=c*j-s*i;
            if (dx*dx*ry*ry+dy*dy*rx*rx<=rx*rx*ry*ry)
                dot(int(a+.5f)+i,int(b+.5f)+j,color);
        }
    };
    for (int side:{-1,1}) {
        int kick=int((4+3*down)*std::sin(p*(down>.1f?14:5)))*side;
        part(11*side,31+kick,10,5,rgb(255,134,41));
        part(11*side,30+kick,9,4,gold);
        int flap=int((4+8*down)*std::cos(p*12))*side;
        int reach=side<0?23-int(10*down):23;
        part(side*reach,8+flap,10,6,navy);
        part(side*(reach+5),9+flap,5,4,blue);
    }
    part(0,9,22,25,navy); part(0,11,17,21,white);
    part(0,-12,24,22,navy);
    for (int side:{-1,1}) part(8*side,-9,12,14,white);
    part(0,-4,18,10,white);
    int look=t>5 && t<7.75f?-2:2;
    for (int side:{-1,1}) {
        int eye=side*10+look;
        if ((t>2.6f && t<3.68f) || tick_%155<5) {
            for (int j=-4;j<=4;j++) part(eye+j,-11+j*j/6,1,1,ink);
        } else {
            part(eye,-10,3,4,ink); part(eye-1,-12,1,1,white);
        }
        part(15*side,-4,4,2,rose);
    }
    part(look,-5,5,3,rgb(249,125,32)); part(look,-6,5,2,gold);
    part(0,5,21,5,wine); part(0,4,21,4,red);
    for (int j=-15;j<=15;j+=8) part(j,4,2,4,gold);
    for (int j=0;j<=16;j++) part(-11-j/3,6+j,4,2,j%8<5?red:wine);
    part(0,-29,18,10,red);
    for (int j=-12;j<=12;j+=6) part(j,-30,1,2,white);
    part(0,-24,21,4,ice); part(0,-25,21,3,white);
    part(-3,-40,6,6,white);
    if (t>2.84f && t<4.3f) {
        float age=t-2.84f;
        for (int i=0;i<3;i++) {
            int u=x-17+int(22*std::sin(age*5+i*tau/3));
            int v=y-35+int(4*std::cos(age*5+i*tau/3));
            line(u-3,v,u+3,v,gold,2); line(u,v-3,u,v+3,gold,2); dot(u,v,white);
        }
        if (age<.7f) for (int i=-8;i<=8;i++)
            oval(x+int(i*(3+5*age)),ground-int((34+i*i%31)*age-81*age*age),2,2,white);
    }
}
void Scene::draw() {
    float p=tau*tick_/320;
    landscape(p);
    skater(p);
    for (int i=0;i<(burst_?169:44);i++) {
        float a=std::fmod(i*.618f+tick_*(1+i%3)/320.f,1.f);
        int x=(i*73+int(7*std::sin(p+i)+gx_*60*a)+W)%W;
        int y=int(a*136+gy_*5*std::sin(p+i));
        if (burst_ && i>44) x=(x+burst_*2)%W;
        if (i%7==0) oval(x,y,1,1,white);
        else dot(x,y,white);
    }
}
}
