#pragma once
#include <cstdint>

// ORBIT GRAPHICS 0.2 — backend-independent 2D graphics API.
// RGB calls from 0.1 remain source-compatible. RGBA drawing uses alpha blending.
namespace og {
bool init(const char* title, int width, int height);
void shutdown(); bool is_open(); bool poll(); void present(); void delay(std::uint32_t milliseconds);
int width(); int height(); std::uint64_t time_ms(); const char* last_error();
void clear(int r,int g,int b); void clear_rgba(int r,int g,int b,int a);
void pixel(int x,int y,int r,int g,int b); void pixel_rgba(int x,int y,int r,int g,int b,int a);
void line(int x1,int y1,int x2,int y2,int r,int g,int b); void line_rgba(int x1,int y1,int x2,int y2,int r,int g,int b,int a);
void rect(int x,int y,int w,int h,int r,int g,int b); void rect_rgba(int x,int y,int w,int h,int r,int g,int b,int a);
void fill_rect(int x,int y,int w,int h,int r,int g,int b); void fill_rect_rgba(int x,int y,int w,int h,int r,int g,int b,int a);
void frame(int x,int y,int w,int h,int thickness,int r,int g,int b); void frame_rgba(int x,int y,int w,int h,int thickness,int r,int g,int b,int a);
void circle(int cx,int cy,int radius,int r,int g,int b); void circle_rgba(int cx,int cy,int radius,int r,int g,int b,int a);
void fill_circle(int cx,int cy,int radius,int r,int g,int b); void fill_circle_rgba(int cx,int cy,int radius,int r,int g,int b,int a);
void ellipse(int cx,int cy,int rx,int ry,int r,int g,int b); void ellipse_rgba(int cx,int cy,int rx,int ry,int r,int g,int b,int a);
void fill_ellipse(int cx,int cy,int rx,int ry,int r,int g,int b); void fill_ellipse_rgba(int cx,int cy,int rx,int ry,int r,int g,int b,int a);
void triangle(int x1,int y1,int x2,int y2,int x3,int y3,int r,int g,int b); void triangle_rgba(int x1,int y1,int x2,int y2,int x3,int y3,int r,int g,int b,int a);
void fill_triangle(int x1,int y1,int x2,int y2,int x3,int y3,int r,int g,int b); void fill_triangle_rgba(int x1,int y1,int x2,int y2,int x3,int y3,int r,int g,int b,int a);
void text(int x,int y,const char* value,int r,int g,int b,int scale=1); void text_rgba(int x,int y,const char* value,int r,int g,int b,int a,int scale=1);
}

bool og_init(const char*,int,int); void og_shutdown(); bool og_is_open(); bool og_poll(); void og_present(); void og_delay(std::uint32_t);
int og_width(); int og_height(); std::uint64_t og_time_ms(); const char* og_last_error();
void og_clear(int,int,int); void og_clear_rgba(int,int,int,int);
void og_pixel(int,int,int,int,int); void og_pixel_rgba(int,int,int,int,int,int);
void og_line(int,int,int,int,int,int,int); void og_line_rgba(int,int,int,int,int,int,int,int);
void og_rect(int,int,int,int,int,int,int); void og_rect_rgba(int,int,int,int,int,int,int,int);
void og_fill_rect(int,int,int,int,int,int,int); void og_fill_rect_rgba(int,int,int,int,int,int,int,int);
void og_frame(int,int,int,int,int,int,int,int); void og_frame_rgba(int,int,int,int,int,int,int,int,int);
void og_circle(int,int,int,int,int,int); void og_circle_rgba(int,int,int,int,int,int,int);
void og_fill_circle(int,int,int,int,int,int); void og_fill_circle_rgba(int,int,int,int,int,int,int);
void og_ellipse(int,int,int,int,int,int,int); void og_ellipse_rgba(int,int,int,int,int,int,int,int);
void og_fill_ellipse(int,int,int,int,int,int,int); void og_fill_ellipse_rgba(int,int,int,int,int,int,int,int);
void og_triangle(int,int,int,int,int,int,int,int,int); void og_triangle_rgba(int,int,int,int,int,int,int,int,int,int);
void og_fill_triangle(int,int,int,int,int,int,int,int,int); void og_fill_triangle_rgba(int,int,int,int,int,int,int,int,int,int);
void og_text(int,int,const char*,int,int,int,int=1); void og_text_rgba(int,int,const char*,int,int,int,int,int);
