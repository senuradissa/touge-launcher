#ifndef DISC_H
#define DISC_H

#include <psptypes.h>

/* Read-only access to a PSP disc image (.iso, or .cso compressed with deflate). */
typedef struct {
    SceUID fd;
    int compressed;
    u32 block_size;
    int align;
    u32 blocks;
    u8 *block;      /* last block unpacked */
    u8 *packed;
    u32 cached;     /* its number, or 0xFFFFFFFF */
} Disc;

int disc_open(Disc *d, const char *path);
void disc_close(Disc *d);
int disc_read(Disc *d, void *out, u32 offset, u32 size);

/* Finds a file such as "PSP_GAME/PARAM.SFO". Returns 0 when found. */
int disc_find(Disc *d, const char *path, u32 *offset, u32 *size);

#endif
