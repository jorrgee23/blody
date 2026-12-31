#include "uaac.h"

#include <stdint.h>
#include <stdlib.h>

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
 * Decodes one ADTS AAC-LC frame from `data[0..data_len)` into interleaved stereo
 * float32 PCM in `pcm_out[0..pcm_cap)`. Skips leading ID3v2 tags automatically.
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
            size_t max_frames = pcm_cap / 2;
            if ((size_t)frames > max_frames) frames = (int)max_frames;
            const float scale = 1.0f / 32768.0f;
            if (ch == 2) {
                for (int i = 0; i < frames * 2; i++) {
                    pcm_out[i] = (float)sbuf[i] * scale;
                }
            } else {
                for (int i = 0; i < frames; i++) {
                    float s = (float)sbuf[i] * scale;
                    pcm_out[i * 2 + 0] = s;
                    pcm_out[i * 2 + 1] = s;
                }
            }
            if (bytes_consumed) *bytes_consumed = (uint64_t)(off + (advanced > 0 ? advanced : 1));
            return (int32_t)frames;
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
