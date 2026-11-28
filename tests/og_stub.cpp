#include "og/og.hpp"
namespace og {
bool init(const char* title, int width, int height) {return false;}
void shutdown() {}
bool is_open() {return false;}
bool poll() {return false;}
void present() {}
void delay(std::uint32_t milliseconds) {}
int width() {return 0;}
int height() {return 0;}
std::uint64_t time_ms() {return 0;}
const char* last_error() {return "graphics disabled in language tests";}
void clear(int r,int g,int b) {}
void clear_rgba(int r,int g,int b,int a) {}
void pixel(int x,int y,int r,int g,int b) {}
void pixel_rgba(int x,int y,int r,int g,int b,int a) {}
void line(int x1,int y1,int x2,int y2,int r,int g,int b) {}
void line_rgba(int x1,int y1,int x2,int y2,int r,int g,int b,int a) {}
void rect(int x,int y,int w,int h,int r,int g,int b) {}
void rect_rgba(int x,int y,int w,int h,int r,int g,int b,int a) {}
void fill_rect(int x,int y,int w,int h,int r,int g,int b) {}
void fill_rect_rgba(int x,int y,int w,int h,int r,int g,int b,int a) {}
void frame(int x,int y,int w,int h,int thickness,int r,int g,int b) {}
void frame_rgba(int x,int y,int w,int h,int thickness,int r,int g,int b,int a) {}
void circle(int cx,int cy,int radius,int r,int g,int b) {}
void circle_rgba(int cx,int cy,int radius,int r,int g,int b,int a) {}
void fill_circle(int cx,int cy,int radius,int r,int g,int b) {}
void fill_circle_rgba(int cx,int cy,int radius,int r,int g,int b,int a) {}
void ellipse(int cx,int cy,int rx,int ry,int r,int g,int b) {}
void ellipse_rgba(int cx,int cy,int rx,int ry,int r,int g,int b,int a) {}
void fill_ellipse(int cx,int cy,int rx,int ry,int r,int g,int b) {}
void fill_ellipse_rgba(int cx,int cy,int rx,int ry,int r,int g,int b,int a) {}
void triangle(int x1,int y1,int x2,int y2,int x3,int y3,int r,int g,int b) {}
void triangle_rgba(int x1,int y1,int x2,int y2,int x3,int y3,int r,int g,int b,int a) {}
void fill_triangle(int x1,int y1,int x2,int y2,int x3,int y3,int r,int g,int b) {}
void fill_triangle_rgba(int x1,int y1,int x2,int y2,int x3,int y3,int r,int g,int b,int a) {}
void text(int x,int y,const char* value,int r,int g,int b,int scale) {}
void text_rgba(int x,int y,const char* value,int r,int g,int b,int a,int scale) {}
}
