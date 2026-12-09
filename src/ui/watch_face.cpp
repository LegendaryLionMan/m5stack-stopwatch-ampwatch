#include "ui/watch_face.h"
#include "perf_bench.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef ARDUINO
#include <Arduino.h>
#include <esp_heap_caps.h>
#define WATCH_HOT_FN __attribute__((optimize("O2")))
#if STOPWATCH_BENCH
#include <esp_timer.h>
#endif
#else
#define WATCH_HOT_FN
#endif

namespace watch {
namespace ui {
namespace {

constexpr int32_t kFaceSize = 468;
constexpr int32_t kCenter = kFaceSize / 2;
constexpr float kPi = 3.14159265f;
constexpr uint8_t kBezelBricks = 46;

struct Rgb {
    uint8_t r;
    uint8_t g;
    uint8_t b;
};

constexpr Rgb kVoidBlack      = {0, 0, 0};
constexpr Rgb kSlateDark      = {20, 23, 36};
constexpr Rgb kSlateHi        = {53, 60, 87};
constexpr Rgb kBtnFace        = {184, 190, 202};
constexpr Rgb kBtnHi          = {230, 233, 240};
constexpr Rgb kBtnShadow      = {92, 99, 115};
constexpr Rgb kBtnText        = {30, 34, 46};
constexpr Rgb kWinampGreen    = {0, 255, 59};
constexpr Rgb kWinampGreenSoft = {59, 212, 100};
constexpr Rgb kWinampGreenDim = {11, 36, 18};
constexpr Rgb kBezelOff       = {6, 16, 9};
constexpr Rgb kWinampGold     = {212, 174, 82};
constexpr Rgb kWinampAmber    = {217, 134, 24};
constexpr Rgb kPeakGrey       = {210, 215, 224};
constexpr Rgb kLcdBorder      = {27, 54, 35};
constexpr Rgb kDotGrid        = {8, 22, 12};
constexpr Rgb kWhite          = {255, 255, 255};

// 5x7 crisp bitmap font (ASCII 0x20..0x5F subset; unknown chars render as space).
struct Glyph5x7 {
    char ch;
    uint8_t rows[7];
};

static constexpr Glyph5x7 kFont5x7[] = {
    {' ', {0, 0, 0, 0, 0, 0, 0}},
    {'-', {0, 0, 0, 31, 0, 0, 0}},
    {'.', {0, 0, 0, 0, 0, 12, 12}},
    {':', {0, 12, 12, 0, 12, 12, 0}},
    {'/', {1, 2, 4, 4, 8, 16, 0}},
    {'|', {4, 4, 4, 4, 4, 4, 4}},
    {'*', {4, 21, 14, 31, 14, 21, 4}},
    {'+', {0, 4, 4, 31, 4, 4, 0}},
    {'%', {24, 25, 2, 4, 8, 19, 3}},
    {'(', {4, 8, 16, 16, 16, 8, 4}},
    {')', {4, 2, 1, 1, 1, 2, 4}},
    {'[', {14, 8, 8, 8, 8, 8, 14}},
    {']', {14, 2, 2, 2, 2, 2, 14}},
    {'<', {2, 4, 8, 16, 8, 4, 2}},
    {'>', {8, 4, 2, 1, 2, 4, 8}},
    {'&', {12, 18, 20, 8, 21, 18, 13}},
    {'\'', {4, 4, 8, 0, 0, 0, 0}},
    {'!', {4, 4, 4, 4, 4, 0, 4}},
    {'?', {14, 17, 1, 2, 4, 0, 4}},
    {'0', {14, 17, 19, 21, 25, 17, 14}},
    {'1', {4, 12, 4, 4, 4, 4, 14}},
    {'2', {14, 17, 1, 6, 8, 16, 31}},
    {'3', {30, 1, 1, 14, 1, 1, 30}},
    {'4', {2, 6, 10, 18, 31, 2, 2}},
    {'5', {31, 16, 30, 1, 1, 17, 14}},
    {'6', {6, 8, 16, 30, 17, 17, 14}},
    {'7', {31, 1, 2, 4, 8, 8, 8}},
    {'8', {14, 17, 17, 14, 17, 17, 14}},
    {'9', {14, 17, 17, 15, 1, 2, 12}},
    {'A', {14, 17, 17, 31, 17, 17, 17}},
    {'B', {30, 17, 17, 30, 17, 17, 30}},
    {'C', {14, 17, 16, 16, 16, 17, 14}},
    {'D', {28, 18, 17, 17, 17, 18, 28}},
    {'E', {31, 16, 16, 30, 16, 16, 31}},
    {'F', {31, 16, 16, 30, 16, 16, 16}},
    {'G', {14, 17, 16, 23, 17, 17, 15}},
    {'H', {17, 17, 17, 31, 17, 17, 17}},
    {'I', {14, 4, 4, 4, 4, 4, 14}},
    {'J', {7, 2, 2, 2, 2, 18, 12}},
    {'K', {17, 18, 20, 24, 20, 18, 17}},
    {'L', {16, 16, 16, 16, 16, 16, 31}},
    {'M', {17, 27, 21, 21, 17, 17, 17}},
    {'N', {17, 25, 21, 19, 17, 17, 17}},
    {'O', {14, 17, 17, 17, 17, 17, 14}},
    {'P', {30, 17, 17, 30, 16, 16, 16}},
    {'Q', {14, 17, 17, 17, 21, 18, 13}},
    {'R', {30, 17, 17, 30, 20, 18, 17}},
    {'S', {15, 16, 16, 14, 1, 1, 30}},
    {'T', {31, 4, 4, 4, 4, 4, 4}},
    {'U', {17, 17, 17, 17, 17, 17, 14}},
    {'V', {17, 17, 17, 17, 17, 10, 4}},
    {'W', {17, 17, 17, 21, 21, 27, 17}},
    {'X', {17, 17, 10, 4, 10, 17, 17}},
    {'Y', {17, 17, 10, 4, 4, 4, 4}},
    {'Z', {31, 1, 2, 4, 8, 16, 31}},
};

const uint8_t * glyph_5x7(char raw_ch) {
    const char up =
        (raw_ch >= 'a' && raw_ch <= 'z') ? static_cast<char>(raw_ch - 'a' + 'A') : raw_ch;
    for (const auto & g : kFont5x7) {
        if (g.ch == up) return g.rows;
    }
    return kFont5x7[0].rows;
}

uint16_t * s_face_buf = nullptr;
uint16_t * s_backdrop_buf[3] = {};  // 0=Radio, 1=Presets, 2=System.

lv_obj_t * s_root = nullptr;
lv_obj_t * s_canvas = nullptr;

// Crisp LVGL anti-aliased text overlays for dynamic station names & System pages.
lv_obj_t * s_station_label = nullptr;

lv_obj_t * s_pl_group = nullptr;
lv_obj_t * s_pl_names[5] = {};
lv_obj_t * s_pl_subs[5] = {};
lv_obj_t * s_pl_tags[5] = {};

lv_obj_t * s_sys_group = nullptr;
lv_obj_t * s_sys_lines[5] = {};

FaceMode s_mode = FaceMode::Radio;
bool s_el_on = false;
bool s_has_state = false;
State s_last_state;

void (*s_touch_cb)(TouchAction action, int32_t value) = nullptr;

bool s_backdrop_built[3] = {};
bool s_has_rendered_frame = false;
FaceMode s_rendered_mode = FaceMode::Radio;
bool s_rendered_aod = false;
uint8_t s_rendered_bass = 255;
uint8_t s_rendered_bass_pk = 255;
uint8_t s_rendered_treb = 255;
uint8_t s_rendered_treb_pk = 255;
uint8_t s_bass_peak = 0;
uint8_t s_treb_peak = 0;
uint8_t s_peak_decay_tick = 0;

bool s_header_cached = false;
uint8_t s_hdr_ch = 255;
RadioStatus s_hdr_status = RadioStatus::Stopped;
uint32_t s_hdr_elapsed = 0;
uint16_t s_hdr_kbps = 0;
uint16_t s_hdr_hz = 0;

bool s_mid_cached = false;
RadioStatus s_mid_status = RadioStatus::Stopped;
RadioCodec s_mid_codec = RadioCodec::Unknown;
uint8_t s_mid_buf_pct = 255;
char s_mid_name[kStationNameBytes] = "";

bool s_marquee_cached = false;
uint32_t s_marquee_step_drawn = 0xFFFFFFFFu;
RadioStatus s_marquee_status = RadioStatus::Stopped;
char s_marquee_text[kRadioTitleBytes + 48] = "";

bool s_lower_cached = false;
uint8_t s_low_vol = 255;
RadioEqMode s_low_eq = RadioEqMode::BassBoost;
bool s_low_wifi = false;
int8_t s_low_rssi = 0;
uint8_t s_low_buf = 255;
RadioStatus s_low_status = RadioStatus::Stopped;
bool s_low_vol_keys = false;

bool s_pl_cards_cached = false;
uint8_t s_pl_start = 255;
uint8_t s_pl_sel = 255;
bool s_pl_playing = false;

RadioBayKey s_cached_bay_key;
bool s_bay_cached = false;
uint32_t s_bay_render_count = 0;

struct BrickBounds {
    int32_t x0;
    int32_t y0;
    int32_t x1;
    int32_t y1;
    float cx;
    float cy;
    float cos_r;
    float sin_r;
};

BrickBounds s_left_bricks[kBezelBricks];
BrickBounds s_right_bricks[kBezelBricks];
bool s_bricks_initted = false;

uint16_t * alloc_rgb565_buffer(int32_t width, int32_t height) {
    const size_t bytes =
        static_cast<size_t>(width) * static_cast<size_t>(height) * sizeof(uint16_t);
#ifdef ARDUINO
    void * ptr = heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (ptr == nullptr) {
        ptr = heap_caps_malloc(bytes, MALLOC_CAP_8BIT);
    }
    return static_cast<uint16_t *>(ptr);
#else
    return static_cast<uint16_t *>(malloc(bytes));
#endif
}

inline uint16_t pack_rgb(uint8_t r, uint8_t g, uint8_t b) {
    return static_cast<uint16_t>(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
}

inline uint16_t pack_rgb(Rgb c) {
    return pack_rgb(c.r, c.g, c.b);
}

inline Rgb unpack_rgb(uint16_t px) {
    const uint8_t r5 = static_cast<uint8_t>((px >> 11) & 0x1F);
    const uint8_t g6 = static_cast<uint8_t>((px >> 5) & 0x3F);
    const uint8_t b5 = static_cast<uint8_t>(px & 0x1F);
    return {
        static_cast<uint8_t>((r5 << 3) | (r5 >> 2)),
        static_cast<uint8_t>((g6 << 2) | (g6 >> 4)),
        static_cast<uint8_t>((b5 << 3) | (b5 >> 2)),
    };
}

inline Rgb lerp_rgb(Rgb a, Rgb b, float t) {
    if (t <= 0.0f) return a;
    if (t >= 1.0f) return b;
    return {
        static_cast<uint8_t>(a.r + (b.r - a.r) * t + 0.5f),
        static_cast<uint8_t>(a.g + (b.g - a.g) * t + 0.5f),
        static_cast<uint8_t>(a.b + (b.b - a.b) * t + 0.5f),
    };
}

inline void blend_px(uint16_t * buf, int32_t x, int32_t y, Rgb col, float alpha) {
    if (buf == nullptr || x < 0 || y < 0 || x >= kFaceSize || y >= kFaceSize || alpha <= 0.0f) {
        return;
    }
    if (alpha >= 0.995f) {
        buf[y * kFaceSize + x] = pack_rgb(col);
        return;
    }
    const Rgb bg = unpack_rgb(buf[y * kFaceSize + x]);
    buf[y * kFaceSize + x] = pack_rgb(lerp_rgb(bg, col, alpha));
}

WATCH_HOT_FN void fill_buf(uint16_t * buf, int32_t pixels, Rgb color) {
    if (buf == nullptr) return;
    const uint16_t px = pack_rgb(color);
    const uint32_t px2 = (static_cast<uint32_t>(px) << 16) | px;
    uint32_t * dst32 = reinterpret_cast<uint32_t *>(buf);
    const int32_t pairs = pixels >> 1;
    for (int32_t i = 0; i < pairs; ++i) dst32[i] = px2;
    if ((pixels & 1) != 0) buf[pixels - 1] = px;
}

void restore_face_rect(const uint16_t * src, int32_t rx, int32_t ry, int32_t rw, int32_t rh) {
    if (s_face_buf == nullptr || src == nullptr) return;
    if (rx < 0) { rw += rx; rx = 0; }
    if (ry < 0) { rh += ry; ry = 0; }
    if (rx + rw > kFaceSize) rw = kFaceSize - rx;
    if (ry + rh > kFaceSize) rh = kFaceSize - ry;
    if (rw <= 0 || rh <= 0) return;
    const size_t row_bytes = static_cast<size_t>(rw) * sizeof(uint16_t);
    for (int32_t y = ry; y < ry + rh; ++y) {
        memcpy(s_face_buf + y * kFaceSize + rx, src + y * kFaceSize + rx, row_bytes);
    }
}

void invalidate_even_rect(int32_t x0, int32_t y0, int32_t x1, int32_t y1) {
    if (s_canvas == nullptr) return;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 >= kFaceSize) x1 = kFaceSize - 1;
    if (y1 >= kFaceSize) y1 = kFaceSize - 1;
    if (x1 < x0 || y1 < y0) return;
    lv_area_t area{};
    area.x1 = x0 & ~1;
    area.y1 = y0 & ~1;
    area.x2 = (x1 | 1);
    area.y2 = (y1 | 1);
    if (area.x2 >= kFaceSize) area.x2 = kFaceSize - 1;
    if (area.y2 >= kFaceSize) area.y2 = kFaceSize - 1;
    lv_obj_invalidate_area(s_canvas, &area);
}

void fill_circle_aa(uint16_t * buf, float cx, float cy, float rad, Rgb col) {
    const int32_t x0 = static_cast<int32_t>(floorf(cx - rad - 1.0f));
    const int32_t y0 = static_cast<int32_t>(floorf(cy - rad - 1.0f));
    const int32_t x1 = static_cast<int32_t>(ceilf(cx + rad + 1.0f));
    const int32_t y1 = static_cast<int32_t>(ceilf(cy + rad + 1.0f));
    for (int32_t py = y0; py <= y1; ++py) {
        if (py < 0 || py >= kFaceSize) continue;
        const float dy = py + 0.5f - cy;
        for (int32_t px = x0; px <= x1; ++px) {
            if (px < 0 || px >= kFaceSize) continue;
            const float dx = px + 0.5f - cx;
            const float d = sqrtf(dx * dx + dy * dy) - rad;
            if (d <= -0.5f) {
                buf[py * kFaceSize + px] = pack_rgb(col);
            } else if (d < 0.5f) {
                blend_px(buf, px, py, col, 0.5f - d);
            }
        }
    }
}

void stroke_circle_aa(uint16_t * buf, float cx, float cy, float rad, float width, Rgb col) {
    const float half_w = width * 0.5f;
    const int32_t x0 = static_cast<int32_t>(floorf(cx - rad - half_w - 1.0f));
    const int32_t y0 = static_cast<int32_t>(floorf(cy - rad - half_w - 1.0f));
    const int32_t x1 = static_cast<int32_t>(ceilf(cx + rad + half_w + 1.0f));
    const int32_t y1 = static_cast<int32_t>(ceilf(cy + rad + half_w + 1.0f));
    for (int32_t py = y0; py <= y1; ++py) {
        if (py < 0 || py >= kFaceSize) continue;
        const float dy = py + 0.5f - cy;
        for (int32_t px = x0; px <= x1; ++px) {
            if (px < 0 || px >= kFaceSize) continue;
            const float dx = px + 0.5f - cx;
            const float d = fabsf(sqrtf(dx * dx + dy * dy) - rad) - half_w;
            if (d <= -0.5f) {
                buf[py * kFaceSize + px] = pack_rgb(col);
            } else if (d < 0.5f) {
                blend_px(buf, px, py, col, 0.5f - d);
            }
        }
    }
}

float round_rect_sdf(float px, float py, float rx, float ry, float rw, float rh, float radius) {
    const float r = fminf(radius, fminf(rw * 0.5f, rh * 0.5f));
    const float qx = fabsf(px - (rx + rw * 0.5f)) - (rw * 0.5f - r);
    const float qy = fabsf(py - (ry + rh * 0.5f)) - (rh * 0.5f - r);
    const float out_x = fmaxf(qx, 0.0f);
    const float out_y = fmaxf(qy, 0.0f);
    return sqrtf(out_x * out_x + out_y * out_y) + fminf(fmaxf(qx, qy), 0.0f) - r;
}

void fill_round_rect_aa(uint16_t * buf, float rx, float ry, float rw, float rh,
                        float radius, Rgb col) {
    const int32_t x0 = static_cast<int32_t>(floorf(rx - 1.0f));
    const int32_t y0 = static_cast<int32_t>(floorf(ry - 1.0f));
    const int32_t x1 = static_cast<int32_t>(ceilf(rx + rw + 1.0f));
    const int32_t y1 = static_cast<int32_t>(ceilf(ry + rh + 1.0f));
    const uint16_t packed = pack_rgb(col);
    for (int32_t py = y0; py <= y1; ++py) {
        if (py < 0 || py >= kFaceSize) continue;
        const float cy = py + 0.5f;
        for (int32_t px = x0; px <= x1; ++px) {
            if (px < 0 || px >= kFaceSize) continue;
            const float d = round_rect_sdf(px + 0.5f, cy, rx, ry, rw, rh, radius);
            if (d <= -0.5f) {
                buf[py * kFaceSize + px] = packed;
            } else if (d < 0.5f) {
                blend_px(buf, px, py, col, 0.5f - d);
            }
        }
    }
}

void stroke_round_rect_aa(uint16_t * buf, float rx, float ry, float rw, float rh,
                          float radius, float width, Rgb col) {
    const float half_w = width * 0.5f;
    const int32_t x0 = static_cast<int32_t>(floorf(rx - half_w - 1.0f));
    const int32_t y0 = static_cast<int32_t>(floorf(ry - half_w - 1.0f));
    const int32_t x1 = static_cast<int32_t>(ceilf(rx + rw + half_w + 1.0f));
    const int32_t y1 = static_cast<int32_t>(ceilf(ry + rh + half_w + 1.0f));
    for (int32_t py = y0; py <= y1; ++py) {
        if (py < 0 || py >= kFaceSize) continue;
        const float cy = py + 0.5f;
        for (int32_t px = x0; px <= x1; ++px) {
            if (px < 0 || px >= kFaceSize) continue;
            const float d = fabsf(round_rect_sdf(px + 0.5f, cy, rx, ry, rw, rh, radius)) - half_w;
            if (d <= -0.5f) {
                buf[py * kFaceSize + px] = pack_rgb(col);
            } else if (d < 0.5f) {
                blend_px(buf, px, py, col, 0.5f - d);
            }
        }
    }
}

void draw_black_lcd(uint16_t * buf, int32_t x, int32_t y, int32_t w, int32_t h, float r) {
    fill_round_rect_aa(buf, static_cast<float>(x - 1), static_cast<float>(y - 1),
                       static_cast<float>(w + 2), static_cast<float>(h + 2), r + 1.0f, kSlateHi);
    fill_round_rect_aa(buf, static_cast<float>(x), static_cast<float>(y),
                       static_cast<float>(w), static_cast<float>(h), r, kVoidBlack);
}

void draw_pixel_text(uint16_t * buf, const char * text, float x, float y, float px_size,
                     Rgb color, int align = 0, bool rounded = false,
                     int32_t clip_x0 = 0, int32_t clip_x1 = kFaceSize) {
    if (buf == nullptr || text == nullptr || text[0] == '\0') return;
    const size_t len = strlen(text);
    const float char_w = 5.0f * px_size;
    const float dot_f = ceilf(px_size);
    const int32_t dot_w = static_cast<int32_t>(fmaxf(1.0f, dot_f));
    const float gap = fmaxf(2.0f, px_size * 1.15f);
    const float stride = char_w + gap;
    const float total_w = static_cast<float>(len) * stride - gap;
    float start_x = x;
    if (align == 1) start_x = x - total_w * 0.5f;
    else if (align == 2) start_x = x - total_w;
    const float start_y = y - (7.0f * px_size) * 0.5f;
    const uint16_t packed = pack_rgb(color);

    for (size_t i = 0; i < len; ++i) {
        const float gx = start_x + static_cast<float>(i) * stride;
        if (gx + char_w < static_cast<float>(clip_x0)) continue;
        if (gx > static_cast<float>(clip_x1)) break;
        const uint8_t * rows = glyph_5x7(text[i]);
        for (int r = 0; r < 7; ++r) {
            const uint8_t bits = rows[r];
            if (bits == 0U) continue;
            const int32_t py0 = static_cast<int32_t>(roundf(start_y + static_cast<float>(r) * px_size));
            for (int c = 0; c < 5; ++c) {
                if ((bits & (16 >> c)) == 0U) continue;
                const int32_t px0 = static_cast<int32_t>(roundf(gx + static_cast<float>(c) * px_size));
                for (int32_t dy = 0; dy < dot_w; ++dy) {
                    const int32_t py = py0 + dy;
                    if (py < 0 || py >= kFaceSize) continue;
                    for (int32_t dx = 0; dx < dot_w; ++dx) {
                        const int32_t px = px0 + dx;
                        if (px < clip_x0 || px >= clip_x1 || px < 0 || px >= kFaceSize) continue;
                        if (rounded && dot_w >= 4 &&
                            ((dx == 0 || dx == dot_w - 1) && (dy == 0 || dy == dot_w - 1))) {
                            continue;
                        }
                        buf[py * kFaceSize + px] = packed;
                    }
                }
            }
        }
    }
}

void draw_winamp_btn(uint16_t * buf, int32_t x, int32_t y, int32_t w, int32_t h,
                     const char * label, Rgb led_col, bool has_led, int icon_kind = 0) {
    fill_round_rect_aa(buf, static_cast<float>(x), static_cast<float>(y),
                       static_cast<float>(w), static_cast<float>(h), 5.0f, kBtnShadow);
    fill_round_rect_aa(buf, static_cast<float>(x), static_cast<float>(y),
                       static_cast<float>(w) - 1.5f, static_cast<float>(h) - 1.5f, 5.0f, kBtnHi);
    fill_round_rect_aa(buf, static_cast<float>(x) + 1.5f, static_cast<float>(y) + 1.5f,
                       static_cast<float>(w) - 3.0f, static_cast<float>(h) - 3.0f, 4.0f, kBtnFace);
    if (has_led) {
        fill_round_rect_aa(buf, static_cast<float>(x) + 4.5f, static_cast<float>(y) + 4.5f,
                           4.0f, 4.0f, 1.5f, led_col);
    }

    const int32_t cx = x + w / 2;
    const int32_t cy = y + h / 2;
    const uint16_t dark = pack_rgb(kBtnText);
    if (icon_kind == 1) {  // |< Prev
        for (int32_t yy = cy - 6; yy <= cy + 6; ++yy) {
            for (int32_t xx = x + 14; xx < x + 17; ++xx) buf[yy * kFaceSize + xx] = dark;
        }
        for (int32_t row = -6; row <= 6; ++row) {
            const int32_t x_left = x + 19 + abs(row);
            for (int32_t xx = x_left; xx <= x + 31; ++xx) buf[(cy + row) * kFaceSize + xx] = dark;
        }
    } else if (icon_kind == 2) {  // > Play
        for (int32_t row = -6; row <= 6; ++row) {
            const int32_t x_right = x + 34 - abs(row) * 2;
            for (int32_t xx = x + 21; xx <= x_right; ++xx) buf[(cy + row) * kFaceSize + xx] = dark;
        }
    } else if (icon_kind == 3) {  // [] Stop
        fill_round_rect_aa(buf, static_cast<float>(cx - 6), static_cast<float>(cy - 6),
                           12.0f, 12.0f, 2.0f, kBtnText);
    } else if (icon_kind == 4) {  // >| Next
        for (int32_t row = -6; row <= 6; ++row) {
            const int32_t x_right = x + 27 - abs(row);
            for (int32_t xx = x + 15; xx <= x_right; ++xx) buf[(cy + row) * kFaceSize + xx] = dark;
        }
        for (int32_t yy = cy - 6; yy <= cy + 6; ++yy) {
            for (int32_t xx = x + 29; xx < x + 32; ++xx) buf[yy * kFaceSize + xx] = dark;
        }
    } else if (label != nullptr && label[0] != '\0') {
        draw_pixel_text(buf, label, static_cast<float>(cx) + (has_led ? 2.5f : 0.0f),
                        static_cast<float>(cy), 1.5f, kBtnText, 1, false);
    }
}

void draw_amp_titlebar(uint16_t * buf, const char * title) {
    const float ty = 56.0f;
    const size_t len = strlen(title);
    const float text_w = static_cast<float>(len) * (5.0f * 1.5f + 2.0f) - 2.0f;
    const int32_t left_end = kCenter - static_cast<int32_t>(ceilf(text_w * 0.5f)) - 8;
    const int32_t right_start = kCenter + static_cast<int32_t>(ceilf(text_w * 0.5f)) + 8;
    const int32_t left_start = (left_end - 26 < 146) ? 146 : (left_end - 26);
    const int32_t right_end = (right_start + 26 > 322) ? 322 : (right_start + 26);
    for (int line = -1; line <= 1; line += 2) {
        const float ly = ty + static_cast<float>(line) * 3.0f;
        for (int32_t px = left_start; px <= left_end; ++px) {
            buf[static_cast<int32_t>(ly) * kFaceSize + px] = pack_rgb(kWinampGold);
            buf[(static_cast<int32_t>(ly) + 1) * kFaceSize + px] = pack_rgb(kWinampGold);
        }
        for (int32_t px = right_start; px <= right_end; ++px) {
            buf[static_cast<int32_t>(ly) * kFaceSize + px] = pack_rgb(kWinampGold);
            buf[(static_cast<int32_t>(ly) + 1) * kFaceSize + px] = pack_rgb(kWinampGold);
        }
    }
    draw_pixel_text(buf, title, static_cast<float>(kCenter), ty, 1.5f, kBtnHi, 1, false);
}

void init_bezel_bricks() {
    if (s_bricks_initted) return;
    s_bricks_initted = true;
    const float span_rad = (172.0f * kPi) / 180.0f;
    const float left_start = (93.5f * kPi) / 180.0f;
    const float right_start = (86.5f * kPi) / 180.0f;
    const float step_rad = span_rad / static_cast<float>(kBezelBricks - 1U);
    const float r_track = 219.0f;

    const auto fill_side = [&](BrickBounds * arr, float start_a, float dir) {
        for (uint8_t i = 0; i < kBezelBricks; ++i) {
            const float a = start_a + dir * static_cast<float>(i) * step_rad;
            const float cx = static_cast<float>(kCenter) + cosf(a) * r_track;
            const float cy = static_cast<float>(kCenter) + sinf(a) * r_track;
            arr[i].cx = cx;
            arr[i].cy = cy;
            arr[i].cos_r = cosf(a + kPi * 0.5f);
            arr[i].sin_r = sinf(a + kPi * 0.5f);
            arr[i].x0 = static_cast<int32_t>(floorf(cx - 6.0f));
            arr[i].y0 = static_cast<int32_t>(floorf(cy - 6.0f));
            arr[i].x1 = static_cast<int32_t>(ceilf(cx + 6.0f));
            arr[i].y1 = static_cast<int32_t>(ceilf(cy + 6.0f));
        }
    };
    fill_side(s_left_bricks, left_start, +1.0f);
    fill_side(s_right_bricks, right_start, -1.0f);
}

void draw_single_bezel_brick(uint16_t * buf, const BrickBounds & b, bool lit, bool cap_grey) {
    // 6.6 x 5.4 micro rounded green brick; if cap_grey, outer 2.2px band is light grey.
    const float hw = 3.3f;
    const float hh = 2.7f;
    const float radius = 1.4f;
    const Rgb base_col = lit ? kWinampGreen : kBezelOff;

    for (int32_t py = b.y0; py <= b.y1; ++py) {
        if (py < 0 || py >= kFaceSize) continue;
        const float dy = py + 0.5f - b.cy;
        for (int32_t px = b.x0; px <= b.x1; ++px) {
            if (px < 0 || px >= kFaceSize) continue;
            const float dx = px + 0.5f - b.cx;
            // Transform into brick-local coordinates (lx tangent, ly outward-negative radial).
            const float lx = dx * b.cos_r + dy * b.sin_r;
            const float ly = -dx * b.sin_r + dy * b.cos_r;
            const float qx = fabsf(lx) - (hw - radius);
            const float qy = fabsf(ly) - (hh - radius);
            const float ox = fmaxf(qx, 0.0f);
            const float oy = fmaxf(qy, 0.0f);
            const float d = sqrtf(ox * ox + oy * oy) + fminf(fmaxf(qx, qy), 0.0f) - radius;
            if (d <= -0.35f) {
                Rgb c = base_col;
                if (cap_grey) c = (fabsf(lx) <= 1.5f || !lit) ? kPeakGrey : base_col;
                buf[py * kFaceSize + px] = pack_rgb(c);
            } else if (d < 0.45f) {
                Rgb c = base_col;
                if (cap_grey) c = (fabsf(lx) <= 1.5f || !lit) ? kPeakGrey : base_col;
                blend_px(buf, px, py, c, (0.45f - d) * 1.25f);
            }
        }
    }
}

void render_static_backdrop(uint16_t * dst, uint8_t kind) {
    fill_buf(dst, kFaceSize * kFaceSize, kVoidBlack);
    init_bezel_bricks();

    // Pre-paint dim bezel matrix off-state bricks into backdrop.
    for (uint8_t i = 0; i < kBezelBricks; ++i) {
        draw_single_bezel_brick(dst, s_left_bricks[i], false, false);
        draw_single_bezel_brick(dst, s_right_bricks[i], false, false);
    }

    // Inner Winamp dark slate chassis (r = 202) + outer crisp ring (r = 230).
    fill_circle_aa(dst, static_cast<float>(kCenter), static_cast<float>(kCenter), 202.0f, kSlateDark);
    stroke_circle_aa(dst, static_cast<float>(kCenter), static_cast<float>(kCenter), 202.0f, 2.0f, kSlateHi);
    stroke_circle_aa(dst, static_cast<float>(kCenter), static_cast<float>(kCenter), 230.0f, 2.0f, {22, 27, 40});

    if (kind == 0U) {
        // AMP WATCH main screen static chrome.
        draw_amp_titlebar(dst, "AMP WATCH");

        // Top compact status bar cavity.
        draw_black_lcd(dst, 114, 76, 240, 38, 10.0f);

        // Enlarged central Station & Music LCD (332x132).
        draw_black_lcd(dst, 68, 124, 332, 132, 14.0f);
        for (int32_t gy = 132; gy < 200; gy += 9) {
            for (int32_t gx = 78; gx < 394; gx += 9) {
                dst[gy * kFaceSize + gx] = pack_rgb(kDotGrid);
                dst[gy * kFaceSize + gx + 1] = pack_rgb(kDotGrid);
            }
        }
        // Embedded marquee groove at bottom of central LCD.
        fill_round_rect_aa(dst, 80.0f, 208.0f, 308.0f, 38.0f, 8.0f, {3, 7, 4});
        stroke_round_rect_aa(dst, 80.0f, 208.0f, 308.0f, 38.0f, 8.0f, 1.2f, kLcdBorder);

        // Thick Winamp volume slider cavity flanked by [V-] and [V+] keys.
        draw_black_lcd(dst, 128, 258, 212, 26, 7.0f);

        // Bottom Wi-Fi / Vol-Keys bar cavity.
        draw_black_lcd(dst, 108, 342, 252, 26, 9.0f);
    } else if (kind == 1U) {
        // AMP PLAYLIST static chrome (no enclosing outer rectangle around rows!).
        draw_amp_titlebar(dst, "AMP PLAYLIST");
        draw_winamp_btn(dst, 120, 352, 104, 28, "[A] BACK", kWinampGreen, true, 0);
        draw_winamp_btn(dst, 244, 352, 104, 28, "[B] TUNE", kBtnShadow, true, 0);
        draw_black_lcd(dst, 136, 388, 196, 20, 6.0f);
    } else {
        // SYSTEM 3-page hub static chrome.
        draw_amp_titlebar(dst, "AMP SYSTEM");
        draw_black_lcd(dst, 74, 88, 320, 236, 14.0f);
        draw_winamp_btn(dst, 120, 338, 104, 28, "[A] BACK", kWinampGreen, true, 0);
        draw_winamp_btn(dst, 244, 338, 104, 28, "[B] PAGE", kWinampAmber, true, 0);
        draw_black_lcd(dst, 136, 378, 196, 20, 6.0f);
    }
}

void ensure_backdrop(uint8_t kind) {
    if (s_backdrop_buf[kind] == nullptr) {
        s_backdrop_buf[kind] = alloc_rgb565_buffer(kFaceSize, kFaceSize);
    }
    if (!s_backdrop_built[kind] && s_backdrop_buf[kind] != nullptr) {
        render_static_backdrop(s_backdrop_buf[kind], kind);
        s_backdrop_built[kind] = true;
    }
}

void draw_aod_face(const State & st, bool first_aod) {
    if (s_face_buf == nullptr) return;
    if (first_aod) {
        fill_buf(s_face_buf, kFaceSize * kFaceSize, kVoidBlack);
    } else {
        for (int32_t py = 176; py < 282; ++py) {
            memset(s_face_buf + py * kFaceSize + 76, 0, 316U * sizeof(uint16_t));
        }
    }

    const int32_t shift_x = static_cast<int32_t>(st.stream_elapsed_s % 3U) - 1;
    const int32_t shift_y = static_cast<int32_t>((st.stream_elapsed_s / 3U) % 2U);

    char ch_txt[16] = "CH --";
    if (st.station_count > 0U) {
        snprintf(ch_txt, sizeof(ch_txt), "CH %02u",
                 static_cast<unsigned>((st.active_station % st.station_count) + 1U));
    }
    const Rgb dim_green = {24, 150, 56};
    const Rgb dim_gold = {130, 108, 42};
    draw_pixel_text(s_face_buf, ch_txt, static_cast<float>(kCenter + shift_x),
                    196.0f + static_cast<float>(shift_y), 4.0f, dim_green, 1, true);

    const char * sname =
        (st.station_count > 0U && st.station_names[st.active_station][0] != '\0')
            ? st.station_names[st.active_station]
            : "AMP WATCH";
    draw_pixel_text(s_face_buf, sname, static_cast<float>(kCenter + shift_x),
                    228.0f + static_cast<float>(shift_y), 1.8f, dim_gold, 1, false, 80, 388);

    // Dual compact Bass/Treble dim phosphor bars + Battery 24-dot bar.
    const uint8_t b_dots = static_cast<uint8_t>((st.radio_bass_level * 12U) / kBezelBricks);
    const uint8_t t_dots = static_cast<uint8_t>((st.radio_treble_level * 12U) / kBezelBricks);
    for (int i = 0; i < 12; ++i) {
        const Rgb bc = (i < b_dots) ? dim_green : Rgb{10, 26, 14};
        const Rgb tc = (i < t_dots) ? dim_green : Rgb{10, 26, 14};
        fill_round_rect_aa(s_face_buf,
                           static_cast<float>(104 + shift_x + (11 - i) * 10),
                           254.0f + static_cast<float>(shift_y), 7.0f, 5.0f, 1.0f, bc);
        fill_round_rect_aa(s_face_buf,
                           static_cast<float>(244 + shift_x + i * 10),
                           254.0f + static_cast<float>(shift_y), 7.0f, 5.0f, 1.0f, tc);
    }

    const uint8_t bat_bars = aod_battery_bars(st.battery_valid, st.battery_percent);
    for (int i = 0; i < 24; ++i) {
        const Rgb bc = (i < bat_bars) ? dim_gold : Rgb{22, 18, 10};
        fill_round_rect_aa(s_face_buf,
                           static_cast<float>(114 + shift_x + i * 10),
                           270.0f + static_cast<float>(shift_y), 7.0f, 4.0f, 1.0f, bc);
    }
    if (first_aod) {
        if (s_canvas != nullptr) lv_obj_invalidate(s_canvas);
    } else {
        invalidate_even_rect(76, 176, 392, 282);
    }
}

void draw_radio_header(const State & st, const uint16_t * bg) {
    restore_face_rect(bg, 116, 78, 236, 34);
    const bool playing = (st.radio_status == RadioStatus::Playing ||
                          st.radio_status == RadioStatus::Buffering);
    if (playing) {
        for (int32_t row = -5; row <= 5; ++row) {
            const int32_t x_right = 135 - abs(row) * 2;
            for (int32_t px = 125; px <= x_right; ++px) {
                s_face_buf[(95 + row) * kFaceSize + px] = pack_rgb(kWinampGreen);
            }
        }
    } else {
        fill_round_rect_aa(s_face_buf, 125.0f, 90.0f, 3.5f, 10.0f, 0.5f, kWinampGold);
        fill_round_rect_aa(s_face_buf, 130.5f, 90.0f, 3.5f, 10.0f, 0.5f, kWinampGold);
    }

    char ch_buf[12] = "CH --";
    if (st.station_count > 0U) {
        const uint8_t idx = st.active_station < st.station_count ? st.active_station : 0U;
        snprintf(ch_buf, sizeof(ch_buf), "CH %02u", static_cast<unsigned>(idx + 1U));
    }
    draw_pixel_text(s_face_buf, ch_buf, 140.0f, 95.0f, 1.65f, kWinampGold, 0, false);

    char up_buf[12];
    const uint32_t mins = (st.stream_elapsed_s / 60U) % 100U;
    const uint32_t secs = st.stream_elapsed_s % 60U;
    snprintf(up_buf, sizeof(up_buf), "%02u:%02u",
             static_cast<unsigned>(mins), static_cast<unsigned>(secs));
    draw_pixel_text(s_face_buf, up_buf, 224.0f, 95.0f, 1.65f, kWinampGreen, 1, false);

    char rate_buf[20];
    const unsigned khz = static_cast<unsigned>(st.radio_sample_hz > 0U ? st.radio_sample_hz / 1000U : 44U);
    if (st.radio_bitrate_kbps > 0U) {
        snprintf(rate_buf, sizeof(rate_buf), "%uK %uK",
                 static_cast<unsigned>(st.radio_bitrate_kbps), khz);
    } else {
        snprintf(rate_buf, sizeof(rate_buf), "%s %uK",
                 radio_codec_label(st.radio_codec), khz);
    }
    draw_pixel_text(s_face_buf, rate_buf, 345.0f, 95.0f, 1.35f, kWinampGreenSoft, 2, false);
    invalidate_even_rect(116, 78, 352, 112);
}

void draw_radio_mid_meta(const State & st, const uint16_t * bg) {
    restore_face_rect(bg, 76, 134, 316, 68);

    const bool playing = (st.radio_status == RadioStatus::Playing);
    const bool busy = (st.radio_status == RadioStatus::Connecting ||
                       st.radio_status == RadioStatus::Buffering);
    const Rgb pill_bg = playing ? Rgb{10, 42, 20} : (busy ? Rgb{42, 32, 8} : Rgb{34, 24, 16});
    const Rgb pill_fg = playing ? kWinampGreen : (busy ? kWinampAmber : kWinampGold);
    fill_round_rect_aa(s_face_buf, 312.0f, 137.0f, 74.0f, 23.0f, 7.0f, pill_bg);
    stroke_round_rect_aa(s_face_buf, 312.0f, 137.0f, 74.0f, 23.0f, 7.0f, 1.2f, pill_fg);

    const char * status_txt = "PAUSED";
    if (playing) status_txt = "ON AIR";
    else if (st.radio_status == RadioStatus::Connecting) status_txt = "CONN";
    else if (st.radio_status == RadioStatus::Buffering) status_txt = "BUFF";
    else if (st.radio_status == RadioStatus::Error) status_txt = "ERROR";
    draw_pixel_text(s_face_buf, status_txt, 349.0f, 148.5f, 1.4f, pill_fg, 1, false);

    const char * sname =
        (st.station_count > 0U && st.station_names[st.active_station][0] != '\0')
            ? st.station_names[st.active_station]
            : "AMP WATCH";
    draw_pixel_text(s_face_buf, station_subtitle(sname), 84.0f, 174.0f, 1.45f,
                    kWinampGreenSoft, 0, false, 80, 390);

    char meta_line[48];
    const unsigned buf_pct = static_cast<unsigned>(st.radio_buffer_pct);
    snprintf(meta_line, sizeof(meta_line), "%s STREAM  |  STEREO  |  BUF %u%%",
             st.radio_codec == RadioCodec::Aac ? "AAC" : "MP3", buf_pct);
    draw_pixel_text(s_face_buf, meta_line, 84.0f, 193.0f, 1.25f, kWinampGold, 0, false, 80, 390);
    invalidate_even_rect(76, 134, 392, 202);
}

void draw_radio_marquee(const State & st, const uint16_t * bg) {
    restore_face_rect(bg, 84, 211, 300, 32);

    char raw[kRadioTitleBytes + 48] = {};
    if (st.radio_status == RadioStatus::Error && st.radio_error[0] != '\0') {
        snprintf(raw, sizeof(raw), "STREAM ERROR: %s   ***   ", st.radio_error);
    } else if (st.radio_title[0] != '\0') {
        snprintf(raw, sizeof(raw), "%s   ***   ", st.radio_title);
    } else if (st.radio_status == RadioStatus::Connecting) {
        snprintf(raw, sizeof(raw), "CONNECTING TO STREAM...   ***   ");
    } else if (st.radio_status == RadioStatus::Buffering) {
        snprintf(raw, sizeof(raw), "BUFFERING STREAM (%u%%)...   ***   ",
                 static_cast<unsigned>(st.radio_buffer_pct));
    } else if (!st.wifi_connected) {
        snprintf(raw, sizeof(raw), "WIFI OFFLINE - PRESS [B] TO PLAY   ***   ");
    } else {
        snprintf(raw, sizeof(raw), "PRESS [>] TO PLAY   *   [B] NEXT CH   ***   ");
    }

    const size_t len = strlen(raw);
    const size_t offset = (len > 0U) ? (st.marquee_step % len) : 0U;
    char rotated[kRadioTitleBytes + 48] = {};
    if (len > 0U) {
        size_t pos = 0;
        for (size_t i = 0; i < len && pos + 1U < sizeof(rotated); ++i) {
            rotated[pos++] = raw[(offset + i) % len];
        }
        rotated[pos] = '\0';
    }
    draw_pixel_text(s_face_buf, rotated, 86.0f, 227.0f, 2.4f, kWinampGreen, 0, false, 84, 384);
    invalidate_even_rect(84, 211, 384, 243);
}

void draw_radio_lower(const State & st, const uint16_t * bg) {
    // 1. Thick Winamp volume slider flanked by chunky [V-] and [V+] buttons.
    restore_face_rect(bg, 74, 254, 320, 34);
    const uint8_t vol = clamp_volume_pct(st.radio_volume);
    draw_winamp_btn(s_face_buf, 76, 256, 46, 30, "V-", kVoidBlack, false, 0);

    const int32_t sl_x = 128, sl_y = 258, sl_w = 212, sl_h = 26;
    const float fill_w = fmaxf(8.0f, (static_cast<float>(vol) / 100.0f) * static_cast<float>(sl_w - 8));
    // Smooth Winamp amber -> green gradient along thickened filled track.
    for (int32_t py = sl_y + 5; py < sl_y + sl_h - 5; ++py) {
        const int32_t x_end = sl_x + 4 + static_cast<int32_t>(fill_w);
        for (int32_t px = sl_x + 4; px < x_end; ++px) {
            const float u = static_cast<float>(px - (sl_x + 4)) / static_cast<float>(sl_w - 8);
            const Rgb col = (u < 0.6f)
                                ? lerp_rgb(kWinampAmber, {136, 204, 40}, u / 0.6f)
                                : lerp_rgb({136, 204, 40}, kWinampGreen, (u - 0.6f) / 0.4f);
            s_face_buf[py * kFaceSize + px] = pack_rgb(col);
        }
    }
    const int32_t thumb_x = sl_x + 4 + ((sl_w - 34) * static_cast<int32_t>(vol)) / 100;
    draw_winamp_btn(s_face_buf, thumb_x, sl_y - 2, 26, 30, "||", kVoidBlack, false, 0);
    draw_winamp_btn(s_face_buf, 346, 256, 46, 30, "V+", kVoidBlack, false, 0);

    // 2. 6-Button Silver-Grey Transport + EQ + LIST Row (y=296..330).
    restore_face_rect(bg, 74, 294, 320, 38);
    const bool playing = (st.radio_status == RadioStatus::Playing ||
                          st.radio_status == RadioStatus::Buffering ||
                          st.radio_status == RadioStatus::Connecting);
    draw_winamp_btn(s_face_buf, 76, 296, 46, 34, nullptr, kVoidBlack, false, 1);
    draw_winamp_btn(s_face_buf, 126, 296, 50, 34, nullptr,
                    playing ? kWinampGreen : Rgb{58, 66, 61}, true, 2);
    draw_winamp_btn(s_face_buf, 180, 296, 50, 34, nullptr,
                    !playing ? kWinampAmber : Rgb{58, 66, 61}, !playing, 3);
    draw_winamp_btn(s_face_buf, 234, 296, 46, 34, nullptr, kVoidBlack, false, 4);
    draw_winamp_btn(s_face_buf, 284, 296, 52, 34, "EQ", kWinampGreen, true, 0);
    draw_winamp_btn(s_face_buf, 340, 296, 52, 34, "LIST", kWinampGreen, true, 0);

    // 3. Bottom Wi-Fi / Vol-Key banner + Interactive VOL / KEYS pill.
    restore_face_rect(bg, 110, 344, 248, 22);
    restore_face_rect(bg, 114, 372, 240, 30);

    char wifi_line[44];
    if (st.vol_key_mode) {
        snprintf(wifi_line, sizeof(wifi_line), "VOL KEYS: [A] -5%%  [B] +5%%");
        draw_pixel_text(s_face_buf, wifi_line, static_cast<float>(kCenter), 355.0f, 1.3f, kWinampGold, 1, false);
    } else if (st.wifi_connected) {
        snprintf(wifi_line, sizeof(wifi_line), "WIFI %d DBM * BUF %u%%",
                 static_cast<int>(st.wifi_rssi), static_cast<unsigned>(st.radio_buffer_pct));
        draw_pixel_text(s_face_buf, wifi_line, static_cast<float>(kCenter), 355.0f, 1.3f, kWinampGreen, 1, false);
    } else {
        snprintf(wifi_line, sizeof(wifi_line), "WIFI OFFLINE * HUB");
        draw_pixel_text(s_face_buf, wifi_line, static_cast<float>(kCenter), 355.0f, 1.3f, kWinampGreen, 1, false);
    }

    const Rgb pill_bg = st.vol_key_mode ? Rgb{16, 46, 24} : Rgb{14, 18, 28};
    const Rgb pill_edge = st.vol_key_mode ? kWinampGreen : kSlateHi;
    fill_round_rect_aa(s_face_buf, 124.0f, 374.0f, 220.0f, 24.0f, 7.0f, pill_bg);
    stroke_round_rect_aa(s_face_buf, 124.0f, 374.0f, 220.0f, 24.0f, 7.0f, 1.1f, pill_edge);

    char bot_line[52];
    snprintf(bot_line, sizeof(bot_line), "VOL %u%% | %s | %s",
             static_cast<unsigned>(vol), radio_eq_label(st.eq_mode),
             st.vol_key_mode ? "KEYS ON" : "KEYS");
    draw_pixel_text(s_face_buf, bot_line, static_cast<float>(kCenter), 386.0f, 1.25f,
                    st.vol_key_mode ? kWinampGreen : kBtnFace, 1, false);

    invalidate_even_rect(74, 254, 394, 400);
}

void draw_bezel_reactive(uint8_t want_bass, uint8_t want_treb, bool force_all, bool aod) {
    if (aod || s_face_buf == nullptr) return;
    init_bezel_bricks();

    const uint8_t b = want_bass > kBezelBricks ? kBezelBricks : want_bass;
    const uint8_t t = want_treb > kBezelBricks ? kBezelBricks : want_treb;

    if (b >= s_bass_peak) {
        s_bass_peak = b;
    } else if ((s_peak_decay_tick % 2U) == 0U && s_bass_peak > 0U) {
        --s_bass_peak;
    }
    if (t >= s_treb_peak) {
        s_treb_peak = t;
    } else if ((s_peak_decay_tick % 2U) == 0U && s_treb_peak > 0U) {
        --s_treb_peak;
    }
    ++s_peak_decay_tick;

    const uint8_t b_cap = s_bass_peak > 0U ? static_cast<uint8_t>(s_bass_peak - 1U) : 255U;
    const uint8_t t_cap = s_treb_peak > 0U ? static_cast<uint8_t>(s_treb_peak - 1U) : 255U;
    const uint8_t prev_b_cap = s_rendered_bass_pk > 0U ? static_cast<uint8_t>(s_rendered_bass_pk - 1U) : 255U;
    const uint8_t prev_t_cap = s_rendered_treb_pk > 0U ? static_cast<uint8_t>(s_rendered_treb_pk - 1U) : 255U;

    int32_t lx0 = kFaceSize, ly0 = kFaceSize, lx1 = -1, ly1 = -1;
    int32_t rx0 = kFaceSize, ry0 = kFaceSize, rx1 = -1, ry1 = -1;

    for (uint8_t i = 0; i < kBezelBricks; ++i) {
        const bool bl = (i < b);
        const bool bc = (i == b_cap);
        const bool prev_bl = (i < s_rendered_bass);
        const bool prev_bc = (i == prev_b_cap);
        if (force_all || bl != prev_bl || bc != prev_bc) {
            draw_single_bezel_brick(s_face_buf, s_left_bricks[i], bl, bc);
            if (s_left_bricks[i].x0 < lx0) lx0 = s_left_bricks[i].x0;
            if (s_left_bricks[i].y0 < ly0) ly0 = s_left_bricks[i].y0;
            if (s_left_bricks[i].x1 > lx1) lx1 = s_left_bricks[i].x1;
            if (s_left_bricks[i].y1 > ly1) ly1 = s_left_bricks[i].y1;
        }

        const bool tl = (i < t);
        const bool tc = (i == t_cap);
        const bool prev_tl = (i < s_rendered_treb);
        const bool prev_tc = (i == prev_t_cap);
        if (force_all || tl != prev_tl || tc != prev_tc) {
            draw_single_bezel_brick(s_face_buf, s_right_bricks[i], tl, tc);
            if (s_right_bricks[i].x0 < rx0) rx0 = s_right_bricks[i].x0;
            if (s_right_bricks[i].y0 < ry0) ry0 = s_right_bricks[i].y0;
            if (s_right_bricks[i].x1 > rx1) rx1 = s_right_bricks[i].x1;
            if (s_right_bricks[i].y1 > ry1) ry1 = s_right_bricks[i].y1;
        }
    }

    s_rendered_bass = b;
    s_rendered_treb = t;
    s_rendered_bass_pk = s_bass_peak;
    s_rendered_treb_pk = s_treb_peak;

    if (force_all) {
        invalidate_even_rect(0, 0, kFaceSize - 1, kFaceSize - 1);
    } else {
        if (lx1 >= lx0) invalidate_even_rect(lx0, ly0, lx1, ly1);
        if (rx1 >= rx0) invalidate_even_rect(rx0, ry0, rx1, ry1);
    }
}

void set_label_text_if_changed(lv_obj_t * label, const char * text) {
    if (label == nullptr || text == nullptr) return;
    const char * cur = lv_label_get_text(label);
    if (cur != nullptr && strcmp(cur, text) == 0) return;
    lv_label_set_text(label, text);
}

lv_obj_t * make_label(lv_obj_t * parent, const char * text, int32_t x, int32_t y,
                      int32_t w, int32_t h, const lv_font_t * font,
                      lv_color_t color, lv_text_align_t align = LV_TEXT_ALIGN_LEFT) {
    lv_obj_t * lbl = lv_label_create(parent);
    lv_label_set_text(lbl, text);
    lv_obj_set_pos(lbl, x, y);
    lv_obj_set_size(lbl, w, h);
    lv_obj_set_style_text_font(lbl, font, LV_PART_MAIN);
    lv_obj_set_style_text_color(lbl, color, LV_PART_MAIN);
    lv_obj_set_style_text_align(lbl, align, LV_PART_MAIN);
    lv_obj_set_style_pad_all(lbl, 0, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(lbl, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_label_set_long_mode(lbl, LV_LABEL_LONG_DOT);
    lv_obj_set_clickable(lbl, false);
    return lbl;
}

void reset_draw_caches() {
    s_header_cached = false;
    s_mid_cached = false;
    s_marquee_cached = false;
    s_marquee_status = RadioStatus::Stopped;
    s_lower_cached = false;
    s_pl_cards_cached = false;
}

void render_playlist_cards(const State & st, const uint16_t * bg) {
    const uint8_t cnt = st.station_count <= kMaxStations ? st.station_count : kMaxStations;
    const uint8_t sel = (cnt > 0U && st.browse_station < cnt) ? st.browse_station : 0U;
    uint8_t start = 0U;
    if (cnt > 5U && sel >= 2U) {
        start = static_cast<uint8_t>(sel - 2U);
        if (start + 5U > cnt) start = static_cast<uint8_t>(cnt - 5U);
    }

    const bool playing = (st.radio_status == RadioStatus::Playing ||
                          st.radio_status == RadioStatus::Buffering);

    if (!s_pl_cards_cached || s_pl_start != start || s_pl_sel != sel || s_pl_playing != playing) {
        s_pl_cards_cached = true;
        s_pl_start = start;
        s_pl_sel = sel;
        s_pl_playing = playing;

        restore_face_rect(bg, 46, 80, 376, 256);
        for (int r = 0; r < 5; ++r) {
            const uint8_t idx = static_cast<uint8_t>(start + r);
            if (idx >= cnt) {
                set_label_text_if_changed(s_pl_names[r], "");
                set_label_text_if_changed(s_pl_subs[r], "");
                set_label_text_if_changed(s_pl_tags[r], "");
                continue;
            }
            const int32_t ry = 82 + r * 52;
            const float dy = fabsf(static_cast<float>(ry + 22 - kCenter));
            const float half = sqrtf(fmaxf(0.0f, 186.0f * 186.0f - dy * dy));
            const int32_t x0 = static_cast<int32_t>(roundf(static_cast<float>(kCenter) - half));
            const int32_t w = static_cast<int32_t>(roundf(half * 2.0f));
            const bool is_sel = (idx == sel);
            const bool is_active = (idx == st.active_station);

            fill_round_rect_aa(s_face_buf, static_cast<float>(x0), static_cast<float>(ry),
                               static_cast<float>(w), 44.0f, 11.0f,
                               is_sel ? kWinampGreenDim : Rgb{5, 7, 8});
            stroke_round_rect_aa(s_face_buf, static_cast<float>(x0), static_cast<float>(ry),
                                 static_cast<float>(w), 44.0f, 11.0f,
                                 is_sel ? 1.6f : 1.0f,
                                 is_sel ? kWinampGreen : Rgb{30, 40, 34});

            char name_line[40];
            snprintf(name_line, sizeof(name_line), "%u. %s",
                     static_cast<unsigned>(idx + 1U),
                     st.station_names[idx][0] != '\0' ? st.station_names[idx] : "STATION");
            const Rgb name_col = is_sel ? kWhite : kWinampGreen;
            lv_obj_set_pos(s_pl_names[r], x0 + 14, ry + 5);
            lv_obj_set_size(s_pl_names[r], w - 92, 18);
            lv_obj_set_style_text_color(s_pl_names[r],
                                        lv_color_make(name_col.r, name_col.g, name_col.b),
                                        LV_PART_MAIN);
            set_label_text_if_changed(s_pl_names[r], name_line);

            const char * sname_raw =
                st.station_names[idx][0] != '\0' ? st.station_names[idx] : "WEB RADIO";
            lv_obj_set_pos(s_pl_subs[r], x0 + 14, ry + 24);
            lv_obj_set_size(s_pl_subs[r], w - 32, 14);
            lv_obj_set_style_text_color(
                s_pl_subs[r],
                is_sel ? lv_color_hex(0xD5E8DA) : lv_color_hex(0x18943A),
                LV_PART_MAIN);
            set_label_text_if_changed(s_pl_subs[r], station_subtitle(sname_raw));

            lv_obj_set_pos(s_pl_tags[r], x0 + w - 80, ry + 7);
            lv_obj_set_size(s_pl_tags[r], 66, 15);
            if (is_active && playing) {
                lv_obj_set_style_text_color(s_pl_tags[r], lv_color_hex(0xD4AE52), LV_PART_MAIN);
                set_label_text_if_changed(s_pl_tags[r], "> LIVE");
            } else {
                lv_obj_set_style_text_color(s_pl_tags[r], lv_color_hex(0x3BD464), LV_PART_MAIN);
                set_label_text_if_changed(s_pl_tags[r], is_active ? "ACTIVE" : "READY");
            }
        }
        invalidate_even_rect(46, 80, 422, 336);
    }

    restore_face_rect(bg, 140, 390, 188, 16);
    char info[40];
    if (st.wifi_connected) {
        snprintf(info, sizeof(info), "VOL %u%% * WIFI %d DBM",
                 static_cast<unsigned>(st.radio_volume), static_cast<int>(st.wifi_rssi));
    } else {
        snprintf(info, sizeof(info), "VOL %u%% * WIFI OFFLINE",
                 static_cast<unsigned>(st.radio_volume));
    }
    draw_pixel_text(s_face_buf, info, static_cast<float>(kCenter), 398.0f, 1.25f, kWinampGreen, 1, false);
    invalidate_even_rect(140, 390, 328, 406);
}

void render_system_pages(const State & st, const uint16_t * bg) {
    char lines[5][44] = {};
    const uint8_t sub = st.sys_subpage % 3U;
    if (sub == 0U) {
        snprintf(lines[0], sizeof(lines[0]), "AMP WATCH  DIAG 1/3 %s",
                 st.safe_mode ? "[SAFE]" : "");
        snprintf(lines[1], sizeof(lines[1]), "BAT %u%% %umV%s  USB %umV",
                 static_cast<unsigned>(st.battery_percent),
                 static_cast<unsigned>(st.battery_mv),
                 st.battery_charging ? "+" : "",
                 static_cast<unsigned>(st.vbus_mv));
        snprintf(lines[2], sizeof(lines[2]), "WIFI %s %ddBm  %s %uK",
                 st.wifi_connected ? "ON" : "OFF",
                 static_cast<int>(st.wifi_rssi),
                 radio_status_label(st.radio_status),
                 static_cast<unsigned>(st.radio_bitrate_kbps));
        snprintf(lines[3], sizeof(lines[3]), "RAM %uK PSRAM %uK %uMHz",
                 static_cast<unsigned>(st.free_dram_kb),
                 static_cast<unsigned>(st.free_psram_kb),
                 static_cast<unsigned>(st.cpu_mhz));
        snprintf(lines[4], sizeof(lines[4]), "%s",
                 st.coredump_present
                     ? "COREDUMP! OPEN WEB HUB"
                     : (st.sound_enabled ? "SND:ON  HOLD B: MUTE"
                                         : "SND:MUTE HOLD B: UNMUTE"));
    } else if (sub == 1U) {
        if (st.log_line_count == 0U) {
            snprintf(lines[0], sizeof(lines[0]), "EVENT RING LOG (2/3)");
            snprintf(lines[1], sizeof(lines[1]), "(no entries recorded yet)");
        } else {
            for (int i = 0; i < 5; ++i) {
                if (i < st.log_line_count) snprintf(lines[i], sizeof(lines[i]), "%s", st.log_lines[i]);
            }
        }
    } else {
        if (st.portal_active) {
            snprintf(lines[0], sizeof(lines[0]), "AP: %s",
                     st.portal_ssid[0] != '\0' ? st.portal_ssid : "RADIO-SW");
            snprintf(lines[1], sizeof(lines[1]), "AP PW: %s",
                     st.portal_pass[0] != '\0' ? st.portal_pass : "--------");
            snprintf(lines[2], sizeof(lines[2]), "URL: http://%s",
                     st.portal_ip[0] != '\0' ? st.portal_ip : "192.168.4.1");
            snprintf(lines[3], sizeof(lines[3]), "SETUP KEY: %s",
                     st.portal_key[0] != '\0' ? st.portal_key : "--------");
            snprintf(lines[4], sizeof(lines[4]), "HOLD B: CLOSE PORTAL");
        } else {
            snprintf(lines[0], sizeof(lines[0]), "WEB & USB STATION HUB (3/3)");
            snprintf(lines[1], sizeof(lines[1]), "HOTSPOT: OFF (HOLD B: AP)");
            snprintf(lines[2], sizeof(lines[2]), "EQ:%s CH:%u/%u VOL:%u%%",
                     radio_eq_label(st.eq_mode),
                     static_cast<unsigned>(st.active_station + 1U),
                     static_cast<unsigned>(st.station_count),
                     static_cast<unsigned>(st.radio_volume));
            snprintf(lines[3], sizeof(lines[3]), "HAP:%s TLT:%s SHK:%s",
                     st.haptic_enabled ? "Y" : "N",
                     st.tilt_wake_enabled ? "Y" : "N",
                     st.shake_skip_enabled ? "Y" : "N");
            snprintf(lines[4], sizeof(lines[4]), "HUB: USB SERIAL OR WI-FI");
        }
    }
    for (int i = 0; i < 5; ++i) {
        set_label_text_if_changed(s_sys_lines[i], lines[i]);
    }

    restore_face_rect(bg, 140, 380, 188, 16);
    char info[40];
    snprintf(info, sizeof(info), "PAGE %u/3 * STRK %u",
             static_cast<unsigned>((st.sys_subpage % 3U) + 1U),
             static_cast<unsigned>(st.boot_strikes));
    draw_pixel_text(s_face_buf, info, static_cast<float>(kCenter), 388.0f, 1.25f, kWinampGreen, 1, false);
    invalidate_even_rect(140, 380, 328, 396);
}

void render_now() {
    if (!s_has_state || s_face_buf == nullptr) return;
    const State & st = s_last_state;

    // AOD mode: ultra-minimal #000000 phosphor readout.
    if (st.aod_active) {
        const bool first_aod = !s_rendered_aod;
        if (first_aod) {
            lv_obj_set_hidden(s_station_label, true);
            lv_obj_set_hidden(s_pl_group, true);
            lv_obj_set_hidden(s_sys_group, true);
            s_rendered_aod = true;
            reset_draw_caches();
        }
        draw_aod_face(st, first_aod);
        return;
    }

    const bool aod_just_exited = s_rendered_aod;
    s_rendered_aod = false;

    const uint8_t kind =
        (s_mode == FaceMode::Radio) ? 0U : (s_mode == FaceMode::Presets ? 1U : 2U);
    ensure_backdrop(kind);
    const uint16_t * bg = s_backdrop_buf[kind];
    if (bg == nullptr) return;

    const bool mode_changed = !s_has_rendered_frame || aod_just_exited || (s_mode != s_rendered_mode);
    if (mode_changed) {
        memcpy(s_face_buf, bg,
               static_cast<size_t>(kFaceSize) * static_cast<size_t>(kFaceSize) * sizeof(uint16_t));
        s_has_rendered_frame = true;
        s_rendered_mode = s_mode;
        reset_draw_caches();
        s_rendered_bass = 255;
        s_rendered_treb = 255;
        s_bass_peak = 0;
        s_treb_peak = 0;
    }

    lv_obj_set_hidden(s_station_label, s_mode != FaceMode::Radio);
    lv_obj_set_hidden(s_pl_group, s_mode != FaceMode::Presets);
    lv_obj_set_hidden(s_sys_group, s_mode != FaceMode::System);

    // Track RadioBay key changes (increments only on station/status/codec/wifi/buf changes).
    const RadioBayKey bay_key = compute_radio_bay_key(st);
    const bool bay_dirty = !s_bay_cached || (s_cached_bay_key != bay_key);
    if (bay_dirty) {
        s_bay_cached = true;
        s_cached_bay_key = bay_key;
        ++s_bay_render_count;
    }

    // Update sound-reactive bezel bricks cleanly (0..46 per side).
    draw_bezel_reactive(st.radio_bass_level, st.radio_treble_level, mode_changed, false);

    if (s_mode == FaceMode::Presets) {
        render_playlist_cards(st, bg);
        return;
    }
    if (s_mode == FaceMode::System) {
        render_system_pages(st, bg);
        return;
    }

    // Main AMP WATCH screen updates (only dirty strips redrawn).
    const uint8_t ch_idx =
        (st.station_count > 0U && st.active_station < st.station_count) ? st.active_station : 0U;
    const char * sname =
        (st.station_count > 0U && st.station_names[ch_idx][0] != '\0')
            ? st.station_names[ch_idx]
            : "AMP WATCH";

    set_label_text_if_changed(s_station_label, sname);

    if (!s_header_cached || s_hdr_ch != ch_idx || s_hdr_status != st.radio_status ||
        s_hdr_elapsed != st.stream_elapsed_s || s_hdr_kbps != st.radio_bitrate_kbps ||
        s_hdr_hz != st.radio_sample_hz) {
        s_header_cached = true;
        s_hdr_ch = ch_idx;
        s_hdr_status = st.radio_status;
        s_hdr_elapsed = st.stream_elapsed_s;
        s_hdr_kbps = st.radio_bitrate_kbps;
        s_hdr_hz = st.radio_sample_hz;
        draw_radio_header(st, bg);
    }

    const uint8_t buf_q = static_cast<uint8_t>((st.radio_buffer_pct / 4U) * 4U);
    if (!s_mid_cached || s_mid_status != st.radio_status || s_mid_codec != st.radio_codec ||
        s_mid_buf_pct != buf_q || strncmp(s_mid_name, sname, kStationNameBytes) != 0) {
        s_mid_cached = true;
        s_mid_status = st.radio_status;
        s_mid_codec = st.radio_codec;
        s_mid_buf_pct = buf_q;
        snprintf(s_mid_name, sizeof(s_mid_name), "%s", sname);
        draw_radio_mid_meta(st, bg);
    }

    if (!s_marquee_cached || s_marquee_step_drawn != st.marquee_step ||
        strncmp(s_marquee_text, st.radio_title, sizeof(s_marquee_text)) != 0 ||
        s_marquee_status != st.radio_status) {
        s_marquee_cached = true;
        s_marquee_step_drawn = st.marquee_step;
        s_marquee_status = st.radio_status;
        snprintf(s_marquee_text, sizeof(s_marquee_text), "%s", st.radio_title);
        draw_radio_marquee(st, bg);
    }

    if (!s_lower_cached || s_low_vol != st.radio_volume || s_low_eq != st.eq_mode ||
        s_low_wifi != st.wifi_connected || s_low_rssi != st.wifi_rssi ||
        s_low_buf != buf_q || s_low_status != st.radio_status ||
        s_low_vol_keys != st.vol_key_mode) {
        s_lower_cached = true;
        s_low_vol = st.radio_volume;
        s_low_eq = st.eq_mode;
        s_low_wifi = st.wifi_connected;
        s_low_rssi = st.wifi_rssi;
        s_low_buf = buf_q;
        s_low_status = st.radio_status;
        s_low_vol_keys = st.vol_key_mode;
        draw_radio_lower(st, bg);
    }
}

void emit_touch(TouchAction act, int32_t val = 0) {
    if (s_touch_cb != nullptr && act != TouchAction::None) {
        s_touch_cb(act, val);
    }
}

void on_root_event(lv_event_t * ev) {
    const lv_event_code_t code = lv_event_get_code(ev);
    lv_indev_t * indev = lv_indev_active();
    if (indev == nullptr) return;
    lv_point_t pt{};
    lv_indev_get_point(indev, &pt);

    if (s_has_state && s_last_state.aod_active) {
        if (code == LV_EVENT_CLICKED) emit_touch(TouchAction::None, 0);
        return;
    }

    if (s_mode == FaceMode::Radio && pt.y >= 248 && pt.y <= 292) {
        if (pt.x >= 68 && pt.x <= 126) {
            if (code == LV_EVENT_CLICKED) emit_touch(TouchAction::VolDown, 0);
            return;
        }
        if (pt.x >= 127 && pt.x <= 342) {
            if (code == LV_EVENT_PRESSING || code == LV_EVENT_CLICKED) {
                int32_t pct = ((pt.x - 132) * 100) / 204;
                if (pct < 0) pct = 0;
                if (pct > 100) pct = 100;
                emit_touch(TouchAction::SetVolumePct, pct);
            }
            return;
        }
        if (pt.x >= 343 && pt.x <= 400) {
            if (code == LV_EVENT_CLICKED) emit_touch(TouchAction::VolUp, 0);
            return;
        }
    }

    if (code != LV_EVENT_CLICKED) return;

    if (s_mode == FaceMode::Presets) {
        if (pt.y >= 82 && pt.y < 342) {
            const int32_t row = (pt.y - 82) / 52;
            if (row >= 0 && row < 5) emit_touch(TouchAction::SelectStationOffset, row);
            return;
        }
        if (pt.y >= 346 && pt.y <= 386) {
            if (pt.x < kCenter) emit_touch(TouchAction::TogglePlaylist, 0);
            else emit_touch(TouchAction::NextStation, 0);
        }
        return;
    }

    if (s_mode == FaceMode::System) {
        if (pt.y >= 332 && pt.y <= 372) {
            if (pt.x < kCenter) emit_touch(TouchAction::ToggleSystem, 0);
            else emit_touch(TouchAction::NextStation, 0);  // System uses BtnB/NextStation slot to advance subpage cleanly.
        }
        return;
    }

    // Main screen 6-button row (Transport + EQ + LIST) and footer Vol-Keys pill.
    if (pt.y >= 294 && pt.y <= 338) {
        if (pt.x >= 72 && pt.x < 124) emit_touch(TouchAction::PrevStation, 0);
        else if (pt.x >= 124 && pt.x < 178) emit_touch(TouchAction::Play, 0);
        else if (pt.x >= 178 && pt.x < 232) emit_touch(TouchAction::Stop, 0);
        else if (pt.x >= 232 && pt.x < 282) emit_touch(TouchAction::NextStation, 0);
        else if (pt.x >= 282 && pt.x < 338) emit_touch(TouchAction::CycleEq, 0);
        else if (pt.x >= 338 && pt.x <= 398) emit_touch(TouchAction::TogglePlaylist, 0);
        return;
    }
    if (pt.y >= 368 && pt.y <= 410 && pt.x >= 110 && pt.x <= 358) {
        emit_touch(TouchAction::ToggleVolKeys, 0);
        return;
    }
}

}  // namespace

bool RadioBayKey::operator==(const RadioBayKey & o) const {
    return valid == o.valid && status == o.status && codec == o.codec &&
           bitrate_kbps == o.bitrate_kbps && buffer_pct == o.buffer_pct &&
           active_station == o.active_station &&
           wifi_connected == o.wifi_connected &&
           strncmp(error_msg, o.error_msg, sizeof(error_msg)) == 0;
}

RadioBayKey compute_radio_bay_key(const State & state) {
    RadioBayKey key{};
    key.valid = true;
    key.status = state.radio_status;
    key.codec = state.radio_codec;
    key.bitrate_kbps = state.radio_bitrate_kbps;
    key.buffer_pct = state.radio_buffer_pct;
    key.active_station = state.active_station;
    key.wifi_connected = state.wifi_connected;
    snprintf(key.error_msg, sizeof(key.error_msg), "%s", state.radio_error);
    return key;
}

uint32_t radio_bay_render_count() {
    return s_bay_render_count;
}

void create(lv_obj_t * parent) {
    s_has_rendered_frame = false;
    s_rendered_aod = false;
    s_bay_cached = false;
    reset_draw_caches();
    s_root = lv_obj_create(parent);
    lv_obj_remove_style_all(s_root);
    lv_obj_set_pos(s_root, 0, 0);
    lv_obj_set_size(s_root, kFaceSize, kFaceSize);
    lv_obj_set_style_bg_color(s_root, lv_color_hex(0x000000), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(s_root, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_add_event_cb(s_root, on_root_event, LV_EVENT_CLICKED, nullptr);
    lv_obj_add_event_cb(s_root, on_root_event, LV_EVENT_PRESSING, nullptr);

    s_face_buf = alloc_rgb565_buffer(kFaceSize, kFaceSize);
    if (s_face_buf != nullptr) {
        fill_buf(s_face_buf, kFaceSize * kFaceSize, kVoidBlack);
    } else {
        watch::log_push("Canvas alloc failed");
#ifdef ARDUINO
        Serial.println("[ui] ERROR: face canvas allocation failed.");
#endif
    }

    s_canvas = lv_canvas_create(s_root);
    lv_obj_set_pos(s_canvas, 0, 0);
    lv_obj_set_size(s_canvas, kFaceSize, kFaceSize);
    if (s_face_buf != nullptr) {
        lv_canvas_set_buffer(s_canvas, s_face_buf, kFaceSize, kFaceSize, LV_COLOR_FORMAT_RGB565);
    }
    lv_obj_set_clickable(s_canvas, false);

    // Station Name overlay in Main LCD (LVGL crisp Montserrat 20 White).
    s_station_label = make_label(s_root, "AMP WATCH", 84, 138, 222, 24,
                                 &lv_font_montserrat_20, lv_color_hex(0xFFFFFF),
                                 LV_TEXT_ALIGN_LEFT);

    // Playlist LVGL label pool (positioned dynamically along curved chords).
    s_pl_group = lv_obj_create(s_root);
    lv_obj_remove_style_all(s_pl_group);
    lv_obj_set_pos(s_pl_group, 0, 0);
    lv_obj_set_size(s_pl_group, kFaceSize, kFaceSize);
    lv_obj_set_style_bg_opa(s_pl_group, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_clickable(s_pl_group, false);
    for (int r = 0; r < 5; ++r) {
        s_pl_names[r] = make_label(s_pl_group, "", 60, 86 + r * 52, 200, 18,
                                   &lv_font_montserrat_14, lv_color_hex(0x00FF3B));
        s_pl_subs[r] = make_label(s_pl_group, "", 60, 105 + r * 52, 240, 14,
                                  &lv_font_montserrat_12, lv_color_hex(0x18943A));
        s_pl_tags[r] = make_label(s_pl_group, "", 280, 88 + r * 52, 66, 15,
                                  &lv_font_montserrat_12, lv_color_hex(0x3BD464),
                                  LV_TEXT_ALIGN_RIGHT);
    }
    lv_obj_set_hidden(s_pl_group, true);

    // System 5-line diagnostics/log/portal labels inside LCD card (74, 88, 320, 236).
    s_sys_group = lv_obj_create(s_root);
    lv_obj_remove_style_all(s_sys_group);
    lv_obj_set_pos(s_sys_group, 86, 100);
    lv_obj_set_size(s_sys_group, 296, 212);
    lv_obj_set_style_bg_opa(s_sys_group, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_clickable(s_sys_group, false);
    for (int i = 0; i < 5; ++i) {
        s_sys_lines[i] = make_label(s_sys_group, "", 0, i * 40, 296, 24,
                                    &lv_font_montserrat_14,
                                    i == 0 ? lv_color_hex(0xFFFFFF) : lv_color_hex(0x00FF3B));
    }
    lv_obj_set_hidden(s_sys_group, true);
}

void set_state(const State & state) {
    s_last_state = state;
    s_has_state = true;
    render_now();
}

void cycle_mode() {
    switch (s_mode) {
        case FaceMode::Radio: s_mode = FaceMode::Presets; break;
        case FaceMode::Presets: s_mode = FaceMode::Radio; break;
        case FaceMode::System: s_mode = FaceMode::Radio; break;
    }
    render_now();
}

void set_mode(FaceMode mode) {
    s_mode = mode;
    render_now();
}

FaceMode current_mode() {
    return s_mode;
}

void set_el_backlight(bool on) {
    s_el_on = on;
}

void toggle_el_backlight() {
    s_el_on = !s_el_on;
}

bool el_backlight_active() {
    return s_el_on;
}

void set_touch_cb(void (*cb)(TouchAction action, int32_t value)) {
    s_touch_cb = cb;
}

}  // namespace ui
}  // namespace watch
