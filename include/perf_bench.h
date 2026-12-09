#pragma once

#include <stdint.h>

#ifndef STOPWATCH_BENCH
#define STOPWATCH_BENCH 0
#endif

namespace watch {
namespace bench {

struct Snapshot {
    uint32_t window_ms = 0;
    uint32_t loop_count = 0;
    uint32_t loop_avg_us = 0;
    uint32_t loop_max_us = 0;
    uint32_t draw_count = 0;
    uint32_t draw_fast_count = 0;
    uint32_t draw_full_count = 0;
    uint32_t draw_avg_us = 0;
    uint32_t draw_max_us = 0;
    uint32_t lvgl_count = 0;
    uint32_t lvgl_avg_us = 0;
    uint32_t lvgl_max_us = 0;
    uint32_t flush_count = 0;
    uint32_t flush_frames = 0;
    uint32_t flush_avg_us = 0;
    uint32_t flush_max_us = 0;
    uint32_t flush_avg_px = 0;
    float flush_fps = 0.0f;
    float loop_hz = 0.0f;

    // Radio & ES8311 hardware audio telemetry (Core 0).
    uint32_t spk_underruns = 0;
    uint32_t playraw_drops = 0;
    uint32_t audio_flushes = 0;
    uint32_t pcm_frames = 0;
    uint32_t sample_hz = 0;
    uint32_t flush_gap_max_us = 0;
    uint32_t flush_gap_gt30ms = 0;
    uint32_t slot_wait_max_ms = 0;
    uint32_t slot_wait_total_ms = 0;
    uint32_t dec_loop_max_us = 0;
    uint32_t net_read_max_us = 0;
    uint32_t net_empty_hits = 0;
    uint32_t buf_fill_min = 0;
    uint32_t buf_fill_max = 0;
    uint32_t rebuffer_count = 0;
    uint32_t net_bytes = 0;
    uint16_t spk_dma_len = 0;
    uint16_t spk_dma_cnt = 0;
    uint8_t spk_core = 0;
    uint8_t spk_prio = 0;
    float pcm_rate_ratio = 0.0f;
};

#if STOPWATCH_BENCH
void reset();
void record_loop(uint32_t us);
void record_draw(uint32_t us, int lcd_dirty_code);
void record_lvgl(uint32_t us);
void record_flush(uint32_t us, uint32_t pixels, bool is_last);
void set_speaker_cfg(uint16_t dma_len, uint16_t dma_cnt, uint8_t core, uint8_t prio);
void record_audio_flush(uint32_t frames, uint32_t sample_hz, bool underrun,
                        bool dropped, uint32_t gap_us, uint32_t wait_ms);
void record_decode_step(uint32_t us, uint32_t buf_fill);
void record_net_read(uint32_t us, bool empty_hit);
void record_net_bytes(uint32_t bytes);
void record_rebuffer();
Snapshot snapshot();
#else
inline void reset() {}
inline void record_loop(uint32_t) {}
inline void record_draw(uint32_t, int) {}
inline void record_lvgl(uint32_t) {}
inline void record_flush(uint32_t, uint32_t, bool) {}
inline void set_speaker_cfg(uint16_t, uint16_t, uint8_t, uint8_t) {}
inline void record_audio_flush(uint32_t, uint32_t, bool, bool, uint32_t, uint32_t) {}
inline void record_decode_step(uint32_t, uint32_t) {}
inline void record_net_read(uint32_t, bool) {}
inline void record_net_bytes(uint32_t) {}
inline void record_rebuffer() {}
inline Snapshot snapshot() { return Snapshot{}; }
#endif

}  // namespace bench
}  // namespace watch
