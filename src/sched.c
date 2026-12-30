#include "sched.h"
#include <string.h>
#include "config.h"

kj_config_t kj_default_config(uint32_t (*rand32)(void)) {
  return (kj_config_t){
      .base_delay = KJ_BASE_DELAY_US, .slot_min = KJ_SLOT_MIN_US,
      .slot_max = KJ_SLOT_MAX_US,     .dwell_min = KJ_DWELL_MIN_US,
      .dwell_max = KJ_DWELL_MAX_US,   .gap_min = KJ_GAP_MIN_US,
      .gap_max = KJ_GAP_MAX_US,       .hold_tail_max = KJ_HOLD_TAIL_MAX_US,
      .catchup = KJ_CATCHUP_US,       .batch_idle = KJ_BATCH_IDLE_US,
      .batch_max = KJ_BATCH_MAX_US,   .toggle_mods = KJ_TOGGLE_MODS,
      .toggle_key = KJ_TOGGLE_KEY,    .enabled = KJ_START_ENABLED,
      .rand32 = rand32};
}

static uint32_t between(kj_t *s, uint32_t lo, uint32_t hi) {
  if (hi <= lo) return lo;
  return lo + (uint32_t)(((uint64_t)s->cfg.rand32() * (hi - lo + 1)) >> 32);
}

static bool is_mod(uint8_t k) { return k >= 0xE0 && k <= 0xE7; }
static kj_event_t *at(kj_t *s, unsigned i) { return &s->q[(s->head + i) % KJ_QUEUE]; }

static bool has(const kj_report_t *r, uint8_t key) {
  for (int i = 0; i < KJ_KEYS; i++) if (r->keys[i] == key) return true;
  return false;
}

void kj_init(kj_t *s, const kj_config_t *cfg, uint64_t now) {
  memset(s, 0, sizeof *s);
  s->cfg = *cfg;
  s->next_slot = now;
}

static void push(kj_t *s, uint8_t key, bool down, uint64_t now) {
  // Ordinary presses give up early, leaving room for modifier releases:
  // a lost press is annoying, a stuck Ctrl is dangerous.
  unsigned limit = is_mod(key) ? KJ_QUEUE : KJ_QUEUE - 64;
  if (s->count >= limit) { s->dropped++; return; }
  s->last_press = now;
  *at(s, s->count++) = (kj_event_t){.at = now, .seq = ++s->seq, .key = key, .down = down};
}

static void key_up(kj_t *s, uint8_t key, uint64_t now) {
  uint32_t seq = ++s->seq;
  for (unsigned i = s->count; i-- > 0;) {   // still queued?
    kj_event_t *e = at(s, i);
    if (e->key == key && e->down) {
      if (!e->released) { e->released = true; e->release_seq = seq; }
      return;
    }
  }
  for (int i = 0; i < KJ_KEYS; i++) {       // already pressed on the output?
    kj_active_t *a = &s->active[i];
    if (a->key != key || a->released) continue;
    a->released = true;
    a->release_seq = seq;
    if (!s->cfg.enabled) a->up_at = now;
    else if (now >= a->up_at) a->up_at = now + between(s, 0, s->cfg.hold_tail_max);
    return;
  }
  // Neither: swallowed hotkey or dropped press.
}

static void toggle(kj_t *s, uint64_t now) {
  s->cfg.enabled = !s->cfg.enabled;
  s->next_slot = now;
  s->batch_left = 0;
  if (!s->cfg.enabled)
    for (int i = 0; i < KJ_KEYS; i++) s->active[i].up_at = now;
}

static uint8_t all_mods(const kj_t *s) {
  uint8_t m = 0;
  for (int i = 0; i < KJ_IFACES; i++) m |= s->in[i].mods;
  return m;
}

static bool held_elsewhere(const kj_t *s, unsigned iface, uint8_t key) {
  for (unsigned i = 0; i < KJ_IFACES; i++)
    if (i != iface && has(&s->in[i], key)) return true;
  return false;
}

void kj_input(kj_t *s, unsigned iface, const kj_report_t *r, uint64_t now) {
  if (iface >= KJ_IFACES) return;
  for (int i = 0; i < KJ_KEYS; i++)
    if (r->keys[i] >= 1 && r->keys[i] <= 3) return;  // rollover/error report

  kj_report_t prev = s->in[iface];
  uint8_t before = all_mods(s);
  s->in[iface] = *r;
  uint8_t after = all_mods(s);

  // Modifiers first: within one report they apply to the keys beside them.
  for (int b = 0; b < 8; b++)
    if ((before ^ after) >> b & 1) push(s, 0xE0 + b, after >> b & 1, now);

  for (int i = 0; i < KJ_KEYS; i++) {
    uint8_t k = prev.keys[i];
    if (k && !has(r, k) && !held_elsewhere(s, iface, k)) key_up(s, k, now);
  }
  for (int i = 0; i < KJ_KEYS; i++) {
    uint8_t k = r->keys[i];
    if (!k || has(&prev, k) || held_elsewhere(s, iface, k)) continue;
    if (k == s->cfg.toggle_key && s->cfg.toggle_mods &&
        (after & s->cfg.toggle_mods) == s->cfg.toggle_mods) {
      toggle(s, now);
      continue;
    }
    push(s, k, true, now);
  }
}

void kj_unplug(kj_t *s, unsigned iface, uint64_t now) {
  kj_report_t none = {0};
  kj_input(s, iface, &none, now);
}

static void rebuild_keys(kj_t *s) {
  for (int i = 0; i < KJ_KEYS; i++) s->out.keys[i] = s->active[i].key;
}

static void release(kj_t *s, kj_active_t *a) {
  a->key = 0;
  rebuild_keys(s);
}

bool kj_poll(kj_t *s, uint64_t now) {
  const bool on = s->cfg.enabled;

  for (int i = 0; i < KJ_KEYS; i++) {
    kj_active_t *a = &s->active[i];
    if (a->key && a->released && now >= a->up_at) { release(s, a); return true; }
  }

  // The slot clock runs whether or not there is input, so its phase says
  // nothing about when you typed.
  if (on && now >= s->next_slot) {
    uint64_t limit = (uint64_t)s->cfg.catchup + (s->cfg.batch_idle ? s->cfg.batch_max : 0);
    bool late = s->count && now - at(s, 0)->at > limit;
    s->next_slot += between(s, s->cfg.slot_min, late ? s->cfg.slot_min : s->cfg.slot_max);
    if (s->next_slot <= now) s->next_slot = now + between(s, 0, s->cfg.slot_max);
    s->slot_open = true;
  }
  if (!s->count) { s->slot_open = false; return false; }

  kj_event_t *e = at(s, 0);
  if (on) {
    if (!s->slot_open) return false;
    if (s->cfg.batch_idle && !s->batch_left) {
      if (now - s->last_press < s->cfg.batch_idle && now - e->at < s->cfg.batch_max) {
        s->slot_open = false;
        return false;
      }
      s->batch_left = s->count;             // later presses wait for the next batch
    }
    if (now < e->at + s->cfg.base_delay) { s->slot_open = false; return false; }
    if (now < s->next_in_slot) return false;
  }

  if (is_mod(e->key)) {
    // Keys truly released before this modifier event must be up first.
    for (int i = 0; i < KJ_KEYS; i++) {
      kj_active_t *a = &s->active[i];
      if (a->key && a->released && a->release_seq < e->seq) return false;
    }
    uint8_t bit = 1u << (e->key - 0xE0);
    if (e->down) s->out.mods |= bit; else s->out.mods &= ~bit;
  } else {
    kj_active_t *spare = NULL;
    for (int i = 0; i < KJ_KEYS; i++) {
      kj_active_t *a = &s->active[i];
      if (a->key == e->key) {               // same key again: lift it first
        release(s, a);
        s->next_in_slot = now + (on ? between(s, s->cfg.gap_min, s->cfg.gap_max) : 0);
        return true;
      }
      if (!a->key && !spare) spare = a;
    }
    if (!spare) return false;
    *spare = (kj_active_t){
        .key = e->key, .released = e->released, .release_seq = e->release_seq,
        .up_at = now + (on ? between(s, s->cfg.dwell_min, s->cfg.dwell_max) : 0)};
    rebuild_keys(s);
    s->slot_open = false;                   // one ordinary press per slot
  }
  s->next_in_slot = now + (on ? between(s, s->cfg.gap_min, s->cfg.gap_max) : 0);
  s->head = (s->head + 1) % KJ_QUEUE;
  s->count--;
  if (s->batch_left) s->batch_left--;
  return true;
}
