#include "perf_bench.h"

#if STOPWATCH_BENCH
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/portmacro.h>

namespace watch {
namespace bench {
namespace {

portMUX_TYPE s_audio_mux = portMUX_INITIALIZER_UNLOCKED;

int64_t s_window_start_us = 0;
uint32_t s_loop_count = 0;
uint64_t s_loop_sum_us = 0;
uint32_t s_loop_max_us = 0;

uint32_t s_draw_count = 0;
uint32_t s_draw_fast = 0;
uint32_t s_draw_full = 0;
uint64_t s_draw_sum_us = 0;
uint32_t s_draw_max_us = 0;

uint32_t s_lvgl_count = 0;
uint64_t s_lvgl_sum_us = 0;
uint32_t s_lvgl_max_us = 0;

uint32_t s_flush_count = 0;
uint32_t s_flush_frames = 0;
uint64_t s_flush_sum_us = 0;
uint32_t s_flush_max_us = 0;
uint64_t s_flush_sum_px = 0;

uint32_t s_spk_underruns = 0;
uint32_t s_playraw_drops = 0;
uint32_t s_audio_flushes = 0;
uint32_t s_pcm_frames = 0;
uint32_t s_sample_hz = 0;
uint32_t s_flush_gap_max_us = 0;
uint32_t s_flush_gap_gt30ms = 0;
uint32_t s_slot_wait_max_ms = 0;
uint32_t s_slot_wait_total_ms = 0;
uint32_t s_dec_loop_max_us = 0;
uint32_t s_net_read_max_us = 0;
uint32_t s_net_empty_hits = 0;
uint32_t s_buf_fill_min = 0xFFFFFFFFu;
uint32_t s_buf_fill_max = 0;
uint32_t s_rebuffer_count = 0;
uint32_t s_net_bytes = 0;
uint16_t s_spk_dma_len = 0;
uint16_t s_spk_dma_cnt = 0;
uint8_t s_spk_core = 0;
uint8_t s_spk_prio = 0;

}  // namespace

void reset() {
    s_window_start_us = esp_timer_get_time();
    s_loop_count = 0;
    s_loop_sum_us = 0;
    s_loop_max_us = 0;
    s_draw_count = 0;
    s_draw_fast = 0;
    s_draw_full = 0;
    s_draw_sum_us = 0;
    s_draw_max_us = 0;
    s_lvgl_count = 0;
    s_lvgl_sum_us = 0;
    s_lvgl_max_us = 0;
    s_flush_count = 0;
    s_flush_frames = 0;
    s_flush_sum_us = 0;
    s_flush_max_us = 0;
    s_flush_sum_px = 0;

    portENTER_CRITICAL(&s_audio_mux);
    s_spk_underruns = 0;
    s_playraw_drops = 0;
    s_audio_flushes = 0;
    s_pcm_frames = 0;
    s_sample_hz = 0;
    s_flush_gap_max_us = 0;
    s_flush_gap_gt30ms = 0;
    s_slot_wait_max_ms = 0;
    s_slot_wait_total_ms = 0;
    s_dec_loop_max_us = 0;
    s_net_read_max_us = 0;
    s_net_empty_hits = 0;
    s_buf_fill_min = 0xFFFFFFFFu;
    s_buf_fill_max = 0;
    s_rebuffer_count = 0;
    s_net_bytes = 0;
    portEXIT_CRITICAL(&s_audio_mux);
}

void record_loop(uint32_t us) {
    if (s_window_start_us == 0) {
        s_window_start_us = esp_timer_get_time();
    }
    ++s_loop_count;
    s_loop_sum_us += us;
    if (us > s_loop_max_us) s_loop_max_us = us;
}

void record_draw(uint32_t us, int lcd_dirty_code) {
    ++s_draw_count;
    if (lcd_dirty_code == 2) ++s_draw_fast;
    else if (lcd_dirty_code == 1) ++s_draw_full;
    s_draw_sum_us += us;
    if (us > s_draw_max_us) s_draw_max_us = us;
}

void record_lvgl(uint32_t us) {
    ++s_lvgl_count;
    s_lvgl_sum_us += us;
    if (us > s_lvgl_max_us) s_lvgl_max_us = us;
}

void record_flush(uint32_t us, uint32_t pixels, bool is_last) {
    ++s_flush_count;
    if (is_last) ++s_flush_frames;
    s_flush_sum_us += us;
    s_flush_sum_px += pixels;
    if (us > s_flush_max_us) s_flush_max_us = us;
}

void set_speaker_cfg(uint16_t dma_len, uint16_t dma_cnt, uint8_t core, uint8_t prio) {
    portENTER_CRITICAL(&s_audio_mux);
    s_spk_dma_len = dma_len;
    s_spk_dma_cnt = dma_cnt;
    s_spk_core = core;
    s_spk_prio = prio;
    portEXIT_CRITICAL(&s_audio_mux);
}

void record_audio_flush(uint32_t frames, uint32_t sample_hz, bool underrun,
                        bool dropped, uint32_t gap_us, uint32_t wait_ms) {
    portENTER_CRITICAL(&s_audio_mux);
    ++s_audio_flushes;
    s_pcm_frames += frames;
    if (sample_hz > 0U) s_sample_hz = sample_hz;
    if (underrun) ++s_spk_underruns;
    if (dropped) ++s_playraw_drops;
    if (gap_us > s_flush_gap_max_us) s_flush_gap_max_us = gap_us;
    if (gap_us > 30000U) ++s_flush_gap_gt30ms;
    if (wait_ms > s_slot_wait_max_ms) s_slot_wait_max_ms = wait_ms;
    s_slot_wait_total_ms += wait_ms;
    portEXIT_CRITICAL(&s_audio_mux);
}

void record_decode_step(uint32_t us, uint32_t buf_fill) {
    portENTER_CRITICAL(&s_audio_mux);
    if (us > s_dec_loop_max_us) s_dec_loop_max_us = us;
    if (buf_fill < s_buf_fill_min) s_buf_fill_min = buf_fill;
    if (buf_fill > s_buf_fill_max) s_buf_fill_max = buf_fill;
    portEXIT_CRITICAL(&s_audio_mux);
}

void record_net_read(uint32_t us, bool empty_hit) {
    portENTER_CRITICAL(&s_audio_mux);
    if (us > s_net_read_max_us) s_net_read_max_us = us;
    if (empty_hit) ++s_net_empty_hits;
    portEXIT_CRITICAL(&s_audio_mux);
}

void record_net_bytes(uint32_t bytes) {
    if (bytes == 0U) return;
    portENTER_CRITICAL(&s_audio_mux);
    s_net_bytes += bytes;
    portEXIT_CRITICAL(&s_audio_mux);
}

void record_rebuffer() {
    portENTER_CRITICAL(&s_audio_mux);
    ++s_rebuffer_count;
    portEXIT_CRITICAL(&s_audio_mux);
}

Snapshot snapshot() {
    Snapshot out{};
    const int64_t now_us = esp_timer_get_time();
    const int64_t elapsed_us =
        (s_window_start_us > 0 && now_us > s_window_start_us)
            ? (now_us - s_window_start_us)
            : 1;
    const double elapsed_s = static_cast<double>(elapsed_us) / 1000000.0;
    out.window_ms = static_cast<uint32_t>(elapsed_us / 1000);
    out.loop_count = s_loop_count;
    out.loop_avg_us = s_loop_count ? static_cast<uint32_t>(s_loop_sum_us / s_loop_count) : 0U;
    out.loop_max_us = s_loop_max_us;

    out.draw_count = s_draw_count;
    out.draw_fast_count = s_draw_fast;
    out.draw_full_count = s_draw_full;
    out.draw_avg_us = s_draw_count ? static_cast<uint32_t>(s_draw_sum_us / s_draw_count) : 0U;
    out.draw_max_us = s_draw_max_us;

    out.lvgl_count = s_lvgl_count;
    out.lvgl_avg_us = s_lvgl_count ? static_cast<uint32_t>(s_lvgl_sum_us / s_lvgl_count) : 0U;
    out.lvgl_max_us = s_lvgl_max_us;

    out.flush_count = s_flush_count;
    out.flush_frames = s_flush_frames;
    out.flush_avg_us = s_flush_count ? static_cast<uint32_t>(s_flush_sum_us / s_flush_count) : 0U;
    out.flush_max_us = s_flush_max_us;
    out.flush_avg_px = s_flush_count ? static_cast<uint32_t>(s_flush_sum_px / s_flush_count) : 0U;
    out.flush_fps = static_cast<float>(static_cast<double>(s_flush_frames) / elapsed_s);
    out.loop_hz = static_cast<float>(static_cast<double>(s_loop_count) / elapsed_s);

    portENTER_CRITICAL(&s_audio_mux);
    out.spk_underruns = s_spk_underruns;
    out.playraw_drops = s_playraw_drops;
    out.audio_flushes = s_audio_flushes;
    out.pcm_frames = s_pcm_frames;
    out.sample_hz = s_sample_hz;
    out.flush_gap_max_us = s_flush_gap_max_us;
    out.flush_gap_gt30ms = s_flush_gap_gt30ms;
    out.slot_wait_max_ms = s_slot_wait_max_ms;
    out.slot_wait_total_ms = s_slot_wait_total_ms;
    out.dec_loop_max_us = s_dec_loop_max_us;
    out.net_read_max_us = s_net_read_max_us;
    out.net_empty_hits = s_net_empty_hits;
    out.buf_fill_min = (s_buf_fill_min == 0xFFFFFFFFu) ? 0U : s_buf_fill_min;
    out.buf_fill_max = s_buf_fill_max;
    out.rebuffer_count = s_rebuffer_count;
    out.net_bytes = s_net_bytes;
    out.spk_dma_len = s_spk_dma_len;
    out.spk_dma_cnt = s_spk_dma_cnt;
    out.spk_core = s_spk_core;
    out.spk_prio = s_spk_prio;
    portEXIT_CRITICAL(&s_audio_mux);

    if (out.sample_hz > 0U && elapsed_s > 0.0) {
        out.pcm_rate_ratio =
            static_cast<float>(static_cast<double>(out.pcm_frames) /
                               (static_cast<double>(out.sample_hz) * elapsed_s));
    }
    return out;
}

}  // namespace bench
}  // namespace watch
#endif
