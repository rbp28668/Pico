// Stands in for the parts of the Pico SDK that the tested code uses. Time only
// passes when a test says so, and the PIO and DMA calls record what would have
// been sent to the LEDs.

#pragma once

#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <vector>

typedef unsigned int uint;

// ------------------------------------------------------------------- Time ---

typedef uint64_t absolute_time_t;       // microseconds
inline uint64_t now_us = 1000000;

inline absolute_time_t get_absolute_time() { return now_us; }
inline uint32_t time_us_32() { return (uint32_t)now_us; }
inline absolute_time_t make_timeout_time_us(uint64_t us) { return now_us + us; }
inline absolute_time_t make_timeout_time_ms(uint32_t ms) { return now_us + ms * 1000ull; }
inline bool time_reached(absolute_time_t t) { return now_us >= t; }
inline int64_t absolute_time_diff_us(absolute_time_t from, absolute_time_t to) { return (int64_t)(to - from); }
inline absolute_time_t delayed_by_us(absolute_time_t t, uint64_t us) { return t + us; }
inline void busy_wait_until(absolute_time_t t) { if (t > now_us) now_us = t; }
inline void sleep_ms(uint32_t ms) { now_us += ms * 1000ull; }

// Alarms never go off.
typedef int32_t alarm_id_t;
inline alarm_id_t add_alarm_in_ms(uint32_t, int64_t (*)(alarm_id_t, void*), void*, bool) { return 1; }
inline bool cancel_alarm(alarm_id_t) { return true; }

// Newlib has this but glibc doesn't.
inline char* itoa(int value, char* buffer, int) { sprintf(buffer, "%d", value); return buffer; }

// ------------------------------------------------------------------- LEDs ---

// What the LEDs have been sent.
struct FakeLeds {
    uint pin = 0;
    float bitRate = 0;
    bool white = false;
    std::vector<uint32_t> frame;        // latest frame, as sent
    int frames = 0;
    uint64_t finished = 0;              // when the latest frame has been clocked out
    int64_t shortestGap = INT64_MAX;    // least time between frames, us

    void send(const volatile uint32_t* data, uint count) {
        if (frames) {
            int64_t gap = (int64_t)(now_us - finished);
            if (gap < shortestGap) shortestGap = gap;
        }
        frame.assign(data, data + count);
        finished = now_us + (uint64_t)(count * (white ? 32 : 24) * 1e6 / bitRate);
        ++frames;
    }
};
inline FakeLeds leds_out;

struct pio_hw_t { volatile uint32_t txf[4]; };
typedef pio_hw_t* PIO;
inline pio_hw_t fake_pio0;
#define pio0 (&fake_pio0)
struct pio_program {};
inline pio_program ws2812_program;
inline int pio_claim_unused_sm(PIO, bool) { return 0; }
inline void pio_sm_unclaim(PIO, uint) {}
inline void pio_sm_set_enabled(PIO, uint, bool) {}
inline uint pio_add_program(PIO, const pio_program*) { return 0; }
inline void pio_remove_program(PIO, const pio_program*, uint) {}
inline uint pio_get_dreq(PIO, uint, bool) { return 0; }
inline void ws2812_program_init(PIO, uint, uint, uint pin, float frequency, bool rgbw) {
    leds_out.pin = pin;
    leds_out.bitRate = frequency;
    leds_out.white = rgbw;
}

struct dma_channel_config {};
enum dma_channel_transfer_size { DMA_SIZE_8, DMA_SIZE_16, DMA_SIZE_32 };
inline void channel_config_set_bswap(dma_channel_config*, bool) {}
inline void channel_config_set_dreq(dma_channel_config*, uint) {}
inline void channel_config_set_enable(dma_channel_config*, bool) {}
inline void channel_config_set_high_priority(dma_channel_config*, bool) {}
inline void channel_config_set_read_increment(dma_channel_config*, bool) {}
inline void channel_config_set_transfer_data_size(dma_channel_config*, dma_channel_transfer_size) {}
inline void channel_config_set_write_increment(dma_channel_config*, bool) {}
inline int dma_claim_unused_channel(bool) { return 0; }
inline void dma_channel_claim(uint) {}
inline void dma_channel_unclaim(uint) {}
inline dma_channel_config dma_channel_get_default_config(uint) { return {}; }
inline dma_channel_config dma_get_channel_config(uint) { return {}; }
inline void dma_channel_abort(uint) {}
inline void dma_channel_configure(uint, const dma_channel_config*, volatile void*, const volatile void*, uint, bool) {}
inline bool dma_channel_is_busy(uint) { return false; }
inline void dma_channel_set_config(uint, const dma_channel_config*, bool) {}
inline void dma_channel_set_read_addr(uint, const volatile void*, bool) {}
inline void dma_channel_set_trans_count(uint, uint32_t, bool) {}
inline void dma_channel_set_write_addr(uint, volatile void*, bool) {}
inline void dma_channel_start(uint) {}
inline void dma_channel_wait_for_finish_blocking(uint) {}
inline void dma_channel_transfer_to_buffer_now(uint, volatile void*, uint32_t) {}
inline void dma_channel_transfer_from_buffer_now(uint, const volatile void* data, uint32_t count) {
    leds_out.send((const volatile uint32_t*)data, count);
}

// ------------------------------------------------------------------ Queue ---

struct queue_t {
    uint itemSize;
    uint capacity;
    std::deque<std::vector<char>> items;
};
inline void queue_init(queue_t* q, uint itemSize, uint capacity) { q->itemSize = itemSize; q->capacity = capacity; }
inline bool queue_is_empty(queue_t* q) { return q->items.empty(); }
inline bool queue_try_add(queue_t* q, const void* item) {
    if (q->items.size() >= q->capacity) return false;
    q->items.emplace_back((const char*)item, (const char*)item + q->itemSize);
    return true;
}
inline bool queue_try_remove(queue_t* q, void* item) {
    if (q->items.empty()) return false;
    memcpy(item, q->items.front().data(), q->itemSize);
    q->items.pop_front();
    return true;
}
