#include <pspiofilemgr.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <zlib.h>

#include "disc.h"

#define SECTOR 2048
#define CISO_MAGIC 0x4F534943
#define NO_BLOCK 0xFFFFFFFF
#define MAX_BLOCK (64 * 1024)
#define MAX_DIR (64 * SECTOR)

typedef struct {
    u32 magic;
    u32 header_size;
    u64 total_bytes;
    u32 block_size;
    u8 version;
    u8 align;
    u8 reserved[2];
} CisoHeader;

static u32 le32(const u8 *p) {
    return p[0] | (p[1] << 8) | (p[2] << 16) | ((u32)p[3] << 24);
}

int disc_open(Disc *d, const char *path) {
    CisoHeader h;

    memset(d, 0, sizeof(*d));
    d->cached = NO_BLOCK;
    d->fd = sceIoOpen(path, PSP_O_RDONLY, 0777);
    if (d->fd < 0) return -1;

    if (sceIoRead(d->fd, &h, sizeof(h)) == sizeof(h) && h.magic == CISO_MAGIC) {
        if (h.block_size < SECTOR || h.block_size > MAX_BLOCK || h.align > 11) {
            disc_close(d);
            return -1;
        }
        d->compressed = 1;
        d->block_size = h.block_size;
        d->align = h.align;
        d->blocks = (u32)(h.total_bytes / h.block_size);
        d->block = malloc(h.block_size);
        d->packed = malloc(h.block_size * 2);
        if (!d->block || !d->packed) {
            disc_close(d);
            return -1;
        }
    }
    return 0;
}

void disc_close(Disc *d) {
    if (d->fd >= 0) sceIoClose(d->fd);
    free(d->block);
    free(d->packed);
    d->fd = -1;
    d->block = d->packed = NULL;
}

static int load_block(Disc *d, u32 n) {
    u32 index[2];

    if (n == d->cached) return 0;
    if (n >= d->blocks) return -1;
    d->cached = NO_BLOCK;

    sceIoLseek(d->fd, sizeof(CisoHeader) + (SceOff)n * 4, PSP_SEEK_SET);
    if (sceIoRead(d->fd, index, sizeof(index)) != sizeof(index)) return -1;

    SceOff start = (SceOff)(index[0] & 0x7FFFFFFF) << d->align;
    SceOff end = (SceOff)(index[1] & 0x7FFFFFFF) << d->align;
    int plain = index[0] >> 31;
    if (end <= start || end - start > d->block_size * 2) return -1;

    sceIoLseek(d->fd, start, PSP_SEEK_SET);
    if (plain) {
        if (sceIoRead(d->fd, d->block, d->block_size) != (int)d->block_size) return -1;
    } else {
        int got = sceIoRead(d->fd, d->packed, (u32)(end - start));
        if (got <= 0) return -1;

        z_stream z;
        memset(&z, 0, sizeof(z));
        if (inflateInit2(&z, -15) != Z_OK) return -1;
        z.next_in = d->packed;
        z.avail_in = got;
        z.next_out = d->block;
        z.avail_out = d->block_size;
        inflate(&z, Z_FINISH);
        int full = z.avail_out == 0;
        inflateEnd(&z);
        if (!full) return -1;
    }
    d->cached = n;
    return 0;
}

int disc_read(Disc *d, void *out, u32 offset, u32 size) {
    if (!d->compressed) {
        sceIoLseek(d->fd, offset, PSP_SEEK_SET);
        return sceIoRead(d->fd, out, size) == (int)size ? 0 : -1;
    }
    u8 *dst = out;
    while (size) {
        u32 at = offset % d->block_size;
        u32 n = d->block_size - at;
        if (n > size) n = size;
        if (load_block(d, offset / d->block_size) < 0) return -1;
        memcpy(dst, d->block + at, n);
        dst += n;
        offset += n;
        size -= n;
    }
    return 0;
}

/* Looks for one name in a directory; replaces lba and size with the match. */
static int find_in_dir(Disc *d, const char *name, int len, u32 *lba, u32 *size) {
    u8 sector[SECTOR];
    u32 dir = *lba, total = *size;

    if (total > MAX_DIR) return -1;
    for (u32 at = 0; at < total; at += SECTOR) {
        if (disc_read(d, sector, (dir + at / SECTOR) * SECTOR, SECTOR) < 0) return -1;
        for (int i = 0; i + 33 < SECTOR && sector[i];) {
            const u8 *r = sector + i;
            int n = r[32];
            if (r[0] < 34 || i + 33 + n > SECTOR) break;
            for (int k = 0; k < n; k++)
                if (r[33 + k] == ';') n = k;
            if (n == len && strncasecmp((const char *)r + 33, name, len) == 0) {
                *lba = le32(r + 2);
                *size = le32(r + 10);
                return 0;
            }
            i += r[0];
        }
    }
    return -1;
}

int disc_find(Disc *d, const char *path, u32 *offset, u32 *size) {
    u8 root[34];
    u8 id[6];

    if (disc_read(d, id, 16 * SECTOR, 6) < 0 || memcmp(id + 1, "CD001", 5) != 0) return -1;
    if (disc_read(d, root, 16 * SECTOR + 156, sizeof(root)) < 0) return -1;

    u32 lba = le32(root + 2), bytes = le32(root + 10);
    while (*path) {
        const char *slash = strchr(path, '/');
        int len = slash ? slash - path : (int)strlen(path);
        if (find_in_dir(d, path, len, &lba, &bytes) < 0) return -1;
        path += len + (slash != NULL);
    }
    *offset = lba * SECTOR;
    *size = bytes;
    return 0;
}
