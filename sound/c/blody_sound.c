#define MA_NO_DECODING
#define MA_NO_ENCODING
#define MA_NO_GENERATION
#define MA_NO_ENGINE
#define MA_NO_NODE_GRAPH
#define MA_NO_RESOURCE_MANAGER
#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"
#include "opus.h"

#include <stdatomic.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define BL_SAMPLE_RATE 44100
#define BL_CHANNELS 2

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
    int device_started;
} BlSpeaker;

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

    uint64_t r = atomic_load_explicit(&sp->read_pos, memory_order_relaxed);
    uint64_t w = atomic_load_explicit(&sp->write_pos, memory_order_acquire);
    uint64_t avail = (w >= r) ? (w - r) : 0;
    uint32_t to_read = (avail < (uint64_t)frameCount) ? (uint32_t)avail : frameCount;
    float vol = load_volume(sp);

    for (uint32_t i = 0; i < to_read; i++) {
        uint32_t idx = (uint32_t)((r + i) & sp->mask) * BL_CHANNELS;
        out[i * BL_CHANNELS + 0] = sp->ring[idx + 0] * vol;
        out[i * BL_CHANNELS + 1] = sp->ring[idx + 1] * vol;
    }
    if (to_read < frameCount) {
        memset(out + (size_t)to_read * BL_CHANNELS, 0, (size_t)(frameCount - to_read) * BL_CHANNELS * sizeof(float));
    }

    atomic_store_explicit(&sp->read_pos, r + to_read, memory_order_release);
    atomic_fetch_add_explicit(&sp->heard_frames, to_read, memory_order_relaxed);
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
    uint64_t w = atomic_load_explicit(&sp->write_pos, memory_order_acquire);
    atomic_store_explicit(&sp->read_pos, w, memory_order_release);
    atomic_store_explicit(&sp->heard_frames, 0, memory_order_relaxed);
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
