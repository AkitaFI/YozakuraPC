#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <mmsystem.h>
#else
#if defined(__linux__) && !defined(_DEFAULT_SOURCE)
#define _DEFAULT_SOURCE
#endif
#if defined(__APPLE__)
#define MA_NO_RUNTIME_LINKING
#define MA_ENABLE_ONLY_SPECIFIC_BACKENDS
#define MA_ENABLE_COREAUDIO
#endif
/* Only use miniaudio's device layer. The game mixes its own embedded WAVs. */
#define MA_NO_NULL
#define MA_NO_DECODING
#define MA_NO_ENCODING
#define MA_NO_RESOURCE_MANAGER
#define MA_NO_NODE_GRAPH
#define MA_NO_ENGINE
#define MA_NO_GENERATION
#define MINIAUDIO_IMPLEMENTATION
#include "external/miniaudio.h"
#include <pthread.h>
#include <stdlib.h>
#endif
#include <math.h>
#include <stdint.h>
#include <string.h>
#include "mixer.h"

enum {
    RATE = 44100, BLOCK = 441, QUEUE = 3,
    SLOTS = 82, EFFECTS = 10, VOICES = 3
};

typedef struct {
    const unsigned char *pcm;
    unsigned frames, channels, rate;
    int bus;
} Clip;

typedef struct {
    Clip clip;
    unsigned frame, fraction;
    float envelope;
    int fading;
} Track;

typedef struct {
    float master, gain[BUS_COUNT];
    int duck, range;
} Levels;

/* The audio thread never touches the file system or allocates memory.
   Replacing a bank entry leaves the already playing clip valid. */
#if defined(_WIN32)
static SRWLOCK mix_lock = SRWLOCK_INIT;
static void lock_mix(void) { AcquireSRWLockExclusive(&mix_lock); }
static void unlock_mix(void) { ReleaseSRWLockExclusive(&mix_lock); }
#else
static pthread_mutex_t mix_lock = PTHREAD_MUTEX_INITIALIZER;
static void lock_mix(void) { pthread_mutex_lock(&mix_lock); }
static void unlock_mix(void) { pthread_mutex_unlock(&mix_lock); }
#endif
static Clip bank[SLOTS];
static Track score, ambience, effects[EFFECTS], voices[VOICES];
static unsigned next_effect;
static Levels levels;
static Levels current;
static float bed_gain = 1.0f, peak, compression = 1.0f;

static unsigned u16(const unsigned char *p) {
    return (unsigned)p[0] | ((unsigned)p[1] << 8);
}

static unsigned u32(const unsigned char *p) {
    return u16(p) | (u16(p + 2) << 16);
}

static Clip read_wav(const unsigned char *data, int len) {
    Clip clip = {0};
    if (!data || len < 12 || memcmp(data, "RIFF", 4) || memcmp(data + 8, "WAVE", 4))
        return clip;
    unsigned riff = u32(data + 4);
    if (riff < 4 || riff > (unsigned)len - 8) return clip;
    const unsigned char *fmt = NULL, *samples = NULL;
    unsigned size = 0, end = riff + 8;
    for (unsigned pos = 12; pos + 8 <= end;) {
        const unsigned char *tag = data + pos;
        unsigned n = u32(tag + 4);
        pos += 8;
        if (n > end - pos) return clip;
        if (!memcmp(tag, "fmt ", 4) && n >= 16) fmt = data + pos;
        if (!memcmp(tag, "data", 4) && n) {
            samples = data + pos;
            size = n;
        }
        if (fmt && samples) break;
        pos += n + (n & 1u); /* RIFF chunks are word-aligned, e.g. LIST/INFO. */
    }
    if (!fmt || !samples || u16(fmt) != 1 /* PCM */ || u16(fmt + 14) != 16)
        return clip;
    unsigned channels = u16(fmt + 2), rate = u32(fmt + 4);
    if ((channels != 1 && channels != 2) || rate < 8000 || rate > 192000 ||
        u16(fmt + 12) != channels * 2 || size % (channels * 2)) return clip;
    clip.frames = size / (channels * 2);
    clip.channels = channels;
    clip.rate = rate;
    clip.pcm = samples;
    return clip;
}

void mix_load(int slot, int bus, const unsigned char *data, int len) {
    if ((unsigned)slot >= SLOTS || (unsigned)bus >= BUS_COUNT) return;
    Clip clip = read_wav(data, len);
    clip.bus = bus;
    lock_mix();
    bank[slot] = clip;
    unlock_mix();
}

static void fade_voices(void) {
    for (int i = 0; i < VOICES; ++i) voices[i].fading = 1;
}

void mix_stop_effect(int slot) {
    if ((unsigned)slot >= SLOTS) return;
    lock_mix();
    for (int i = 0; i < EFFECTS; ++i)
        if (effects[i].clip.pcm == bank[slot].pcm) effects[i].fading = 1;
    unlock_mix();
}

void mix_stop_voice(void) {
    lock_mix();
    fade_voices();
    unlock_mix();
}

void mix_play(int slot) {
    if ((unsigned)slot >= SLOTS) return;
    lock_mix();
    if (bank[slot].pcm) {
        Track t = {0};
        t.clip = bank[slot];
        int bus = t.clip.bus;
        if (bus == MUSIC || bus == AMBIENCE) {
            Track *loop = bus == MUSIC ? &score : &ambience;
            if (loop->clip.pcm != t.clip.pcm) *loop = t;
        } else if (bus != MENU_VOICE && bus != SCENE_VOICE) {
            t.envelope = 1.0f;
            effects[next_effect++ % EFFECTS] = t;
        } else {
            fade_voices();
            /* Keep a short tail even during rapid keyboard navigation. */
            int index = 0;
            for (int i = 0; i < VOICES; ++i) {
                if (!voices[i].clip.pcm) { index = i; break; }
                if (voices[i].envelope < voices[index].envelope) index = i;
            }
            voices[index] = t;
        }
    }
    unlock_mix();
}

static float level(float x) {
    return x > 0.0f ? (x < 1.0f ? x : 1.0f) : 0.0f;
}

void mix_levels(float master, const float gains[BUS_COUNT], int duck, int range) {
    Levels next = {level(master), {0}, duck != 0, range >= 0 && range <= 2 ? range : 0};
    for (int i = 0; i < BUS_COUNT; ++i) next.gain[i] = level(gains[i]);
    lock_mix();
    levels = next;
    unlock_mix();
}

/* Read little-endian PCM without requiring alignment of Rust's include_bytes! data. */
static float sample(const unsigned char *p) {
    int16_t s;
    memcpy(&s, p, 2);
    return (float)s * (1.0f / 32768.0f);
}

static void add(Track *t, float gain, int loop, float *left, float *right) {
    const Clip *c = &t->clip;
    if (!c->pcm) return;
    unsigned stride = 2 * c->channels;
    const unsigned char *p = c->pcm + t->frame * stride;
    float l = sample(p), r = c->channels == 1 ? l : sample(p + 2);
    if (t->fraction) {
        const unsigned char *q = t->frame + 1 < c->frames ? p + stride : (loop ? c->pcm : p);
        float f = (float)t->fraction / RATE;
        l += (sample(q) - l) * f;
        r = c->channels == 1 ? l : r + (sample(q + 2) - r) * f;
    }
    *left += l * gain;
    *right += r * gain;
    /* Use a rational phase accumulator so long loops don't drift. */
    t->fraction += c->rate;
    t->frame += t->fraction / RATE;
    t->fraction %= RATE;
    if (t->frame >= c->frames) {
        if (loop) t->frame %= c->frames;
        else t->clip.pcm = NULL;
    }
}

static int16_t output(float x) {
    /* Soft knee above -0.9 dBFS, no hard clipping when UI sounds overlap. */
    float a = fabsf(x);
    if (a > 0.9f) {
        a = 1.0f - 0.1f / (1.0f + 10.0f * (a - 0.9f));
        x = x < 0.0f ? -a : a;
    }
    return (int16_t)(x * 32767.0f);
}

/* Also used by the offline mix check with no output device open. */
void mix_render(int16_t *dst, unsigned frames) {
    lock_mix();
    /* Linear ramps over one buffer (normally 10 ms) also guarantee absolute silence at volume 0. */
    const Levels start = current;
    for (unsigned frame = 0; frame < frames; ++frame) {
        float f = (float)(frame + 1) / frames;
        float master = start.master + f * (levels.master - start.master);
        float gains[BUS_COUNT];
        for (int i = 0; i < BUS_COUNT; ++i)
            gains[i] = start.gain[i] + f * (levels.gain[i] - start.gain[i]);
        float l = 0.0f, r = 0.0f;
        int speaking = 0;
        for (int i = 0; i < VOICES; ++i) {
            Track *v = &voices[i];
            if (!v->clip.pcm) continue;
            float voice = gains[v->clip.bus];
            if (v->fading) {
                v->envelope -= 1.0f / (RATE * 0.018f);
                if (v->envelope <= 0.0f) { v->clip.pcm = NULL; continue; }
            } else {
                v->envelope = level(v->envelope + 1.0f / (RATE * 0.006f));
                speaking |= voice > 0.001f;
            }
            add(v, voice * v->envelope, 0, &l, &r);
        }
        int duck = speaking && levels.duck;
        float target = duck ? 0.30f : 1.0f;
        bed_gain += (target - bed_gain) / (RATE * (duck ? 0.025f : 0.20f));
        add(&score, gains[MUSIC] * bed_gain, 1, &l, &r);
        add(&ambience, gains[AMBIENCE], 1, &l, &r);
        for (int i = 0; i < EFFECTS; ++i) {
            Track *e = &effects[i];
            if (!e->clip.pcm) continue;
            if (e->fading && (e->envelope -= 1.0f/441.0f) <= 0.0f) {
                e->clip.pcm = NULL;
                continue;
            }
            add(e, gains[e->clip.bus] * e->envelope, 0, &l, &r);
        }

        /* Linked stereo detector. Night raises quieter passages and compresses
           peaks; wide retains the original dynamics with extra headroom. */
        float magnitude = fmaxf(fabsf(l), fabsf(r));
        peak = fmaxf(magnitude, peak * 0.99985f);
        float wanted = 0.86f;
        if (levels.range == 1)
            wanted = peak < 0.20f ? 1.45f : 0.25f + 0.24f / peak;
        else if (levels.range == 0)
            wanted = peak < 0.75f ? 1.0f : 0.40f + 0.45f / peak;
        compression += (wanted - compression) * (wanted < compression ? 0.012f : 0.001f);
        float gain = master * compression;
        *dst++ = output(l * gain);
        *dst++ = output(r * gain);
    }
    current = levels;
    unlock_mix();
}

static void copy_name(char *out, int size, const char *utf8) {
    size_t n = strlen(utf8);
    if (n >= (size_t)size) {
        n = (size_t)size - 1;
        while (n > 0 && (utf8[n] & 0xc0) == 0x80) --n;
    }
    memcpy(out, utf8, n);
    out[n] = 0;
}

#if defined(_WIN32)
int mix_count(void) {
    return (int)waveOutGetNumDevs();
}

void mix_name(int device, char *out, int size) {
    if (!out || size <= 0) return;
    out[0] = 0;
    WAVEOUTCAPSW caps;
    const wchar_t *name = L"Системное устройство";
    if (device != 0) {
        if (device < 1 || device > mix_count() ||
            waveOutGetDevCapsW((UINT_PTR)(device - 1), &caps, sizeof(caps)) != MMSYSERR_NOERROR)
            return;
        caps.szPname[MAXPNAMELEN - 1] = 0;
        name = caps.szPname;
    }
    char utf8[MAXPNAMELEN * 4 + 1];
    int n = WideCharToMultiByte(CP_UTF8, 0, name, -1, utf8, sizeof(utf8), NULL, NULL);
    if (n) copy_name(out, size, utf8);
}

/* The device lifetime is separate from the bank and playback cursors. */
typedef struct {
    int id, prepared;
    HWAVEOUT out;
    HANDLE thread, start, stop, ready;
    WAVEHDR headers[QUEUE];
    int16_t samples[QUEUE][BLOCK * 2];
} Endpoint;

static Endpoint *active;
static SRWLOCK device_lock = SRWLOCK_INIT;

static DWORD WINAPI pump(void *context) {
    Endpoint *e = context;
    HANDLE events[2] = {e->stop, e->ready};
    WaitForSingleObject(e->start, INFINITE);
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
    int i = 0;
    do {
        /* An event can represent several completions. Refill in FIFO order. */
        for (int n = 0; n < QUEUE; ++n) {
            WAVEHDR *h = &e->headers[i];
            if (h->dwFlags & WHDR_INQUEUE) break;
            mix_render(e->samples[i], BLOCK);
            if (waveOutWrite(e->out, h, sizeof(*h)) != MMSYSERR_NOERROR) return 1;
            i = (i + 1) % QUEUE;
        }
    } while (WaitForMultipleObjects(2, events, FALSE, INFINITE) == WAIT_OBJECT_0 + 1);
    return 0;
}

static void shutdown_endpoint(Endpoint *e) {
    if (!e) return;
    if (e->thread) {
        SetEvent(e->stop);
        WaitForSingleObject(e->thread, INFINITE);
        CloseHandle(e->thread);
    }
    if (e->out) {
        waveOutReset(e->out);
        for (int i = 0; i < e->prepared; ++i)
            waveOutUnprepareHeader(e->out, &e->headers[i], sizeof(WAVEHDR));
        waveOutClose(e->out);
    }
    if (e->ready) CloseHandle(e->ready);
    if (e->stop) CloseHandle(e->stop);
    if (e->start) CloseHandle(e->start);
    HeapFree(GetProcessHeap(), 0, e);
}

static Endpoint *prepare_endpoint(int id) {
    WAVEFORMATEX format = {WAVE_FORMAT_PCM, 2, RATE, RATE * 4, 4, 16, 0};
    UINT index = id == 0 ? WAVE_MAPPER : (UINT)(id - 1);
    Endpoint *e = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*e));
    if (!e) return NULL;
    e->id = id;
    e->ready = CreateEventW(NULL, FALSE, FALSE, NULL);
    e->stop = CreateEventW(NULL, TRUE, FALSE, NULL);
    e->start = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (!e->ready || !e->stop || !e->start) goto fail;
    if (waveOutOpen(&e->out, index, &format, (DWORD_PTR)e->ready, 0,
                    CALLBACK_EVENT) != MMSYSERR_NOERROR) goto fail;
    for (int i = 0; i < QUEUE; ++i) {
        WAVEHDR *h = &e->headers[i];
        h->lpData = (LPSTR)e->samples[i];
        h->dwBufferLength = sizeof(e->samples[i]);
        if (waveOutPrepareHeader(e->out, h, sizeof(*h)) != MMSYSERR_NOERROR) goto fail;
        ++e->prepared;
    }
    e->thread = CreateThread(NULL, 0, pump, e, 0, NULL);
    if (e->thread) return e;
fail:
    shutdown_endpoint(e);
    return NULL;
}

int mix_open(int device) {
    if (device < 0 || device > mix_count()) return 0;
    AcquireSRWLockExclusive(&device_lock);
    if (active && active->id == device && WaitForSingleObject(active->thread, 0) == WAIT_TIMEOUT) {
        ReleaseSRWLockExclusive(&device_lock);
        return 1;
    }
    /* Leave a working device alone if the requested one cannot be opened. */
    Endpoint *next = prepare_endpoint(device);
    if (next) {
        shutdown_endpoint(active);
        active = next;
        SetEvent(active->start);
    }
    ReleaseSRWLockExclusive(&device_lock);
    return next != NULL;
}

void mix_close(void) {
    AcquireSRWLockExclusive(&device_lock);
    shutdown_endpoint(active);
    active = NULL;
    ReleaseSRWLockExclusive(&device_lock);
}

#else
/* Enumerate once so menu indices remain stable. miniaudio owns the list until
   the next enumeration or context shutdown. Default output does not require
   enumeration to succeed. Device operations stay on the UI thread. */
static ma_context context;
static ma_device_info *outputs;
static ma_uint32 output_count;
static int context_ready;
static ma_device *active;
static int active_id;

static int init_context(void) {
    if (context_ready) return 1;
    ma_context_config cfg = ma_context_config_init();
    cfg.pulse.pApplicationName = "Mission: Yozakura Family";
    if (ma_context_init(NULL, 0, &cfg, &context) != MA_SUCCESS) return 0;
    context_ready = 1;
    if (ma_context_get_devices(&context, &outputs, &output_count, NULL, NULL) != MA_SUCCESS) {
        outputs = NULL;
        output_count = 0;
    }
    return 1;
}

int mix_count(void) {
    return init_context() ? (int)output_count : 0;
}

void mix_name(int device, char *out, int size) {
    if (!out || size <= 0) return;
    out[0] = 0;
    if (device == 0) copy_name(out, size, "Системное устройство");
    else if (device > 0 && device <= mix_count()) copy_name(out, size, outputs[device - 1].name);
}

static void pump(ma_device *device, void *output_buffer, const void *input, ma_uint32 frames) {
    (void)device;
    (void)input;
    mix_render((int16_t *)output_buffer, frames);
}

static void shutdown_endpoint(ma_device *device) {
    if (!device) return;
    ma_device_uninit(device);
    free(device);
}

int mix_open(int device) {
    if (device < 0 || !init_context() || (ma_uint32)device > output_count) return 0;
    if (active && active_id == device && ma_device_is_started(active)) return 1;

    ma_device_config cfg = ma_device_config_init(ma_device_type_playback);
    cfg.playback.pDeviceID = device ? &outputs[device - 1].id : NULL;
    cfg.playback.format = ma_format_s16;
    cfg.playback.channels = 2;
    cfg.sampleRate = RATE;
    cfg.periodSizeInFrames = BLOCK;
    cfg.periods = QUEUE;
    cfg.dataCallback = pump;

    ma_device *next = malloc(sizeof(*next));
    if (!next) return 0;
    if (ma_device_init(&context, &cfg, next) != MA_SUCCESS) {
        free(next);
        return 0;
    }
    /* Don't let two callbacks advance the same music and voice cursors. */
    if (active && ma_device_is_started(active) && ma_device_stop(active) != MA_SUCCESS) {
        shutdown_endpoint(next);
        return 0;
    }
    if (ma_device_start(next) != MA_SUCCESS) {
        shutdown_endpoint(next);
        if (active) ma_device_start(active);
        return 0;
    }
    shutdown_endpoint(active);
    active = next;
    active_id = device;
    return 1;
}

void mix_close(void) {
    shutdown_endpoint(active);
    active = NULL;
    if (context_ready) ma_context_uninit(&context);
    context_ready = 0;
    outputs = NULL;
    output_count = 0;
}
#endif
