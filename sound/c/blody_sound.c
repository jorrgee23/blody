#define MA_NO_DECODING
#define MA_NO_ENCODING
#define MA_NO_GENERATION
#define MA_NO_ENGINE
#define MA_NO_NODE_GRAPH
#define MA_NO_RESOURCE_MANAGER
#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"
#include "opus.h"

#include <math.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#ifndef BL_PI
#define BL_PI 3.14159265358979323846f
#endif

#define BL_SAMPLE_RATE 44100
#define BL_CHANNELS 2
#define BL_EQ_BANDS 8
#define BL_XFADE_MAX_FRAMES (BL_SAMPLE_RATE * 4)

static const float BL_EQ_FREQS[BL_EQ_BANDS] = {
    60.0f, 150.0f, 400.0f, 1000.0f, 2500.0f, 6000.0f, 12000.0f, 16000.0f
};

typedef struct BlBiquad {
    float b0, b1, b2;
    float a1, a2;
    float z1, z2;
} BlBiquad;

static void biquad_set_identity(BlBiquad *f) {
    f->b0 = 1.0f;
    f->b1 = 0.0f;
    f->b2 = 0.0f;
    f->a1 = 0.0f;
    f->a2 = 0.0f;
}

static void biquad_reset(BlBiquad *f) {
    f->z1 = 0.0f;
    f->z2 = 0.0f;
}

static void biquad_config(BlBiquad *f, int band, float freq, float gain_db, float sample_rate) {
    if (fabsf(gain_db) < 0.05f) {
        biquad_set_identity(f);
        return;
    }
    if (gain_db > 12.0f) gain_db = 12.0f;
    if (gain_db < -12.0f) gain_db = -12.0f;

    float A = powf(10.0f, gain_db / 40.0f);
    float w0 = 2.0f * BL_PI * (freq / sample_rate);
    float cos_w0 = cosf(w0);
    float sin_w0 = sinf(w0);
    float b0, b1, b2, a0, a1, a2;

    if (band == 0) {
        /* Low-shelf (S = 1.0, Q = 1 / sqrt(2)) */
        float q = 0.70710678f;
        float alpha = sin_w0 / (2.0f * q);
        float sq = 2.0f * sqrtf(A) * alpha;
        b0 = A * ((A + 1.0f) - (A - 1.0f) * cos_w0 + sq);
        b1 = 2.0f * A * ((A - 1.0f) - (A + 1.0f) * cos_w0);
        b2 = A * ((A + 1.0f) - (A - 1.0f) * cos_w0 - sq);
        a0 = (A + 1.0f) + (A - 1.0f) * cos_w0 + sq;
        a1 = -2.0f * ((A - 1.0f) + (A + 1.0f) * cos_w0);
        a2 = (A + 1.0f) + (A - 1.0f) * cos_w0 - sq;
    } else if (band == BL_EQ_BANDS - 1) {
        /* High-shelf (S = 1.0, Q = 1 / sqrt(2)) */
        float q = 0.70710678f;
        float alpha = sin_w0 / (2.0f * q);
        float sq = 2.0f * sqrtf(A) * alpha;
        b0 = A * ((A + 1.0f) + (A - 1.0f) * cos_w0 + sq);
        b1 = -2.0f * A * ((A - 1.0f) + (A + 1.0f) * cos_w0);
        b2 = A * ((A + 1.0f) + (A - 1.0f) * cos_w0 - sq);
        a0 = (A + 1.0f) - (A - 1.0f) * cos_w0 + sq;
        a1 = 2.0f * ((A - 1.0f) - (A + 1.0f) * cos_w0);
        a2 = (A + 1.0f) - (A - 1.0f) * cos_w0 - sq;
    } else {
        /* Peaking EQ (Q = 1.1) */
        float q = 1.1f;
        float alpha = sin_w0 / (2.0f * q);
        b0 = 1.0f + alpha * A;
        b1 = -2.0f * cos_w0;
        b2 = 1.0f - alpha * A;
        a0 = 1.0f + alpha / A;
        a1 = -2.0f * cos_w0;
        a2 = 1.0f - alpha / A;
    }

    float inv_a0 = 1.0f / a0;
    f->b0 = b0 * inv_a0;
    f->b1 = b1 * inv_a0;
    f->b2 = b2 * inv_a0;
    f->a1 = a1 * inv_a0;
    f->a2 = a2 * inv_a0;
}

static inline float biquad_step(BlBiquad *f, float x) {
    float y = f->b0 * x + f->z1;
    f->z1 = f->b1 * x - f->a1 * y + f->z2;
    f->z2 = f->b2 * x - f->a2 * y;
    return y;
}

static inline float soft_clip(float s) {
    float a = fabsf(s);
    if (a > 0.92f) {
        return copysignf(0.92f + 0.08f * tanhf((a - 0.92f) / 0.08f), s);
    }
    return s;
}

typedef struct BlSpeaker {
    ma_device device;
    float *ring;
    uint32_t capacity_frames; /* power of 2 */
    uint32_t mask;
    _Atomic uint64_t read_pos;
    _Atomic uint64_t write_pos;
    _Atomic uint64_t heard_frames;
    _Atomic uint32_t paused;
    _Atomic uint32_t volume_bits; /* float stored as u32 */
    _Atomic uint32_t eq_enabled;
    _Atomic int32_t eq_gain_mdb[BL_EQ_BANDS];
    _Atomic uint32_t eq_gen;
    _Atomic uint32_t eq_reset_state;
    uint32_t applied_eq_gen;
    int eq_active;
    BlBiquad eq_l[BL_EQ_BANDS];
    BlBiquad eq_r[BL_EQ_BANDS];
    _Atomic uint32_t xfade_lock;
    float *xfade_buf;
    uint32_t xfade_len;
    uint32_t xfade_pos;
    uint32_t xfade_total;
    int xfade_active;
    int device_started;
} BlSpeaker;

static inline void xfade_lock_acquire(BlSpeaker *sp) {
    while (atomic_exchange_explicit(&sp->xfade_lock, 1, memory_order_acquire) != 0) {
    }
}

static inline void xfade_lock_release(BlSpeaker *sp) {
    atomic_store_explicit(&sp->xfade_lock, 0, memory_order_release);
}

static float load_volume(BlSpeaker *sp) {
    uint32_t bits = atomic_load_explicit(&sp->volume_bits, memory_order_relaxed);
    float v = 1.0f;
    memcpy(&v, &bits, sizeof(float));
    return v;
}

static void store_volume(BlSpeaker *sp, float v) {
    if (v < 0.0f) v = 0.0f;
    if (v > 2.0f) v = 2.0f;
    uint32_t bits = 0;
    memcpy(&bits, &v, sizeof(float));
    atomic_store_explicit(&sp->volume_bits, bits, memory_order_relaxed);
}

static void data_callback(ma_device *pDevice, void *pOutput, const void *pInput, ma_uint32 frameCount) {
    (void)pInput;
    BlSpeaker *sp = (BlSpeaker *)pDevice->pUserData;
    float *out = (float *)pOutput;
    if (!sp || atomic_load_explicit(&sp->paused, memory_order_acquire)) {
        memset(out, 0, (size_t)frameCount * BL_CHANNELS * sizeof(float));
        return;
    }

    xfade_lock_acquire(sp);
    uint64_t r = atomic_load_explicit(&sp->read_pos, memory_order_relaxed);
    uint64_t w = atomic_load_explicit(&sp->write_pos, memory_order_acquire);
    uint64_t avail = (w >= r) ? (w - r) : 0;
    uint32_t to_read = (avail < (uint64_t)frameCount) ? (uint32_t)avail : frameCount;
    float vol = load_volume(sp);

    if (atomic_exchange_explicit(&sp->eq_reset_state, 0, memory_order_acquire)) {
        for (int b = 0; b < BL_EQ_BANDS; b++) {
            biquad_reset(&sp->eq_l[b]);
            biquad_reset(&sp->eq_r[b]);
        }
    }

    uint32_t gen = atomic_load_explicit(&sp->eq_gen, memory_order_acquire);
    if (gen != sp->applied_eq_gen) {
        uint32_t enabled = atomic_load_explicit(&sp->eq_enabled, memory_order_relaxed);
        int any_nz = 0;
        for (int b = 0; b < BL_EQ_BANDS; b++) {
            float db = (float)atomic_load_explicit(&sp->eq_gain_mdb[b], memory_order_relaxed) * 0.001f;
            if (fabsf(db) >= 0.05f) any_nz = 1;
            biquad_config(&sp->eq_l[b], b, BL_EQ_FREQS[b], db, (float)BL_SAMPLE_RATE);
            biquad_config(&sp->eq_r[b], b, BL_EQ_FREQS[b], db, (float)BL_SAMPLE_RATE);
        }
        sp->eq_active = (enabled && any_nz) ? 1 : 0;
        sp->applied_eq_gen = gen;
    }

    if (sp->xfade_active) {
        uint32_t total = sp->xfade_total;
        for (uint32_t i = 0; i < frameCount; i++) {
            float new_l = 0.0f;
            float new_r = 0.0f;
            if (i < to_read) {
                uint32_t idx = (uint32_t)((r + i) & sp->mask) * BL_CHANNELS;
                new_l = sp->ring[idx + 0];
                new_r = sp->ring[idx + 1];
            }
            float sl = new_l;
            float sr = new_r;
            if (sp->xfade_active) {
                float old_l = 0.0f;
                float old_r = 0.0f;
                if (sp->xfade_buf && sp->xfade_pos < sp->xfade_len) {
                    uint32_t xidx = sp->xfade_pos * BL_CHANNELS;
                    old_l = sp->xfade_buf[xidx + 0];
                    old_r = sp->xfade_buf[xidx + 1];
                }
                float t = (total > 0) ? ((float)sp->xfade_pos / (float)total) : 1.0f;
                if (t < 0.0f) t = 0.0f;
                if (t > 1.0f) t = 1.0f;
                float g_out = cosf(t * (BL_PI * 0.5f));
                float g_in = sinf(t * (BL_PI * 0.5f));
                sl = old_l * g_out + new_l * g_in;
                sr = old_r * g_out + new_r * g_in;
                sp->xfade_pos++;
                if (sp->xfade_pos >= total) {
                    sp->xfade_active = 0;
                }
            }
            if (sp->eq_active) {
                for (int b = 0; b < BL_EQ_BANDS; b++) {
                    sl = biquad_step(&sp->eq_l[b], sl);
                    sr = biquad_step(&sp->eq_r[b], sr);
                }
            }
            out[i * BL_CHANNELS + 0] = soft_clip(sl) * vol;
            out[i * BL_CHANNELS + 1] = soft_clip(sr) * vol;
        }
    } else if (sp->eq_active) {
        for (uint32_t i = 0; i < to_read; i++) {
            uint32_t idx = (uint32_t)((r + i) & sp->mask) * BL_CHANNELS;
            float sl = sp->ring[idx + 0];
            float sr = sp->ring[idx + 1];
            for (int b = 0; b < BL_EQ_BANDS; b++) {
                sl = biquad_step(&sp->eq_l[b], sl);
                sr = biquad_step(&sp->eq_r[b], sr);
            }
            out[i * BL_CHANNELS + 0] = soft_clip(sl) * vol;
            out[i * BL_CHANNELS + 1] = soft_clip(sr) * vol;
        }
        if (to_read < frameCount) {
            memset(out + (size_t)to_read * BL_CHANNELS, 0, (size_t)(frameCount - to_read) * BL_CHANNELS * sizeof(float));
        }
    } else {
        for (uint32_t i = 0; i < to_read; i++) {
            uint32_t idx = (uint32_t)((r + i) & sp->mask) * BL_CHANNELS;
            out[i * BL_CHANNELS + 0] = sp->ring[idx + 0] * vol;
            out[i * BL_CHANNELS + 1] = sp->ring[idx + 1] * vol;
        }
        if (to_read < frameCount) {
            memset(out + (size_t)to_read * BL_CHANNELS, 0, (size_t)(frameCount - to_read) * BL_CHANNELS * sizeof(float));
        }
    }

    atomic_store_explicit(&sp->read_pos, r + to_read, memory_order_release);
    atomic_fetch_add_explicit(&sp->heard_frames, to_read, memory_order_relaxed);
    xfade_lock_release(sp);
}

uint64_t bl_sound_open(uint32_t buffer_frames) {
    uint32_t cap = 4096;
    while (cap < buffer_frames && cap < (1u << 20)) {
        cap <<= 1;
    }
    BlSpeaker *sp = (BlSpeaker *)calloc(1, sizeof(BlSpeaker));
    if (!sp) return 0;

    sp->ring = (float *)calloc((size_t)cap * BL_CHANNELS, sizeof(float));
    if (!sp->ring) {
        free(sp);
        return 0;
    }
    sp->capacity_frames = cap;
    sp->mask = cap - 1;
    atomic_init(&sp->read_pos, 0);
    atomic_init(&sp->write_pos, 0);
    atomic_init(&sp->heard_frames, 0);
    atomic_init(&sp->paused, 1);
    atomic_init(&sp->eq_enabled, 1);
    atomic_init(&sp->eq_gen, 1);
    atomic_init(&sp->eq_reset_state, 0);
    atomic_init(&sp->xfade_lock, 0);
    sp->xfade_buf = NULL;
    sp->xfade_len = 0;
    sp->xfade_pos = 0;
    sp->xfade_total = 0;
    sp->xfade_active = 0;
    sp->applied_eq_gen = 1;
    sp->eq_active = 0;
    for (int b = 0; b < BL_EQ_BANDS; b++) {
        atomic_init(&sp->eq_gain_mdb[b], 0);
        biquad_set_identity(&sp->eq_l[b]);
        biquad_reset(&sp->eq_l[b]);
        biquad_set_identity(&sp->eq_r[b]);
        biquad_reset(&sp->eq_r[b]);
    }
    store_volume(sp, 0.85f);

    ma_device_config cfg = ma_device_config_init(ma_device_type_playback);
    cfg.playback.format = ma_format_f32;
    cfg.playback.channels = BL_CHANNELS;
    cfg.sampleRate = BL_SAMPLE_RATE;
    cfg.dataCallback = data_callback;
    cfg.pUserData = sp;

    if (ma_device_init(NULL, &cfg, &sp->device) != MA_SUCCESS) {
        free(sp->ring);
        free(sp);
        return 0;
    }
    if (ma_device_start(&sp->device) != MA_SUCCESS) {
        ma_device_uninit(&sp->device);
        free(sp->ring);
        free(sp);
        return 0;
    }
    sp->device_started = 1;
    return (uint64_t)(uintptr_t)sp;
}

uint64_t bl_sound_write(uint64_t handle, const float *samples, size_t sample_count) {
    BlSpeaker *sp = (BlSpeaker *)(uintptr_t)handle;
    if (!sp || !samples || sample_count < BL_CHANNELS) return 0;

    uint64_t frames_in = (uint64_t)(sample_count / BL_CHANNELS);
    uint64_t w = atomic_load_explicit(&sp->write_pos, memory_order_relaxed);
    uint64_t r = atomic_load_explicit(&sp->read_pos, memory_order_acquire);
    uint64_t used = (w >= r) ? (w - r) : 0;
    uint64_t free_frames = (used < sp->capacity_frames) ? (sp->capacity_frames - used) : 0;
    uint64_t to_write = (frames_in < free_frames) ? frames_in : free_frames;

    for (uint64_t i = 0; i < to_write; i++) {
        uint32_t idx = (uint32_t)((w + i) & sp->mask) * BL_CHANNELS;
        sp->ring[idx + 0] = samples[i * BL_CHANNELS + 0];
        sp->ring[idx + 1] = samples[i * BL_CHANNELS + 1];
    }

    atomic_store_explicit(&sp->write_pos, w + to_write, memory_order_release);
    return to_write;
}

void bl_sound_pause(uint64_t handle) {
    BlSpeaker *sp = (BlSpeaker *)(uintptr_t)handle;
    if (!sp) return;
    atomic_store_explicit(&sp->paused, 1, memory_order_release);
}

void bl_sound_resume(uint64_t handle) {
    BlSpeaker *sp = (BlSpeaker *)(uintptr_t)handle;
    if (!sp) return;
    atomic_store_explicit(&sp->paused, 0, memory_order_release);
}

void bl_sound_set_volume(uint64_t handle, float volume) {
    BlSpeaker *sp = (BlSpeaker *)(uintptr_t)handle;
    if (!sp) return;
    store_volume(sp, volume);
}

void bl_sound_flush(uint64_t handle) {
    BlSpeaker *sp = (BlSpeaker *)(uintptr_t)handle;
    if (!sp) return;
    xfade_lock_acquire(sp);
    sp->xfade_active = 0;
    sp->xfade_len = 0;
    sp->xfade_pos = 0;
    uint64_t w = atomic_load_explicit(&sp->write_pos, memory_order_acquire);
    atomic_store_explicit(&sp->read_pos, w, memory_order_release);
    atomic_store_explicit(&sp->heard_frames, 0, memory_order_relaxed);
    atomic_store_explicit(&sp->eq_reset_state, 1, memory_order_release);
    xfade_lock_release(sp);
}

void bl_sound_begin_crossfade(uint64_t handle, const float *tail_samples, size_t tail_sample_count, uint32_t fade_ms) {
    BlSpeaker *sp = (BlSpeaker *)(uintptr_t)handle;
    if (!sp) return;

    if (!sp->xfade_buf) {
        float *alloc = (float *)calloc((size_t)BL_XFADE_MAX_FRAMES * BL_CHANNELS, sizeof(float));
        if (!alloc) return;
        sp->xfade_buf = alloc;
    }

    xfade_lock_acquire(sp);
    uint64_t r = atomic_load_explicit(&sp->read_pos, memory_order_relaxed);
    uint64_t w = atomic_load_explicit(&sp->write_pos, memory_order_acquire);
    uint64_t avail = (w >= r) ? (w - r) : 0;
    uint32_t total_len = 0;

    uint32_t ring_copy = (avail < (uint64_t)BL_XFADE_MAX_FRAMES) ? (uint32_t)avail : (uint32_t)BL_XFADE_MAX_FRAMES;
    for (uint32_t i = 0; i < ring_copy; i++) {
        uint32_t src = (uint32_t)((r + i) & sp->mask) * BL_CHANNELS;
        uint32_t dst = i * BL_CHANNELS;
        sp->xfade_buf[dst + 0] = sp->ring[src + 0];
        sp->xfade_buf[dst + 1] = sp->ring[src + 1];
    }
    total_len = ring_copy;

    if (tail_samples && tail_sample_count >= BL_CHANNELS && total_len < (uint32_t)BL_XFADE_MAX_FRAMES) {
        uint32_t tail_frames = (uint32_t)(tail_sample_count / BL_CHANNELS);
        uint32_t room = (uint32_t)BL_XFADE_MAX_FRAMES - total_len;
        if (tail_frames > room) tail_frames = room;
        memcpy(sp->xfade_buf + (size_t)total_len * BL_CHANNELS, tail_samples, (size_t)tail_frames * BL_CHANNELS * sizeof(float));
        total_len += tail_frames;
    }

    atomic_store_explicit(&sp->read_pos, w, memory_order_release);
    atomic_store_explicit(&sp->heard_frames, 0, memory_order_relaxed);

    uint32_t fade_frames = (uint32_t)(((uint64_t)fade_ms * (uint64_t)BL_SAMPLE_RATE) / 1000u);
    uint32_t min_fade = (uint32_t)(BL_SAMPLE_RATE / 4);
    if (fade_frames < min_fade) fade_frames = min_fade;
    if (fade_frames > total_len) fade_frames = total_len;

    sp->xfade_pos = 0;
    sp->xfade_len = total_len;
    sp->xfade_total = fade_frames;
    sp->xfade_active = (total_len > 0 && fade_frames > 0) ? 1 : 0;
    xfade_lock_release(sp);
}

void bl_sound_crossfade_mix_test(
    const float *old_s,
    size_t old_count,
    const float *new_s,
    size_t new_count,
    float *out_s,
    size_t out_count
) {
    if (!out_s || out_count < BL_CHANNELS) return;
    size_t frames = out_count / BL_CHANNELS;
    size_t old_frames = old_s ? (old_count / BL_CHANNELS) : 0;
    size_t new_frames = new_s ? (new_count / BL_CHANNELS) : 0;
    for (size_t i = 0; i < frames; i++) {
        float t = (frames > 1) ? ((float)i / (float)(frames - 1)) : 0.0f;
        float g_out = cosf(t * (BL_PI * 0.5f));
        float g_in = sinf(t * (BL_PI * 0.5f));
        float ol = (i < old_frames) ? old_s[i * BL_CHANNELS + 0] : 0.0f;
        float or_ = (i < old_frames) ? old_s[i * BL_CHANNELS + 1] : 0.0f;
        float nl = (i < new_frames) ? new_s[i * BL_CHANNELS + 0] : 0.0f;
        float nr = (i < new_frames) ? new_s[i * BL_CHANNELS + 1] : 0.0f;
        out_s[i * BL_CHANNELS + 0] = ol * g_out + nl * g_in;
        out_s[i * BL_CHANNELS + 1] = or_ * g_out + nr * g_in;
    }
}

void bl_sound_set_eq(uint64_t handle, uint32_t enabled, const float *gains_db, size_t count) {
    BlSpeaker *sp = (BlSpeaker *)(uintptr_t)handle;
    if (!sp) return;
    atomic_store_explicit(&sp->eq_enabled, enabled ? 1u : 0u, memory_order_relaxed);
    for (size_t b = 0; b < BL_EQ_BANDS; b++) {
        float db = (gains_db && b < count) ? gains_db[b] : 0.0f;
        if (db > 12.0f) db = 12.0f;
        if (db < -12.0f) db = -12.0f;
        int32_t mdb = (int32_t)lrintf(db * 1000.0f);
        atomic_store_explicit(&sp->eq_gain_mdb[b], mdb, memory_order_relaxed);
    }
    atomic_fetch_add_explicit(&sp->eq_gen, 1, memory_order_release);
}

void bl_sound_eq_process_test(const float *gains_db, size_t band_count, float *samples, size_t sample_count) {
    if (!samples || sample_count < BL_CHANNELS) return;
    BlBiquad eq_l[BL_EQ_BANDS];
    BlBiquad eq_r[BL_EQ_BANDS];
    int any_nz = 0;
    for (int b = 0; b < BL_EQ_BANDS; b++) {
        float db = (gains_db && (size_t)b < band_count) ? gains_db[b] : 0.0f;
        if (fabsf(db) >= 0.05f) any_nz = 1;
        biquad_config(&eq_l[b], b, BL_EQ_FREQS[b], db, (float)BL_SAMPLE_RATE);
        biquad_reset(&eq_l[b]);
        biquad_config(&eq_r[b], b, BL_EQ_FREQS[b], db, (float)BL_SAMPLE_RATE);
        biquad_reset(&eq_r[b]);
    }
    if (!any_nz) return;
    size_t frames = sample_count / BL_CHANNELS;
    for (size_t i = 0; i < frames; i++) {
        float sl = samples[i * BL_CHANNELS + 0];
        float sr = samples[i * BL_CHANNELS + 1];
        for (int b = 0; b < BL_EQ_BANDS; b++) {
            sl = biquad_step(&eq_l[b], sl);
            sr = biquad_step(&eq_r[b], sr);
        }
        samples[i * BL_CHANNELS + 0] = soft_clip(sl);
        samples[i * BL_CHANNELS + 1] = soft_clip(sr);
    }
}

uint64_t bl_sound_heard_frames(uint64_t handle) {
    BlSpeaker *sp = (BlSpeaker *)(uintptr_t)handle;
    if (!sp) return 0;
    return atomic_load_explicit(&sp->heard_frames, memory_order_relaxed);
}

void bl_sound_close(uint64_t handle) {
    BlSpeaker *sp = (BlSpeaker *)(uintptr_t)handle;
    if (!sp) return;
    if (sp->device_started) {
        ma_device_uninit(&sp->device);
    }
    free(sp->xfade_buf);
    free(sp->ring);
    free(sp);
}

/* Native 48 kHz stereo Opus decoder (portable C99 libopus) */
uint64_t bl_opus_create(void) {
    int err = 0;
    OpusDecoder *dec = opus_decoder_create(BL_SAMPLE_RATE, BL_CHANNELS, &err);
    if (err != OPUS_OK || !dec) return 0;
    return (uint64_t)(uintptr_t)dec;
}

int32_t bl_opus_decode(uint64_t handle, const uint8_t *packet, size_t packet_len, float *pcm_out, size_t pcm_cap) {
    OpusDecoder *dec = (OpusDecoder *)(uintptr_t)handle;
    if (!dec || !packet || packet_len == 0 || !pcm_out || pcm_cap < BL_CHANNELS) return -1;
    int max_frames = (int)(pcm_cap / BL_CHANNELS);
    return opus_decode_float(dec, packet, (opus_int32)packet_len, pcm_out, max_frames, 0);
}

void bl_opus_destroy(uint64_t handle) {
    OpusDecoder *dec = (OpusDecoder *)(uintptr_t)handle;
    if (!dec) return;
    opus_decoder_destroy(dec);
}
