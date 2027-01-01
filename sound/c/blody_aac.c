#include "uaac.h"

#include <stdint.h>
#include <stdlib.h>

#define BL_TARGET_RATE 44100

static int is_valid_adts_header(const uint8_t *p, size_t rem) {
    if (rem < 7) return 0;
    /* Syncword 0xFFF, layer must be 00 */
    if (p[0] != 0xFF || (p[1] & 0xF6) != 0xF0) return 0;
    /* Profile 0 (Main) or 1 (AAC-LC) */
    uint8_t profile = (uint8_t)((p[2] >> 6) & 0x03u);
    if (profile > 1u) return 0;
    /* Sampling frequency index 0..12 */
    uint8_t sr_idx = (uint8_t)((p[2] >> 2) & 0x0Fu);
    if (sr_idx >= 13u) return 0;
    size_t frame_len =
        ((size_t)(p[3] & 0x03u) << 11) |
        ((size_t)p[4] << 3) |
        ((size_t)(p[5] >> 5) & 0x07u);
    if (frame_len < 7 || frame_len > rem) return 0;
    return 1;
}

uint64_t bl_aac_create(void) {
    HAACDecoder dec = AACInitDecoder();
    if (!dec) return 0;
    return (uint64_t)(uintptr_t)dec;
}

void bl_aac_flush(uint64_t handle) {
    HAACDecoder dec = (HAACDecoder)(uintptr_t)handle;
    if (!dec) return;
    AACFlushCodec(dec);
}

/*
 * Decodes one validated ADTS AAC-LC frame from `data[0..data_len)` into interleaved stereo
 * float32 PCM at 44100 Hz in `pcm_out[0..pcm_cap)`. Skips leading ID3v2 tags automatically
 * and linearly resamples when the decoded sample rate differs from 44100 Hz.
 * Writes bytes consumed from `data` into `*bytes_consumed`.
 * Returns number of stereo frames decoded (0 when no more complete frames remain).
 */
int32_t bl_aac_decode_step(
    uint64_t handle,
    const uint8_t *data,
    size_t data_len,
    float *pcm_out,
    size_t pcm_cap,
    uint64_t *bytes_consumed
) {
    if (bytes_consumed) *bytes_consumed = 0;
    HAACDecoder dec = (HAACDecoder)(uintptr_t)handle;
    if (!dec || !data || data_len == 0 || !pcm_out || pcm_cap < 2) return 0;

    size_t off = 0;
    /* Skip ID3v2 header at the start of YouTube HLS AAC segments */
    if (data_len >= 10 && data[0] == 'I' && data[1] == 'D' && data[2] == '3') {
        size_t id3_sz =
            ((size_t)(data[6] & 0x7Fu) << 21) |
            ((size_t)(data[7] & 0x7Fu) << 14) |
            ((size_t)(data[8] & 0x7Fu) << 7) |
            (size_t)(data[9] & 0x7Fu);
        size_t skip = 10 + id3_sz;
        if (skip >= data_len) {
            if (bytes_consumed) *bytes_consumed = (uint64_t)data_len;
            return 0;
        }
        off = skip;
    }

    while (off < data_len) {
        size_t rem = data_len - off;
        if (rem < 7) {
            if (bytes_consumed) *bytes_consumed = (uint64_t)data_len;
            return 0;
        }
        int sync = AACFindSyncWord((unsigned char *)(data + off), (int)rem);
        if (sync < 0) {
            if (bytes_consumed) *bytes_consumed = (uint64_t)data_len;
            return 0;
        }
        off += (size_t)sync;
        rem = data_len - off;

        /* Strictly validate ADTS header to reject false-sync garbage bytes */
        if (!is_valid_adts_header(data + off, rem)) {
            off += 1;
            continue;
        }

        unsigned char *in_ptr = (unsigned char *)(data + off);
        int left = (int)rem;
        short sbuf[2048 * 2];
        int err = AACDecode(dec, &in_ptr, &left, sbuf);
        size_t advanced = (size_t)(in_ptr - (data + off));
        if (err == ERR_AAC_NONE) {
            AACFrameInfo info;
            AACGetLastFrameInfo(dec, &info);
            int ch = (info.nChans == 1) ? 1 : 2;
            int frames = info.outputSamps / ch;
            if (frames > 2048) frames = 2048;

            float tmp[2048 * 2];
            const float scale = 1.0f / 32768.0f;
            if (ch == 2) {
                for (int i = 0; i < frames * 2; i++) {
                    tmp[i] = (float)sbuf[i] * scale;
                }
            } else {
                for (int i = 0; i < frames; i++) {
                    float s = (float)sbuf[i] * scale;
                    tmp[i * 2 + 0] = s;
                    tmp[i * 2 + 1] = s;
                }
            }

            size_t max_frames = pcm_cap / 2;
            int sr = info.sampRateOut;
            int out_frames = frames;
            if (sr > 0 && sr != BL_TARGET_RATE && frames > 1) {
                uint64_t est = ((uint64_t)frames * (uint64_t)BL_TARGET_RATE + (uint64_t)(sr / 2)) / (uint64_t)sr;
                out_frames = (int)est;
                if ((size_t)out_frames > max_frames) out_frames = (int)max_frames;
                if (out_frames < 1) out_frames = 1;
                double step = (double)sr / (double)BL_TARGET_RATE;
                for (int i = 0; i < out_frames; i++) {
                    double pos = (double)i * step;
                    int idx = (int)pos;
                    if (idx >= frames - 1) {
                        pcm_out[i * 2 + 0] = tmp[(frames - 1) * 2 + 0];
                        pcm_out[i * 2 + 1] = tmp[(frames - 1) * 2 + 1];
                    } else {
                        float frac = (float)(pos - (double)idx);
                        float l0 = tmp[idx * 2 + 0];
                        float r0 = tmp[idx * 2 + 1];
                        float l1 = tmp[(idx + 1) * 2 + 0];
                        float r1 = tmp[(idx + 1) * 2 + 1];
                        pcm_out[i * 2 + 0] = l0 + (l1 - l0) * frac;
                        pcm_out[i * 2 + 1] = r0 + (r1 - r0) * frac;
                    }
                }
            } else {
                if ((size_t)out_frames > max_frames) out_frames = (int)max_frames;
                for (int i = 0; i < out_frames * 2; i++) {
                    pcm_out[i] = tmp[i];
                }
            }

            if (bytes_consumed) *bytes_consumed = (uint64_t)(off + (advanced > 0 ? advanced : 1));
            return (int32_t)out_frames;
        }
        /* Skip past false sync word / corrupt frame and try next sync */
        off += (advanced > 0) ? advanced : 1;
    }

    if (bytes_consumed) *bytes_consumed = (uint64_t)data_len;
    return 0;
}

void bl_aac_destroy(uint64_t handle) {
    HAACDecoder dec = (HAACDecoder)(uintptr_t)handle;
    if (!dec) return;
    AACFreeDecoder(dec);
}
