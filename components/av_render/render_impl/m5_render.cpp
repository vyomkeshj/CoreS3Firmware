/**
 * ESPRESSIF MIT License
 *
 * Copyright (c) 2025
 *
 * Outputs audio using M5Unified's Speaker (M5.Speaker.playRaw).
 */

#include <stdint.h>
#include <string.h>
#include <M5Unified.h>
#include "esp_log.h"

#include "audio_render.h"
#include "av_render_types.h"
#include "m5_render.h"
#include "media_lib_os.h"

typedef struct {
    av_render_audio_frame_info_t info;
    bool                         is_open;
    int                          channel_id;
} m5_render_t;

static const char *TAG = "M5_RENDER";

static audio_render_handle_t m5_render_init(void *cfg, int cfg_size)
{
    (void)cfg;
    (void)cfg_size;
    m5_render_t *r = (m5_render_t *)media_lib_calloc(1, sizeof(m5_render_t));
    ESP_LOGI(TAG, "init render=%p", r);
    M5.Display.println("m5_render_init");

    // Boost output gain via Speaker config before begin (magnification is a digital multiplier)
    auto spk_cfg = M5.Speaker.config();
    if (spk_cfg.magnification < 16) {
        spk_cfg.magnification = 16;
        M5.Speaker.config(spk_cfg);
    }
    M5.Speaker.begin();
    // Raise master and channel volumes
    M5.Speaker.setVolume(200);
    M5.Speaker.setAllChannelVolume(255);
    M5.Speaker.setChannelVolume(0, 255);
    M5.Display.println("SPEAKER READY");

    return r;
}

static int m5_render_open(audio_render_handle_t render, av_render_audio_frame_info_t *info)
{
    ESP_LOGI(TAG, "open render=%p sr=%d ch=%d bits=%d",
             render, (int)(info ? info->sample_rate : 0),
             (int)(info ? info->channel : 0),
             (int)(info ? info->bits_per_sample : 0));
    M5.Display.println("m5_render_open");

    if (render == NULL || info == NULL) {
        return -1;
    }
    m5_render_t *r = (m5_render_t *)render;
    memcpy(&r->info, info, sizeof(r->info));
    r->is_open = true;
    r->channel_id = 1;
    // Ensure Speaker is ready (begin() is called in app already)
    // Configure channel volume/master volume can be done in app if needed.
    M5.Speaker.setAllChannelVolume(255);
    M5.Speaker.setChannelVolume(r->channel_id, 255);
    if (M5.Speaker.getVolume() < 200) {
        M5.Speaker.setVolume(200);
    }
    return 0;
}

static int m5_render_write(audio_render_handle_t render, av_render_audio_frame_t *audio_data)
{
    // ESP_LOGI(TAG, "write render=%p size=%" PRIu32 " pts=%" PRIu32, render, audio_data ? audio_data->size : 0, audio_data ? audio_data->pts : 0);

    if (render == NULL || audio_data == NULL) {
        return -1;
    }
    m5_render_t *r = (m5_render_t *)render;
    if (!r->is_open) {
        return -1;
    }
    const bool stereo = (r->info.channel == 2);
    // Support 16-bit signed PCM (common for WebRTC decoded audio)
    if (r->info.bits_per_sample == 16) {
        const int16_t *samples = (const int16_t *)audio_data->data;
        size_t count = audio_data->size / sizeof(int16_t);
        // Queue onto a fixed channel to avoid restarts
        M5.Speaker.playRaw(samples, count, r->info.sample_rate, stereo, 1, r->channel_id, false);
        // ESP_LOGI(TAG, "played 16bit count=%u sr=%d stereo=%d", (unsigned)count, (int)r->info.sample_rate, (int)stereo);
        return 0;
    }
    // Fallback to 8-bit unsigned if requested
    if (r->info.bits_per_sample == 8) {
        const uint8_t *samples = (const uint8_t *)audio_data->data;
        size_t count = audio_data->size / sizeof(uint8_t);
        M5.Speaker.playRaw(samples, count, r->info.sample_rate, stereo, 1, r->channel_id, false);
        ESP_LOGI(TAG, "played 8bit count=%u sr=%d stereo=%d", (unsigned)count, (int)r->info.sample_rate, (int)stereo);
        return 0;
    }
    // Unsupported format
    ESP_LOGE(TAG, "unsupported bits_per_sample=%d", (int)r->info.bits_per_sample);
    return -1;
}

static int m5_render_get_latency(audio_render_handle_t render, uint32_t *latency)
{
    (void)render;
    if (latency == NULL) {
        return -1;
    }
    *latency = 0;
    return 0;
}

static int m5_render_get_frame_info(audio_render_handle_t render, av_render_audio_frame_info_t *info)
{
    if (render == NULL || info == NULL) {
        return -1;
    }
    m5_render_t *r = (m5_render_t *)render;
    memcpy(info, &r->info, sizeof(*info));
    return 0;
}

static int m5_render_set_speed(audio_render_handle_t render, float speed)
{
    (void)render;
    (void)speed;
    // Not supported; return success to avoid pipeline failures.
    return 0;
}

static int m5_render_close(audio_render_handle_t render)
{
    ESP_LOGI(TAG, "close render=%p", render);
    if (render == NULL) {
        return -1;
    }
    m5_render_t *r = (m5_render_t *)render;
    r->is_open = false;
    M5.Speaker.stop();
    return 0;
}

static void m5_render_deinit(audio_render_handle_t render)
{
    ESP_LOGI(TAG, "deinit render=%p", render);
    if (render) {
        media_lib_free(render);
    }
}

audio_render_handle_t av_render_alloc_m5_render(void)
{
    audio_render_cfg_t cfg = {
        .ops = {
            .init = m5_render_init,
            .open = m5_render_open,
            .write = m5_render_write,
            .get_latency = m5_render_get_latency,
            .get_frame_info = m5_render_get_frame_info,
            .set_speed = m5_render_set_speed,
            .close = m5_render_close,
            .deinit = m5_render_deinit,
        },
        .cfg = NULL,
        .cfg_size = 0,
    };
    return audio_render_alloc_handle(&cfg);
}


