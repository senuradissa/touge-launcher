#ifndef GFX_H
#define GFX_H

#include <psptypes.h>

#define SCREEN_W 480
#define SCREEN_H 272
#define RGB(hex) (0xFF000000 | (((hex) & 0xFF) << 16) | ((hex) & 0xFF00) | (((hex) >> 16) & 0xFF))

typedef struct {
    int w, h;
    int tex_w, tex_h;   /* powers of two */
    int stride;
    int is_16bit;       /* 5-6-5 without alpha, rather than RGBA */
    int is_swizzled;    /* see image_swizzle */
    void *pixels;       /* 16-byte aligned */
} Image;

void gfx_init(void);
void gfx_begin(u32 background);
void gfx_end(void);     /* shows the frame, once per screen refresh */
void gfx_shutdown(void);

/* Shows how long frames take, in a corner. */
void gfx_toggle_speed(void);

/* Sets up an image over a pixel buffer that holds stride * h pixels. */
void image_wrap(Image *img, u32 *pixels, int w, int h);
int image_stride(int w);

/* Reorders pixels into the 16-byte by 8-row blocks the graphics chip reads
 * fastest. The buffer must cover a multiple of 8 rows. */
void image_swizzle(void *pixels, int row_bytes, int h);

/* Video memory for a 16-bit picture that is swizzled as it is written. Returns 0
 * if there is no room. */
int image_in_vram(Image *img, int w, int h);

int image_load(Image *img, const char *path);
/* Unpacks a PNG into w * h pixels, stretching it if needed. w must be a multiple of 4. */
int image_decode(u32 *out, int w, int h, const void *data, u32 size);

void draw_rect(int x, int y, int w, int h, u32 color);
void draw_quad(const float xy[8], u32 color);
void draw_image(const Image *img, int x, int y);
void draw_scaled(const Image *img, int x, int y, int w, int h);
/* Centred on cx, cy, turned clockwise by angle. alpha goes from 0 to 1. */
void draw_sprite(const Image *img, float cx, float cy, float w, float h, float angle, float alpha);
/* For white pictures: draws them in a colour. */
void draw_tinted(const Image *img, int x, int y, u32 color);
/* For pictures without see-through parts: the fastest way. Only the top h rows. */
void draw_opaque(const Image *img, int x, int y, int h);
void draw_faded(const Image *img, int x, int y, float alpha);

enum { ALIGN_LEFT, ALIGN_CENTER, ALIGN_RIGHT };
/* y is the line the letters stand on; size 1.0 is about 16 pixels tall. */
float draw_text(float x, float y, float size, u32 color, int align, const char *utf8);
/* Same, but cut off at width. */
void draw_text_in(float x, float y, float width, float size, u32 color, const char *utf8);
/* Same, but text wider than width slides back and forth. Use once per frame. */
void draw_text_sliding(float x, float y, float width, float size, u32 color, const char *utf8);

#endif
