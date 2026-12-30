#include <intraFont.h>
#include <malloc.h>
#include <math.h>
#include <png.h>
#include <pspdisplay.h>
#include <pspge.h>
#include <pspgu.h>
#include <pspkernel.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gfx.h"

#define BUFFER_W 512
#define FRAME_BYTES (BUFFER_W * SCREEN_H * 4)

typedef struct { u16 u, v; s16 x, y, z; } Sprite;
typedef struct { s16 x, y, z; } Point;
typedef struct { float u, v, x, y, z; } Corner;

static unsigned int __attribute__((aligned(64))) list[64 * 1024];
static intraFont *font, *japanese;

/* The PSP's own fonts. Emulators may lack them, so also look in our folder. */
static intraFont *load_font(const char *name, unsigned int options) {
    char path[48];
    intraFont *f;

    snprintf(path, sizeof(path), "flash0:/font/%s", name);
    f = intraFontLoad(path, options | INTRAFONT_STRING_UTF8);
    return f ? f : intraFontLoad(path + strlen("flash0:/"), options | INTRAFONT_STRING_UTF8);
}

void gfx_init(void) {
    sceGuInit();
    sceGuStart(GU_DIRECT, list);
    sceGuDrawBuffer(GU_PSM_8888, (void *)0, BUFFER_W);
    sceGuDispBuffer(SCREEN_W, SCREEN_H, (void *)FRAME_BYTES, BUFFER_W);
    sceGuOffset(2048 - SCREEN_W / 2, 2048 - SCREEN_H / 2);
    sceGuViewport(2048, 2048, SCREEN_W, SCREEN_H);
    sceGuScissor(0, 0, SCREEN_W, SCREEN_H);
    sceGuEnable(GU_SCISSOR_TEST);
    sceGuDisable(GU_DEPTH_TEST);
    sceGuDisable(GU_CULL_FACE);
    sceGuEnable(GU_BLEND);
    sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
    sceGuFinish();
    sceGuSync(0, 0);
    sceDisplayWaitVblankStart();
    sceGuDisplay(GU_TRUE);

    intraFontInit();
    font = load_font("ltn0.pgf", INTRAFONT_CACHE_LARGE);
    if (font) {
        /* Japanese titles use the PSP's Japanese font for letters ltn0 lacks. */
        japanese = load_font("jpn0.pgf", 0);
        if (japanese) intraFontSetAltFont(font, japanese);
    }
}

void gfx_shutdown(void) {
    sceGuTerm();
}

void gfx_begin(u32 background) {
    sceGuStart(GU_DIRECT, list);
    sceGuClearColor(background);
    sceGuClear(GU_COLOR_BUFFER_BIT);
}

void gfx_end(void) {
    sceGuFinish();
    sceGuSync(0, 0);
    sceDisplayWaitVblankStart();
    sceGuSwapBuffers();
}

int image_stride(int w) {
    return (w + 3) & ~3;
}

static int power_of_two(int n) {
    int p = 1;
    while (p < n) p <<= 1;
    return p;
}

void image_wrap(Image *img, u32 *pixels, int w, int h) {
    img->w = w;
    img->h = h;
    img->tex_w = power_of_two(w);
    img->tex_h = power_of_two(h);
    img->stride = image_stride(w);
    img->pixels = pixels;
}

int image_load(Image *img, const char *path) {
    png_image png;

    memset(img, 0, sizeof(*img));
    memset(&png, 0, sizeof(png));
    png.version = PNG_IMAGE_VERSION;
    if (!png_image_begin_read_from_file(&png, path)) return -1;
    png.format = PNG_FORMAT_RGBA;

    int stride = image_stride(png.width);
    u32 bytes = stride * png.height * 4;
    u32 *pixels = memalign(64, (bytes + 63) & ~63);
    if (!pixels || !png_image_finish_read(&png, NULL, pixels, stride * 4, NULL)) {
        png_image_free(&png);
        free(pixels);
        return -1;
    }
    sceKernelDcacheWritebackRange(pixels, bytes);
    image_wrap(img, pixels, png.width, png.height);
    return 0;
}

int image_decode(u32 *out, int w, int h, const void *data, u32 size) {
    png_image png;
    int ok = 0;

    memset(&png, 0, sizeof(png));
    png.version = PNG_IMAGE_VERSION;
    if (!png_image_begin_read_from_memory(&png, data, size)) return -1;
    png.format = PNG_FORMAT_RGBA;

    int pw = png.width, ph = png.height;
    if (pw == w && ph == h) {
        ok = png_image_finish_read(&png, NULL, out, w * 4, NULL);
    } else if (pw <= 512 && ph <= 512) {
        u32 *full = malloc(pw * ph * 4);
        if (full && png_image_finish_read(&png, NULL, full, pw * 4, NULL)) {
            for (int y = 0; y < h; y++)
                for (int x = 0; x < w; x++) out[y * w + x] = full[y * ph / h * pw + x * pw / w];
            ok = 1;
        }
        free(full);
    }
    png_image_free(&png);
    if (ok) sceKernelDcacheWritebackRange(out, w * h * 4);
    return ok ? 0 : -1;
}

#define PLAIN 0xFFFFFFFF

static u32 see_through(float alpha) {
    return (u32)(alpha * 255) << 24 | 0xFFFFFF;
}

static void use_image(const Image *img, int filter, u32 color) {
    sceGuEnable(GU_TEXTURE_2D);
    sceGuTexMode(GU_PSM_8888, 0, 0, GU_FALSE);
    sceGuTexImage(0, img->tex_w, img->tex_h, img->stride, img->pixels);
    sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
    sceGuColor(color);
    sceGuTexFilter(filter, filter);
    sceGuTexWrap(GU_CLAMP, GU_CLAMP);
}

void draw_rect(int x, int y, int w, int h, u32 color) {
    Point *p = sceGuGetMemory(2 * sizeof(Point));
    p[0] = (Point){ x, y, 0 };
    p[1] = (Point){ x + w, y + h, 0 };
    sceGuDisable(GU_TEXTURE_2D);
    sceGuColor(color);
    sceGuDrawArray(GU_SPRITES, GU_VERTEX_16BIT | GU_TRANSFORM_2D, 2, 0, p);
}

void draw_quad(const float xy[8], u32 color) {
    float *p = sceGuGetMemory(4 * 3 * sizeof(float));
    for (int i = 0; i < 4; i++) {
        p[i * 3] = xy[i * 2];
        p[i * 3 + 1] = xy[i * 2 + 1];
        p[i * 3 + 2] = 0;
    }
    sceGuDisable(GU_TEXTURE_2D);
    sceGuColor(color);
    sceGuDrawArray(GU_TRIANGLE_FAN, GU_VERTEX_32BITF | GU_TRANSFORM_2D, 4, 0, p);
}

static void draw_strips(const Image *img, int x, int y, int w, int h, u32 color) {
    /* Narrow strips draw faster, because they fit the texture cache. */
    int strips = (img->w + 63) / 64;
    Sprite *s = sceGuGetMemory(strips * 2 * sizeof(Sprite));

    for (int i = 0; i < strips; i++) {
        int u0 = i * 64, u1 = u0 + 64 < img->w ? u0 + 64 : img->w;
        s[i * 2] = (Sprite){ u0, 0, x + u0 * w / img->w, y, 0 };
        s[i * 2 + 1] = (Sprite){ u1, img->h, x + u1 * w / img->w, y + h, 0 };
    }
    use_image(img, w == img->w && h == img->h ? GU_NEAREST : GU_LINEAR, color);
    sceGuDrawArray(GU_SPRITES, GU_TEXTURE_16BIT | GU_VERTEX_16BIT | GU_TRANSFORM_2D,
                   strips * 2, 0, s);
}

void draw_scaled(const Image *img, int x, int y, int w, int h) {
    draw_strips(img, x, y, w, h, PLAIN);
}

void draw_image(const Image *img, int x, int y) {
    draw_strips(img, x, y, img->w, img->h, PLAIN);
}

void draw_tinted(const Image *img, int x, int y, u32 color) {
    draw_strips(img, x, y, img->w, img->h, color);
}

void draw_faded(const Image *img, int x, int y, float alpha) {
    draw_strips(img, x, y, img->w, img->h, see_through(alpha));
}

void draw_sprite(const Image *img, float cx, float cy, float w, float h, float angle, float alpha) {
    static const float unit[4][2] = { { -1, -1 }, { 1, -1 }, { 1, 1 }, { -1, 1 } };
    Corner *c = sceGuGetMemory(4 * sizeof(Corner));
    float si = sinf(angle), co = cosf(angle);

    for (int i = 0; i < 4; i++) {
        float x = unit[i][0] * w / 2, y = unit[i][1] * h / 2;
        c[i] = (Corner){ (unit[i][0] + 1) / 2 * img->w, (unit[i][1] + 1) / 2 * img->h,
                         cx + x * co - y * si, cy + x * si + y * co, 0 };
    }
    use_image(img, GU_LINEAR, see_through(alpha));
    sceGuDrawArray(GU_TRIANGLE_FAN, GU_TEXTURE_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_2D,
                   4, 0, c);
}

static const unsigned int align_flags[] = {
    INTRAFONT_ALIGN_LEFT, INTRAFONT_ALIGN_CENTER, INTRAFONT_ALIGN_RIGHT
};

/* The Japanese font keeps its own style, so both are set together. */
static void set_style(float size, u32 color, int align) {
    unsigned int options = align_flags[align] | INTRAFONT_STRING_UTF8;
    intraFontSetStyle(font, size, color, 0, 0, options);
    if (japanese) intraFontSetStyle(japanese, size, color, 0, 0, options);
}

float draw_text(float x, float y, float size, u32 color, int align, const char *utf8) {
    if (!font) return x;
    sceGuEnable(GU_TEXTURE_2D);
    sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
    set_style(size, color, align);
    x = intraFontPrint(font, x, y, utf8);
    sceGuDisable(GU_DEPTH_TEST);    /* intraFont turns it on */
    return x;
}

void draw_text_in(float x, float y, float width, float size, u32 color, const char *utf8) {
    sceGuScissor((int)x, 0, (int)width, SCREEN_H);
    draw_text(x, y, size, color, ALIGN_LEFT, utf8);
    sceGuScissor(0, 0, SCREEN_W, SCREEN_H);
}

void draw_text_sliding(float x, float y, float width, float size, u32 color, const char *utf8) {
    static const char *last;
    static int frame;
    float slide = 0;

    if (!font) return;
    if (utf8 != last) frame = 0;
    last = utf8;
    set_style(size, color, ALIGN_LEFT);
    float extra = intraFontMeasureText(font, utf8) - width;
    if (extra > 0) {
        /* Wait, slide to the end, wait, slide back. */
        int wait = 90, move = (int)(extra * 2) + 1;
        if (frame >= 2 * (wait + move)) frame = 0;
        int at = frame++;
        if (at < wait) slide = 0;
        else if (at < wait + move) slide = extra * (at - wait) / move;
        else if (at < 2 * wait + move) slide = extra;
        else slide = extra * (2 * (wait + move) - at) / move;
    }
    sceGuScissor((int)x, 0, (int)width, SCREEN_H);
    draw_text(x - slide, y, size, color, ALIGN_LEFT, utf8);
    sceGuScissor(0, 0, SCREEN_W, SCREEN_H);
}
