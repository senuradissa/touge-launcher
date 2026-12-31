#include <pspaudio.h>
#include <pspiofilemgr.h>
#include <pspkernel.h>
#include <pspmp3.h>
#include <psputility.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "music.h"
#include "ui.h"

#define MAX_FRAME 1152          /* samples in one MP3 frame, at most */
#define NO_MORE_DATA 0x80671402
#define SEARCH (256 * 1024)     /* how far to look for the start of the music */

Track tracks[MAX_TRACKS];
int track_count;
Folder folders[MAX_FOLDERS];
int folder_count, music_scans;

static u8 stream[64 * 1024] __attribute__((aligned(64)));
static u8 decoded[MAX_FRAME * 4 * 2] __attribute__((aligned(64)));
static s16 out[2][MAX_FRAME * 2] __attribute__((aligned(64)));

/* What the program wants. The player looks at these after every frame. */
static volatile int want = -1;          /* a track, or -1 for silence */
static volatile int request;            /* goes up with every new choice */
static volatile int paused, held;
static volatile int folder;             /* where the next track comes from */
static volatile int asleep, sleeps;     /* sleeps counts every change */
static volatile int start_at;           /* where in the file to begin, or 0 */
static volatile float target = 1, fade_step = 1;

/* What the player is doing. */
static volatile int file_open, position, file_size, seconds;
static int first_frame;                 /* where the music starts in the file */
static int seconds_before;              /* played before the file was held */

static char held_path[256], held_folder[64];
static SceUID thread = -1;

typedef struct { int offset, rate, samples; } Frame;

/* Reads a frame header. Returns the frame's size in bytes, or 0 if it is not one. */
static int parse_frame(const u8 *b, Frame *f) {
    static const short kbits[2][15] = {
        { 0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320 },
        { 0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160 },
    };
    static const int rates[3] = { 44100, 48000, 32000 };
    int version = b[1] >> 3 & 3, layer = b[1] >> 1 & 3, bits = b[2] >> 4, rate = b[2] >> 2 & 3;

    if (b[0] != 0xFF || (b[1] & 0xE0) != 0xE0 || version == 1 || layer != 1 || !bits || bits == 15 ||
        rate == 3) return 0;
    f->rate = rates[rate] >> (version == 3 ? 0 : version == 2 ? 1 : 2);
    f->samples = version == 3 ? 1152 : 576;
    return f->samples / 8 * kbits[version != 3][bits] * 1000 / f->rate + (b[2] >> 1 & 1);
}

static int read_at(int fd, int at, void *to, int size) {
    if (sceIoLseek32(fd, at, PSP_SEEK_SET) < 0) return -1;
    return sceIoRead(fd, to, size);
}

/* Finds the first frame from a place in the file on. Tags with cover pictures
 * come before the music and can be large. */
static int find_frame(int fd, int from, Frame *f) {
    u8 b[10], next[4];
    Frame other;

    if (!from) {
        while (read_at(fd, from, b, 10) == 10 && !memcmp(b, "ID3", 3))
            from += 10 + ((b[6] & 127) << 21 | (b[7] & 127) << 14 | (b[8] & 127) << 7 | (b[9] & 127)) +
                    (b[5] & 0x10 ? 10 : 0);
    }
    for (int base = from; base < from + SEARCH;) {
        int n = read_at(fd, base, stream, 4096);
        if (n < 4) return -1;
        for (int i = 0; i + 4 <= n; i++) {
            int size = parse_frame(stream + i, f);
            if (!size) continue;
            /* Another one right behind it makes it real. */
            if (read_at(fd, base + i + size, next, 4) != 4 || !parse_frame(next, &other) ||
                other.rate != f->rate) continue;
            f->offset = base + i;
            return 0;
        }
        base += n - 3;
    }
    return -1;
}

int sceKernelSetCompiledSdkVersion395(int version);

static int start_decoder(void) {
    static int ready;

    if (ready) return 0;
    /* The decoder takes only 44.1 kHz from programs older than system 3.95. */
    sceKernelSetCompiledSdkVersion395(0x03090510);
    if (sceUtilityLoadModule(PSP_MODULE_AV_AVCODEC) < 0) return -1;
    if (sceUtilityLoadModule(PSP_MODULE_AV_MP3) < 0) {
        sceUtilityUnloadModule(PSP_MODULE_AV_AVCODEC);
        return -1;
    }
    if (sceMp3InitResource() < 0) return -1;
    ready = 1;
    return 0;
}

/* Tops up the decoder's buffer. Returns the bytes added, 0 at the end. */
static int feed(int mp3, int *fd, const char *path) {
    SceUChar8 *to;
    SceInt32 room, from;

    if (sceMp3GetInfoToAddStreamData(mp3, &to, &room, &from) < 0) return -1;
    int n = room > 0 ? read_at(*fd, from, to, room) : 0;
    for (int tries = 0; n < 0 && tries < 20; tries++) {
        /* After the PSP has slept the file has to be opened again. */
        sceIoClose(*fd);
        sceKernelDelayThread(200000);
        *fd = sceIoOpen(path, PSP_O_RDONLY, 0777);
        if (*fd >= 0) n = read_at(*fd, from, to, room);
    }
    if (n < 0) n = 0;
    if (sceMp3NotifyAddStreamData(mp3, n) < 0) return -1;
    position = from + n;
    return n;
}

static void output(const s16 *in, int samples, int channels, float *volume) {
    static int turn;
    s16 *to = out[turn];

    for (int i = 0; i < samples; i++) {
        if (*volume < target) *volume = *volume + fade_step < target ? *volume + fade_step : target;
        if (*volume > target) *volume = *volume - fade_step > target ? *volume - fade_step : target;
        to[i * 2] = in[i * channels] * *volume;
        to[i * 2 + 1] = in[i * channels + channels - 1] * *volume;
    }
    sceAudioSRCOutputBlocking(PSP_AUDIO_VOLUME_MAX, to);
    turn = !turn;
}

/* Plays one track until it ends (1), something else is wanted (0) or it turns out
 * not to work (-1). */
static int play(const char *path, int from, int serial, int naps) {
    Frame frame;
    int result = -1, mp3 = -1, channel = -1;
    float volume = target;

    int fd = sceIoOpen(path, PSP_O_RDONLY, 0777);
    /* The Memory Stick takes a moment to come back after USB or sleep. */
    for (int tries = 0; fd < 0 && from && tries < 20; tries++) {
        sceKernelDelayThread(200000);
        fd = sceIoOpen(path, PSP_O_RDONLY, 0777);
    }
    if (fd < 0) return -1;
    int end = sceIoLseek32(fd, 0, PSP_SEEK_END);
    u8 tag[3];
    if (end > 128 && read_at(fd, end - 128, tag, 3) == 3 && !memcmp(tag, "TAG", 3)) end -= 128;
    file_size = end;
    if (find_frame(fd, from, &frame) < 0) goto done;
    if (!from) first_frame = frame.offset;

    SceMp3InitArg init = { .mp3StreamStart = frame.offset, .mp3StreamEnd = end, .mp3Buf = stream,
                           .mp3BufSize = sizeof(stream), .pcmBuf = decoded, .pcmBufSize = sizeof(decoded) };
    mp3 = sceMp3ReserveMp3Handle(&init);
    if (mp3 < 0 || feed(mp3, &fd, path) <= 0 || sceMp3Init(mp3) < 0) goto done;
    sceMp3SetLoopNum(mp3, 0);
    channel = sceAudioSRCChReserve(frame.samples, frame.rate, 2);
    if (channel < 0) goto done;

    unsigned long long played = 0;
    int failures = 0;
    for (;;) {
        if (serial != request || held || naps != sleeps) { result = 0; break; }
        if (paused) { sceKernelDelayThread(20000); continue; }

        int added = sceMp3CheckStreamDataNeeded(mp3) > 0 ? feed(mp3, &fd, path) : 0;
        s16 *pcm;
        int bytes = sceMp3Decode(mp3, &pcm);
        if (bytes <= 0) {
            /* The end, unless there was more to read. Starting halfway, the first
             * frames can also fail, as they build on ones before them. */
            if ((added > 0 || (bytes < 0 && (unsigned)bytes != NO_MORE_DATA)) && ++failures < 20) continue;
            result = played ? 1 : -1;
            break;
        }
        failures = 0;
        int channels = bytes >= frame.samples * 4 ? 2 : 1;
        int samples = bytes / (2 * channels);
        if (samples < frame.samples) memset((u8 *)pcm + bytes, 0, (frame.samples - samples) * 2 * channels);
        output(pcm, frame.samples, channels, &volume);
        played += samples;
        seconds = seconds_before + (int)(played / frame.rate);
    }

done:
    if (channel >= 0)
        for (int i = 0; i < 50 && sceAudioSRCChRelease() < 0; i++) sceKernelDelayThread(4000);
    if (mp3 >= 0) sceMp3ReleaseMp3Handle(mp3);
    if (fd >= 0) sceIoClose(fd);
    return result;
}

/* The track after this one in the folder that is worth trying, or -1. */
static int following(int track, int step) {
    const Folder *f = &folders[folder];
    int usable = 0, next = track - f->first;

    for (int i = 0; i < f->count; i++) usable += !tracks[f->first + i].unplayable;
    if (!usable) return -1;
    if (settings.shuffle && usable > 1) {
        do next = (sceKernelGetSystemTimeLow() / 7 + rand()) % f->count;
        while (f->first + next == track || tracks[f->first + next].unplayable);
        return f->first + next;
    }
    do next = (next + step + f->count) % f->count;
    while (tracks[f->first + next].unplayable);
    return f->first + next;
}

/* Makes the player go on from what was last heard. Reading is ahead of that. */
static void resume_here(void) {
    seconds_before = seconds;
    start_at = position - (int)sizeof(stream) * 3 / 4;
    if (start_at < first_frame) start_at = first_frame;
}

static int player(SceSize args, void *argp) {
    (void)args; (void)argp;
    for (;;) {
        if (want < 0 || held || asleep) {
            sceKernelDelayThread(20000);
            continue;
        }
        file_open = 1;
        if (held) {             /* asked for just now */
            file_open = 0;
            continue;
        }
        int serial = request, naps = sleeps, track = want, from = start_at;
        start_at = 0;
        if (!from) seconds_before = first_frame = 0;
        seconds = seconds_before;
        position = from;
        int result = start_decoder() < 0 ? -1 : play(tracks[track].path, from, serial, naps);
        file_open = 0;
        if (serial != request || held) continue;
        if (naps != sleeps) {
            resume_here();
        } else if (result < 0 && from) {
            start_at = 0;       /* play it from the top instead */
        } else {
            if (result < 0) tracks[track].unplayable = 1;
            want = following(track, 1);
        }
    }
    return 0;
}

static int by_folder(const void *a, const void *b) {
    const Track *x = a, *y = b;
    if (!x->folder[0] != !y->folder[0]) return x->folder[0] ? -1 : 1;
    int order = strcasecmp(x->folder, y->folder);
    return order ? order : strcasecmp(x->name, y->name);
}

static int add_track(const char *path, const char *name, int name_length, const char *folder_name) {
    Track *t = &tracks[track_count];
    int path_size = strlen(path) + 1;

    if (name_length > 95) name_length = 95;
    t->path = malloc(path_size + name_length + 1 + strlen(folder_name) + 1);
    if (!t->path) return -1;
    t->name = t->path + path_size;
    t->folder = t->name + name_length + 1;
    strcpy(t->path, path);
    memcpy(t->name, name, name_length);
    t->name[name_length] = 0;
    strcpy(t->folder, folder_name);
    t->unplayable = 0;
    track_count++;
    return 0;
}

/* inside is the folder's path within MUSIC. */
static void scan_folder(const char *path, const char *inside, int depth) {
    int dir = sceIoDopen(path);
    SceIoDirent entry;
    char full[256], name[64];

    if (dir < 0) return;
    memset(&entry, 0, sizeof(entry));
    while (track_count < MAX_TRACKS && sceIoDread(dir, &entry) > 0) {
        int length = strlen(entry.d_name);
        if (entry.d_name[0] != '.' &&
            snprintf(full, sizeof(full), "%s/%s", path, entry.d_name) < (int)sizeof(full)) {
            if (FIO_S_ISDIR(entry.d_stat.st_mode)) {
                snprintf(name, sizeof(name), inside[0] ? "%s / %s" : "%s%s", inside, entry.d_name);
                if (depth) scan_folder(full, name, depth - 1);
            } else if (length > 4 && !strcasecmp(entry.d_name + length - 4, ".mp3")) {
                if (add_track(full, entry.d_name, length - 4, inside) < 0) break;
            }
        }
        memset(&entry, 0, sizeof(entry));
    }
    sceIoDclose(dir);
}

void music_scan(void) {
    while (track_count) free(tracks[--track_count].path);
    scan_folder("ms0:/MUSIC", "", 2);
    scan_folder("ms0:/PSP/MUSIC", "", 2);
    qsort(tracks, track_count, sizeof(Track), by_folder);

    folders[0] = (Folder){ "All songs", 0, track_count };
    folder_count = 1;
    for (int i = 0; i < track_count; i++) {
        if (!i || strcasecmp(tracks[i].folder, tracks[i - 1].folder)) {
            if (folder_count == MAX_FOLDERS) break;
            folders[folder_count++] = (Folder){ tracks[i].folder[0] ? tracks[i].folder : "Other songs", i, 0 };
        }
        folders[folder_count - 1].count++;
    }
    music_scans++;
}

void music_play(int track, int from) {
    if (track < 0 || track >= track_count) return;
    if (thread < 0) {
        /* Above everything that draws or loads, so it never stutters. */
        thread = sceKernelCreateThread("music", player, 16, 32 * 1024, THREAD_ATTR_USER, NULL);
        if (thread < 0) return;
        sceKernelStartThread(thread, 0, NULL);
    }
    paused = 0;
    tracks[track].unplayable = 0;
    start_at = 0;
    folder = from;
    want = track;
    request++;
}

void music_pause(void) {
    paused = !paused;
}

void music_skip(int step) {
    if (want >= 0) music_play(following(want, step), folder);
}

int music_track(void) { return want; }
int music_folder(void) { return folder; }
int music_paused(void) { return paused; }
int music_seconds(void) { return seconds; }

float music_progress(void) {
    return file_size > 0 ? clamp((float)position / file_size, 0, 1) : 0;
}

void music_fade(int down, float length) {
    fade_step = 1 / (length * 44100);
    target = down ? 0 : 1;
}

void music_hold(void) {
    held = 1;
    while (file_open) sceKernelDelayThread(4000);
    held_path[0] = 0;
    if (want < 0) return;
    /* The lists may be different afterwards, so remember names. */
    strcpy(held_path, tracks[want].path);
    snprintf(held_folder, sizeof(held_folder), "%s", folders[folder].name);
    resume_here();
}

void music_release(void) {
    int found = -1;

    for (int i = 0; held_path[0] && i < track_count; i++)
        if (!strcmp(tracks[i].path, held_path)) found = i;
    if (held_path[0]) {
        folder = 0;
        for (int i = 0; i < folder_count; i++)
            if (!strcmp(folders[i].name, held_folder)) folder = i;
    }
    want = found;
    target = 1;
    held = 0;
}

void music_sleep(int now) {
    asleep = now;
    sleeps++;
    for (int i = 0; now && file_open && i < 50; i++) sceKernelDelayThread(4000);
}
