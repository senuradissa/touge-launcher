#include <malloc.h>
#include <pspatrac3.h>
#include <pspaudio.h>
#include <pspkernel.h>
#include <pspmpeg.h>
#include <psputility.h>
#include <stdlib.h>
#include <string.h>

#include "codec.h"
#include "games.h"
#include "icons.h"
#include "music.h"
#include "ui.h"
#include "video.h"

#define SETTLE 900000       /* microseconds on one game before its clip starts */
#define PACKET 2048
#define RING_PACKETS 48
#define FRAME_STRIDE 512
#define FRAMES 3            /* one on screen, one the chip may still draw, one to fill */
#define FRAME_TIME 3003     /* of 90000 per second */
#define NO_TIME 0xFFFFFFFF
#define PIECE 2048          /* samples decoded at once, at most */
#define SOUND_ROOM 16384    /* samples waiting to be heard; a power of two */
#define SOUND_BLOCK 1024
#define LOADING_PRIORITY 42
#define PLAYING_PRIORITY 20

/* The real one has one more word than pspdev's header says. */
typedef union { SceMpegRingbuffer it; u32 room[16]; } RingBuffer;

typedef struct {
    u8 *data;
    u32 size;
    int start, packets, given;
    int has_sound;
} Clip;

static volatile int want = -1;
static volatile int held, asleep, busy;
static SceUID thread = -1;

static Image frames[FRAMES];
static volatile int on_screen = -1;     /* a place in frames, or -1 */
static volatile int playing = -1;       /* the game it belongs to */

/* Stereo samples on their way out. The player only moves sound_in, and the
 * thread that plays them only moves sound_out. */
static u32 sound[SOUND_ROOM];
static volatile u32 sound_in, sound_out;
static volatile int sound_drop;

static int cancelled(int game) {
    return want != game || held || asleep || settings.clips == CLIPS_OFF;
}

/* The player's own music goes first. */
static int may_sound(void) {
    return settings.clips == CLIPS_SOUND && (music_track() < 0 || music_paused());
}

/* Plays what is waiting, turning the volume up and down softly. */
static int speaker(SceSize args, void *argp) {
    static s16 out[2][SOUND_BLOCK * 2] __attribute__((aligned(64)));
    int turn = 0, gain = 0;

    (void)args; (void)argp;
    int channel = sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL, SOUND_BLOCK, PSP_AUDIO_FORMAT_STEREO);
    if (channel < 0) return 0;
    for (;;) {
        if (sound_drop && !gain) {
            sound_out = sound_in;
            sound_drop = 0;
        }
        if (sound_in - sound_out < SOUND_BLOCK) {
            if (sound_drop) gain = 0;
            sceKernelDelayThread(5000);
            continue;
        }
        int target = sound_drop || !may_sound() ? 0 : SOUND_BLOCK;
        for (int i = 0; i < SOUND_BLOCK; i++) {
            u32 s = sound[(sound_out + i) % SOUND_ROOM];
            gain += (gain < target) - (gain > target);
            out[turn][i * 2] = (s16)s * gain / SOUND_BLOCK;
            out[turn][i * 2 + 1] = (s16)(s >> 16) * gain / SOUND_BLOCK;
        }
        sound_out += SOUND_BLOCK;
        sceAudioOutputBlocking(channel, PSP_AUDIO_VOLUME_MAX * 3 / 4, out[turn]);
        turn = !turn;
    }
}

static int sound_has_room(void) {
    return !sound_drop && SOUND_ROOM - (sound_in - sound_out) >= PIECE;
}

static void add_sound(const u32 *samples, int count) {
    for (int i = 0; i < count; i++) sound[(sound_in + i) % SOUND_ROOM] = samples[i];
    sound_in += count;
}

/* Gives the decoder more of the file. */
static SceInt32 give(ScePVoid to, SceInt32 count, ScePVoid param) {
    Clip *c = param;

    if (count > c->packets - c->given) count = c->packets - c->given;
    if (count <= 0) return 0;
    memcpy(to, c->data + c->start + c->given * PACKET, count * PACKET);
    c->given += count;
    return count;
}

static int read32(const u8 *b) {
    return b[0] << 24 | b[1] << 16 | b[2] << 8 | b[3];
}

/* Looks at the file's header. Returns 0 for a clip of an icon's size. */
static int open_clip(Clip *c) {
    if (c->size < 2 * PACKET || memcmp(c->data, "PSMF", 4)) return -1;
    c->start = read32(c->data + 8);
    if (c->start < PACKET || (u32)c->start >= c->size) return -1;
    c->packets = (c->size - c->start) / PACKET;

    /* A list of streams, 16 bytes each. Pictures come first. */
    int streams = c->data[0x80] << 8 | c->data[0x81];
    const u8 *first = c->data + 0x82;
    if (streams < 1 || (first[0] & 0xF0) != 0xE0 || first[12] * 16 != ICON_W || first[13] * 16 != ICON_H)
        return -1;
    c->has_sound = streams > 1 && first[16] == 0xBD && first[17] < 0x10;    /* ATRAC3plus */
    return 0;
}

/* The sound that goes with a game when its clip has none. */
typedef struct { void *data; int id; } Tune;

static void open_tune(Tune *t, int game) {
    u32 size;

    t->id = -1;
    if (game_read_picture(&games[game], PICTURE_SOUND, &t->data, &size) < 0) return;
    t->id = sceAtracSetDataAndGetID(t->data, size);
    if (t->id >= 0) sceAtracSetLoopNum(t->id, -1);
}

static void close_tune(Tune *t) {
    if (t->id >= 0) sceAtracReleaseAtracID(t->id);
    free(t->data);
    t->data = NULL;
    t->id = -1;
}

static void play_tune(Tune *t) {
    static u32 samples[PIECE] __attribute__((aligned(64)));
    int count = 0, end = 0, left;

    if (t->id < 0 || !sound_has_room()) return;
    if (sceAtracDecodeData(t->id, (u16 *)samples, &count, &end, &left) < 0) {
        sceAtracReleaseAtracID(t->id);
        t->id = -1;
        return;
    }
    add_sound(samples, count);
    if (end && sceAtracResetPlayPosition(t->id, 0, 0, 0) < 0) {
        sceAtracReleaseAtracID(t->id);
        t->id = -1;
    }
}

/* Plays the clip once. Returns 0 at its end, or when something else is wanted. */
static int play_clip(Clip *c, Tune *tune, int game, int with_sound) {
    static u32 samples[PIECE] __attribute__((aligned(64)));
    RingBuffer ring = { .room = { 0 } };
    SceMpeg mpeg = NULL;
    SceMpegAu picture_au, sound_au;
    SceMpegStream *pictures = NULL, *sounds = NULL;
    void *es = NULL, *sound_es = NULL;
    int result = -1, created = 0;

    c->given = 0;
    int ring_size = sceMpegRingbufferQueryMemSize(RING_PACKETS), size = sceMpegQueryMemSize(0);
    void *ring_memory = memalign(64, ring_size), *memory = memalign(64, size);
    if (!ring_memory || !memory) goto done;
    if (sceMpegRingbufferConstruct(&ring.it, RING_PACKETS, ring_memory, ring_size, give, c) < 0) goto done;
    if (sceMpegCreate(&mpeg, memory, size, &ring.it, FRAME_STRIDE, 0, 0) < 0) goto done;
    created = 1;

    SceInt32 offset;
    SceMpegAvcMode mode = { -1, SCE_MPEG_AVC_FORMAT_5650 };
    sceMpegQueryStreamOffset(&mpeg, c->data, &offset);
    sceMpegAvcDecodeMode(&mpeg, &mode);
    pictures = sceMpegRegistStream(&mpeg, 0, 0);
    es = sceMpegMallocAvcEsBuf(&mpeg);
    if (!pictures || !es || sceMpegInitAu(&mpeg, es, &picture_au) < 0) goto done;
    if (with_sound) {
        SceInt32 es_size, out_size;
        if (sceMpegQueryAtracEsSize(&mpeg, &es_size, &out_size) < 0 || out_size > (int)sizeof(samples) ||
            !(sound_es = memalign(64, es_size))) goto done;
        sounds = sceMpegRegistStream(&mpeg, 1, 0);
        if (!sounds || sceMpegInitAu(&mpeg, sound_es, &sound_au) < 0) goto done;
    }

    SceInt64 begin = 0;
    u32 time = 0, first_time = 0;
    SceInt32 shown = 0, unknown;
    int next = -1, first_sound = 1, waits = 0;
    int back = on_screen < 0 ? 0 : (on_screen + 1) % FRAMES;
    while (!cancelled(game)) {
        int room = sceMpegRingbufferAvailableSize(&ring.it);
        if (room > 0 && c->given < c->packets && sceMpegRingbufferPut(&ring.it, room, room) < 0) goto done;

        if (sounds) {
            if (sound_has_room() && sceMpegGetAtracAu(&mpeg, sounds, &sound_au, &unknown) == 0 &&
                sceMpegAtracDecode(&mpeg, &sound_au, samples, first_sound) == 0) {
                add_sound(samples, PIECE);
                first_sound = 0;
            }
        } else {
            play_tune(tune);
        }

        if (next < 0) {
            if (sceMpegGetAvcAu(&mpeg, pictures, &picture_au, &unknown) == 0) {
                void *to = frames[back].pixels;
                if (sceMpegAvcDecode(&mpeg, &picture_au, FRAME_STRIDE, &to, &shown) < 0) goto done;
                /* Most frames do not say when they are due. */
                if (!begin) {
                    begin = sceKernelGetSystemTimeWide();
                    first_time = picture_au.iPts;
                    time = 0;
                } else if (picture_au.iPts != NO_TIME && first_time != NO_TIME) {
                    time = picture_au.iPts - first_time;
                } else {
                    time += FRAME_TIME;
                }
                if (shown) next = back;
                waits = 0;
                if (!shown) continue;
            } else if (c->given >= c->packets) {
                result = 0;
                goto done;
            } else if (++waits > 500) {
                goto done;
            }
        }
        if (next >= 0 && sceKernelGetSystemTimeWide() - begin >= (SceInt64)time * 100 / 9) {
            on_screen = next;
            playing = game;
            back = (next + 1) % FRAMES;
            next = -1;
            continue;
        }
        sceKernelDelayThread(3000);
    }
    result = 0;

done:
    if (created) {
        if (result == 0) {
            /* Its last picture is not needed, so it may go to any free place. */
            void *to = frames[on_screen < 0 ? 0 : (on_screen + 1) % FRAMES].pixels;
            SceInt32 status;
            sceMpegAvcDecodeStop(&mpeg, FRAME_STRIDE, &to, &status);
        }
        sceMpegFlushAllStream(&mpeg);
        /* Despite pspdev's header, these take the address of the handle too. */
        if (pictures) sceMpegUnRegistStream((SceMpeg)&mpeg, pictures);
        if (sounds) sceMpegUnRegistStream((SceMpeg)&mpeg, sounds);
        if (es) sceMpegFreeAvcEsBuf(&mpeg, es);
        sceMpegDelete(&mpeg);
        sceMpegRingbufferDestruct(&ring.it);
    }
    free(sound_es);
    free(memory);
    free(ring_memory);
    return result;
}

static int get_ready(void) {
    static int tried, result;

    if (tried) return result;
    tried = 1;
    result = -1;
    if (codec_load(PSP_MODULE_AV_AVCODEC) < 0 || codec_load(PSP_MODULE_AV_ATRAC3PLUS) < 0 ||
        codec_load(PSP_MODULE_AV_MPEGBASE) < 0 || sceMpegInit() < 0) return -1;
    for (int i = 0; i < FRAMES; i++) {
        u32 bytes = FRAME_STRIDE * ICON_H * 2;
        void *pixels = memalign(64, bytes);
        if (!pixels) return -1;
        memset(pixels, 0, bytes);
        sceKernelDcacheWritebackInvalidateRange(pixels, bytes);
        frames[i] = (Image){ .w = ICON_W, .h = ICON_H, .tex_w = 512, .tex_h = 128,
                             .stride = FRAME_STRIDE, .is_16bit = 1, .pixels = pixels };
    }
    SceUID t = sceKernelCreateThread("clip sound", speaker, 17, 16 * 1024, THREAD_ATTR_USER, NULL);
    if (t >= 0) sceKernelStartThread(t, 0, NULL);
    result = 0;
    return 0;
}

static void play_game(int game) {
    Clip clip = { 0 };
    Tune tune = { NULL, -1 };
    int with_sound = may_sound();

    if (get_ready() < 0) return;
    if (game_read_picture(&games[game], PICTURE_CLIP, (void **)&clip.data, &clip.size) < 0 ||
        open_clip(&clip) < 0) {
        free(clip.data);
        clip.data = NULL;
    }
    if (with_sound && !clip.has_sound && !cancelled(game)) open_tune(&tune, game);

    sceKernelChangeThreadPriority(thread, PLAYING_PRIORITY);
    while (clip.data && !cancelled(game))
        if (play_clip(&clip, &tune, game, with_sound && clip.has_sound) < 0) break;
    /* Without a clip, or if it fails, there can still be the sound. */
    while (tune.id >= 0 && !cancelled(game)) {
        play_tune(&tune);
        sceKernelDelayThread(10000);
    }
    playing = -1;
    sound_drop = 1;
    sceKernelChangeThreadPriority(thread, LOADING_PRIORITY);
    close_tune(&tune);
    /* The chip may be drawing the last picture, but those are never freed. */
    free(clip.data);
}

static int player(SceSize args, void *argp) {
    int done = -1;          /* this one has played, or has nothing to play */

    (void)args; (void)argp;
    for (;;) {
        int game = want;
        if (game != done) done = -1;
        if (game < 0 || game == done || cancelled(game)) {
            if (game >= 0 && cancelled(game)) done = -1;
            sceKernelDelayThread(20000);
            continue;
        }
        for (int waited = 0; waited < SETTLE && !cancelled(game); waited += 20000)
            sceKernelDelayThread(20000);
        busy = 1;
        if (!cancelled(game)) {
            play_game(game);
            if (!cancelled(game)) done = game;
        }
        busy = 0;
    }
    return 0;
}

void video_want(int game) {
    want = game;
}

const Image *video_frame(int game) {
    int at = on_screen;
    return game == playing && game == want && at >= 0 ? &frames[at] : NULL;
}

void video_start(void) {
    held = 0;
    if (thread >= 0) return;
    thread = sceKernelCreateThread("video", player, LOADING_PRIORITY, 64 * 1024, THREAD_ATTR_USER, NULL);
    if (thread >= 0) sceKernelStartThread(thread, 0, NULL);
}

void video_stop(void) {
    held = 1;
    want = -1;
    while (busy) sceKernelDelayThread(4000);
}

void video_sleep(int now) {
    asleep = now;
    for (int i = 0; now && busy && i < 50; i++) sceKernelDelayThread(4000);
}
