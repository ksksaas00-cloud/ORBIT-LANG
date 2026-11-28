#include "og/og.hpp"
#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <string>

namespace {
struct State {
    SDL_Window* window{};
    SDL_Renderer* renderer{};
    bool open{};
    bool sdlInitialized{};
    std::string error;
    std::uint64_t start{};
} g;

void color(int r, int green, int b, int a = 255) {
    if (!g.renderer) return;
    SDL_SetRenderDrawBlendMode(g.renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(g.renderer,
        static_cast<Uint8>(std::clamp(r, 0, 255)),
        static_cast<Uint8>(std::clamp(green, 0, 255)),
        static_cast<Uint8>(std::clamp(b, 0, 255)),
        static_cast<Uint8>(std::clamp(a, 0, 255)));
}

// Compact 5x7 glyphs centered in an 8x8 cell. Lowercase is rendered uppercase.
std::array<std::uint8_t, 7> glyph(char ch) {
    if (ch >= 'a' && ch <= 'z') ch = static_cast<char>(ch - 'a' + 'A');
    switch (ch) {
    case 'A': return {14,17,17,31,17,17,17}; case 'B': return {30,17,17,30,17,17,30};
    case 'C': return {14,17,16,16,16,17,14}; case 'D': return {30,17,17,17,17,17,30};
    case 'E': return {31,16,16,30,16,16,31}; case 'F': return {31,16,16,30,16,16,16};
    case 'G': return {14,17,16,23,17,17,15}; case 'H': return {17,17,17,31,17,17,17};
    case 'I': return {14,4,4,4,4,4,14}; case 'J': return {7,2,2,2,18,18,12};
    case 'K': return {17,18,20,24,20,18,17}; case 'L': return {16,16,16,16,16,16,31};
    case 'M': return {17,27,21,21,17,17,17}; case 'N': return {17,25,21,19,17,17,17};
    case 'O': return {14,17,17,17,17,17,14}; case 'P': return {30,17,17,30,16,16,16};
    case 'Q': return {14,17,17,17,21,18,13}; case 'R': return {30,17,17,30,20,18,17};
    case 'S': return {15,16,16,14,1,1,30}; case 'T': return {31,4,4,4,4,4,4};
    case 'U': return {17,17,17,17,17,17,14}; case 'V': return {17,17,17,17,17,10,4};
    case 'W': return {17,17,17,21,21,21,10}; case 'X': return {17,17,10,4,10,17,17};
    case 'Y': return {17,17,10,4,4,4,4}; case 'Z': return {31,1,2,4,8,16,31};
    case '0': return {14,17,19,21,25,17,14}; case '1': return {4,12,4,4,4,4,14};
    case '2': return {14,17,1,2,4,8,31}; case '3': return {30,1,1,14,1,1,30};
    case '4': return {2,6,10,18,31,2,2}; case '5': return {31,16,16,30,1,1,30};
    case '6': return {14,16,16,30,17,17,14}; case '7': return {31,1,2,4,8,8,8};
    case '8': return {14,17,17,14,17,17,14}; case '9': return {14,17,17,15,1,1,14};
    case ':': return {0,4,4,0,4,4,0}; case '.': return {0,0,0,0,0,12,12};
    case '-': return {0,0,0,31,0,0,0}; case '_': return {0,0,0,0,0,0,31};
    case '/': return {1,2,2,4,8,8,16}; case '!': return {4,4,4,4,4,0,4};
    case '?': return {14,17,1,2,4,0,4}; case ' ': return {0,0,0,0,0,0,0};
    default: return {31,17,21,21,21,17,31};
    }
}
void drawLine(int x1, int y1, int x2, int y2) {
    if (!g.renderer) return;
    SDL_RenderLine(g.renderer, static_cast<float>(x1), static_cast<float>(y1),
                   static_cast<float>(x2), static_cast<float>(y2));
}
}

namespace og {
bool init(const char* title, int w, int h) {
    shutdown();
    if (w <= 0 || h <= 0 || w > 16384 || h > 16384) { g.error = "window dimensions must be 1..16384"; return false; }
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) { g.error = std::string("SDL init failed: ") + SDL_GetError(); return false; }
    g.sdlInitialized = true;
    g.window = SDL_CreateWindow(title ? title : "ORBIT GRAPHICS", w, h, SDL_WINDOW_RESIZABLE);
    if (!g.window) { g.error = std::string("window creation failed: ") + SDL_GetError(); SDL_QuitSubSystem(SDL_INIT_VIDEO); g.sdlInitialized=false; return false; }
    g.renderer = SDL_CreateRenderer(g.window, nullptr);
    if (!g.renderer) { g.error = std::string("renderer creation failed: ") + SDL_GetError(); SDL_DestroyWindow(g.window); g.window=nullptr; SDL_QuitSubSystem(SDL_INIT_VIDEO); g.sdlInitialized=false; return false; }
    g.open = true; g.start = SDL_GetTicks(); g.error.clear(); return true;
}
void shutdown() { if (g.renderer) SDL_DestroyRenderer(g.renderer); if (g.window) SDL_DestroyWindow(g.window); g.renderer=nullptr; g.window=nullptr; g.open=false; if (g.sdlInitialized) { SDL_QuitSubSystem(SDL_INIT_VIDEO); g.sdlInitialized=false; } }
bool is_open() { return g.open; }
bool poll() { if (!g.window) return false; SDL_Event e; while (SDL_PollEvent(&e)) { if (e.type==SDL_EVENT_QUIT || (e.type==SDL_EVENT_WINDOW_CLOSE_REQUESTED && e.window.windowID==SDL_GetWindowID(g.window))) g.open=false; } return g.open; }
void present() { if (g.renderer) SDL_RenderPresent(g.renderer); }
void delay(std::uint32_t ms) { SDL_Delay(ms); }
int width() { int w=0,h=0; if(g.window) SDL_GetWindowSize(g.window,&w,&h); return w; }
int height() { int w=0,h=0; if(g.window) SDL_GetWindowSize(g.window,&w,&h); return h; }
std::uint64_t time_ms() { return g.window ? SDL_GetTicks()-g.start : 0; }
const char* last_error() { return g.error.c_str(); }
void clear(int r,int green,int b) { clear_rgba(r,green,b,255); }
void clear_rgba(int r,int green,int b,int a) { if(!g.renderer)return;
    color(r,green,b,a); SDL_RenderClear(g.renderer); }
void pixel(int x,int y,int r,int green,int b) { pixel_rgba(x,y,r,green,b,255); }
void pixel_rgba(int x,int y,int r,int green,int b,int a) { if(!g.renderer)return;
    color(r,green,b,a); SDL_RenderPoint(g.renderer,static_cast<float>(x),static_cast<float>(y)); }
void line(int x1,int y1,int x2,int y2,int r,int green,int b) { line_rgba(x1,y1,x2,y2,r,green,b,255); }
void line_rgba(int x1,int y1,int x2,int y2,int r,int green,int b,int a) { color(r,green,b,a); drawLine(x1,y1,x2,y2); }
void rect(int x,int y,int w,int h,int r,int green,int b) { rect_rgba(x,y,w,h,r,green,b,255); }
void rect_rgba(int x,int y,int w,int h,int r,int green,int b,int a) { if(!g.renderer||w<0||h<0)return;
    color(r,green,b,a); SDL_FRect q{static_cast<float>(x),static_cast<float>(y),static_cast<float>(w),static_cast<float>(h)}; SDL_RenderFillRect(g.renderer,&q); }
void fill_rect(int x,int y,int w,int h,int r,int green,int b) { rect(x,y,w,h,r,green,b); }
void fill_rect_rgba(int x,int y,int w,int h,int r,int green,int b,int a) { rect_rgba(x,y,w,h,r,green,b,a); }
void frame(int x,int y,int w,int h,int t,int r,int green,int b) { frame_rgba(x,y,w,h,t,r,green,b,255); }
void frame_rgba(int x,int y,int w,int h,int t,int r,int green,int b,int a) { if(w<=0||h<=0||t<=0)return; t=std::min(t,std::min(w,h)); rect_rgba(x,y,w,t,r,green,b,a); rect_rgba(x,y+h-t,w,t,r,green,b,a); rect_rgba(x,y+t,t,h-2*t,r,green,b,a); rect_rgba(x+w-t,y+t,t,h-2*t,r,green,b,a); }
void circle(int cx,int cy,int radius,int r,int green,int b) { circle_rgba(cx,cy,radius,r,green,b,255); }
void circle_rgba(int cx,int cy,int radius,int r,int green,int b,int a) {
    if(!g.renderer||radius<0||radius>16384)return;
    color(r,green,b,a);
    int x=radius,y=0,err=1-radius;
    while(x>=y){ int px[]={cx+x,cx+y,cx-y,cx-x,cx-x,cx-y,cx+y,cx+x}; int py[]={cy+y,cy+x,cy+x,cy+y,cy-y,cy-x,cy-x,cy-y};
        for(int i=0;i<8;++i) SDL_RenderPoint(g.renderer,static_cast<float>(px[i]),static_cast<float>(py[i]));
        ++y; if(err<0) err+=2*y+1; else {--x; err+=2*(y-x)+1;}
    }
}
void fill_circle(int cx,int cy,int radius,int r,int green,int b) { fill_circle_rgba(cx,cy,radius,r,green,b,255); }
void fill_circle_rgba(int cx,int cy,int radius,int r,int green,int b,int a) {
    if(!g.renderer||radius<0||radius>16384)return;
    color(r,green,b,a);
    for(int y=-radius;y<=radius;++y){ int x=static_cast<int>(std::sqrt(static_cast<double>(radius)*radius-static_cast<double>(y)*y)); drawLine(cx-x,cy+y,cx+x,cy+y); }
}
void ellipse(int cx,int cy,int rx,int ry,int r,int green,int b) { ellipse_rgba(cx,cy,rx,ry,r,green,b,255); }
void ellipse_rgba(int cx,int cy,int rx,int ry,int r,int green,int b,int a) {
    if(!g.renderer||rx<0||ry<0||rx>16384||ry>16384)return;
    color(r,green,b,a);
    if(rx==0){drawLine(cx,cy-ry,cx,cy+ry);return;} if(ry==0){drawLine(cx-rx,cy,cx+rx,cy);return;}
    int steps=std::max(24,static_cast<int>(6.28318530718*std::max(rx,ry)));
    int px=cx+rx,py=cy;
    for(int i=1;i<=steps;++i){double t=6.28318530718*i/steps; int x=cx+static_cast<int>(std::lround(rx*std::cos(t))); int y=cy+static_cast<int>(std::lround(ry*std::sin(t))); drawLine(px,py,x,y);px=x;py=y;}
}
void fill_ellipse(int cx,int cy,int rx,int ry,int r,int green,int b) { fill_ellipse_rgba(cx,cy,rx,ry,r,green,b,255); }
void fill_ellipse_rgba(int cx,int cy,int rx,int ry,int r,int green,int b,int a) {
    if(!g.renderer||rx<0||ry<0||rx>16384||ry>16384)return;
    color(r,green,b,a);
    if(ry==0){drawLine(cx-rx,cy,cx+rx,cy);return;}
    for(int y=-ry;y<=ry;++y){double q=1.0-static_cast<double>(y)*y/(static_cast<double>(ry)*ry); int x=static_cast<int>(rx*std::sqrt(std::max(0.0,q))); drawLine(cx-x,cy+y,cx+x,cy+y);}
}
void triangle(int x1,int y1,int x2,int y2,int x3,int y3,int r,int green,int b) { triangle_rgba(x1,y1,x2,y2,x3,y3,r,green,b,255); }
void triangle_rgba(int x1,int y1,int x2,int y2,int x3,int y3,int r,int green,int b,int a) { line_rgba(x1,y1,x2,y2,r,green,b,a); line_rgba(x2,y2,x3,y3,r,green,b,a); line_rgba(x3,y3,x1,y1,r,green,b,a); }
void fill_triangle(int x1,int y1,int x2,int y2,int x3,int y3,int r,int green,int b) { fill_triangle_rgba(x1,y1,x2,y2,x3,y3,r,green,b,255); }
void fill_triangle_rgba(int x1,int y1,int x2,int y2,int x3,int y3,int r,int green,int b,int a) {
    if(!g.renderer)return;
    color(r,green,b,a);
    const int minY=std::min({y1,y2,y3}), maxY=std::max({y1,y2,y3});
    auto edge=[](double xA,double yA,double xB,double yB,double y)->double{return xA+(y-yA)*(xB-xA)/(yB-yA);};
    for(int y=minY;y<=maxY;++y){double scan=y+0.5; double xs[3]; int n=0;
        const int vx[3]={x1,x2,x3}, vy[3]={y1,y2,y3};
        for(int i=0;i<3;++i){int j=(i+1)%3; if(vy[i]==vy[j])continue; double lo=std::min(vy[i],vy[j]),hi=std::max(vy[i],vy[j]); if(scan>=lo&&scan<hi)xs[n++]=edge(vx[i],vy[i],vx[j],vy[j],scan);}
        if(n>=2){double lo=std::min(xs[0],xs[1]),hi=std::max(xs[0],xs[1]);drawLine(static_cast<int>(std::ceil(lo)),y,static_cast<int>(std::floor(hi)),y);}
    }
}
void text(int x,int y,const char* value,int r,int green,int b,int scale) { text_rgba(x,y,value,r,green,b,255,scale); }
void text_rgba(int x,int y,const char* value,int r,int green,int b,int a,int scale) {
    if(!g.renderer||!value||scale<1||scale>32)return;
    color(r,green,b,a);
    for(const char* p=value;*p;++p,x+=8*scale){ auto rows=glyph(*p); for(int gy=0;gy<7;++gy) for(int gx=0;gx<5;++gx) if(rows[gy]&(1u<<(4-gx))) { SDL_FRect q{static_cast<float>(x+gx*scale),static_cast<float>(y+gy*scale),static_cast<float>(scale),static_cast<float>(scale)}; SDL_RenderFillRect(g.renderer,&q); } }
}
}

bool og_init(const char*t,int w,int h){return og::init(t,w,h);} void og_shutdown(){og::shutdown();}
bool og_is_open(){return og::is_open();} bool og_poll(){return og::poll();} void og_present(){og::present();}
void og_delay(std::uint32_t n){og::delay(n);} int og_width(){return og::width();} int og_height(){return og::height();}
std::uint64_t og_time_ms(){return og::time_ms();} const char* og_last_error(){return og::last_error();}
void og_clear(int r,int g,int b){og::clear(r,g,b);} void og_clear_rgba(int r,int g,int b,int a){og::clear_rgba(r,g,b,a);}
void og_pixel(int x,int y,int r,int g,int b){og::pixel(x,y,r,g,b);} void og_pixel_rgba(int x,int y,int r,int g,int b,int a){og::pixel_rgba(x,y,r,g,b,a);}
void og_line(int x1,int y1,int x2,int y2,int r,int g,int b){og::line(x1,y1,x2,y2,r,g,b);} void og_line_rgba(int x1,int y1,int x2,int y2,int r,int g,int b,int a){og::line_rgba(x1,y1,x2,y2,r,g,b,a);}
void og_rect(int x,int y,int w,int h,int r,int g,int b){og::rect(x,y,w,h,r,g,b);} void og_rect_rgba(int x,int y,int w,int h,int r,int g,int b,int a){og::rect_rgba(x,y,w,h,r,g,b,a);}
void og_fill_rect(int x,int y,int w,int h,int r,int g,int b){og::fill_rect(x,y,w,h,r,g,b);} void og_fill_rect_rgba(int x,int y,int w,int h,int r,int g,int b,int a){og::fill_rect_rgba(x,y,w,h,r,g,b,a);}
void og_frame(int x,int y,int w,int h,int t,int r,int g,int b){og::frame(x,y,w,h,t,r,g,b);} void og_frame_rgba(int x,int y,int w,int h,int t,int r,int g,int b,int a){og::frame_rgba(x,y,w,h,t,r,g,b,a);}
void og_circle(int x,int y,int rad,int r,int g,int b){og::circle(x,y,rad,r,g,b);} void og_circle_rgba(int x,int y,int rad,int r,int g,int b,int a){og::circle_rgba(x,y,rad,r,g,b,a);}
void og_fill_circle(int x,int y,int rad,int r,int g,int b){og::fill_circle(x,y,rad,r,g,b);} void og_fill_circle_rgba(int x,int y,int rad,int r,int g,int b,int a){og::fill_circle_rgba(x,y,rad,r,g,b,a);}
void og_ellipse(int x,int y,int rx,int ry,int r,int g,int b){og::ellipse(x,y,rx,ry,r,g,b);} void og_ellipse_rgba(int x,int y,int rx,int ry,int r,int g,int b,int a){og::ellipse_rgba(x,y,rx,ry,r,g,b,a);}
void og_fill_ellipse(int x,int y,int rx,int ry,int r,int g,int b){og::fill_ellipse(x,y,rx,ry,r,g,b);} void og_fill_ellipse_rgba(int x,int y,int rx,int ry,int r,int g,int b,int a){og::fill_ellipse_rgba(x,y,rx,ry,r,g,b,a);}
void og_triangle(int x1,int y1,int x2,int y2,int x3,int y3,int r,int g,int b){og::triangle(x1,y1,x2,y2,x3,y3,r,g,b);} void og_triangle_rgba(int x1,int y1,int x2,int y2,int x3,int y3,int r,int g,int b,int a){og::triangle_rgba(x1,y1,x2,y2,x3,y3,r,g,b,a);}
void og_fill_triangle(int x1,int y1,int x2,int y2,int x3,int y3,int r,int g,int b){og::fill_triangle(x1,y1,x2,y2,x3,y3,r,g,b);} void og_fill_triangle_rgba(int x1,int y1,int x2,int y2,int x3,int y3,int r,int g,int b,int a){og::fill_triangle_rgba(x1,y1,x2,y2,x3,y3,r,g,b,a);}
void og_text(int x,int y,const char*s,int r,int g,int b,int scale){og::text(x,y,s,r,g,b,scale);} void og_text_rgba(int x,int y,const char*s,int r,int g,int b,int a,int scale){og::text_rgba(x,y,s,r,g,b,a,scale);}
