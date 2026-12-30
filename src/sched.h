// Timing core. Pure C, no hardware dependencies, no allocation.
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define KJ_QUEUE 256
#define KJ_KEYS 6      // simultaneous keys in a boot protocol report
#define KJ_IFACES 4    // keyboard interfaces merged on the input side

typedef struct { uint8_t mods, reserved, keys[KJ_KEYS]; } kj_report_t;

typedef struct {
  uint32_t base_delay, slot_min, slot_max, dwell_min, dwell_max;
  uint32_t gap_min, gap_max, hold_tail_max, catchup;
  uint32_t batch_idle, batch_max;
  uint8_t toggle_mods, toggle_key;
  bool enabled;
  uint32_t (*rand32)(void);
} kj_config_t;

typedef struct {
  uint64_t at;            // arrival time
  uint32_t seq, release_seq;
  uint8_t key;            // HID usage, 0xE0..0xE7 for modifiers
  bool down, released;    // released: real key-up already seen
} kj_event_t;

typedef struct {
  uint64_t up_at;
  uint32_t release_seq;
  uint8_t key;            // 0 = free
  bool released;
} kj_active_t;

typedef struct {
  kj_config_t cfg;
  kj_event_t q[KJ_QUEUE];
  unsigned head, count;
  kj_active_t active[KJ_KEYS];
  kj_report_t in[KJ_IFACES], out;
  uint64_t next_slot, next_in_slot;
  uint64_t last_press;
  unsigned batch_left;    // events left in the batch being replayed
  uint32_t seq;
  bool slot_open;
  uint32_t dropped;
} kj_t;

kj_config_t kj_default_config(uint32_t (*rand32)(void));
void kj_init(kj_t *s, const kj_config_t *cfg, uint64_t now);
// Feed a report from the real keyboard.
void kj_input(kj_t *s, unsigned iface, const kj_report_t *r, uint64_t now);
// Release everything held by one keyboard (it was unplugged).
void kj_unplug(kj_t *s, unsigned iface, uint64_t now);
// Advance. At most one change per call; true means s->out must be sent.
bool kj_poll(kj_t *s, uint64_t now);
