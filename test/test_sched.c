// Host-side test: correctness fuzzing, then a measurement of what leaks.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/sched.h"

#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); exit(1); } } while (0)
static uint64_t st = 88172645463325252ull;
static uint64_t rnd(void) { st ^= st << 13; st ^= st >> 7; st ^= st << 17; return st; }
static uint32_t r32(void) { return rnd() >> 32; }
static double u(void) { return (rnd() >> 11) / 9007199254740992.0; }
static double gauss(void) { return sqrt(-2 * log(1 - u())) * cos(6.283185307 * u()); }

static bool has(const kj_report_t *r, uint8_t k) { return memchr(r->keys, k, KJ_KEYS) != NULL; }
// Log what a PC would see: each press together with the active modifiers.
static int presses(const kj_report_t *a, const kj_report_t *b, uint16_t *log) {
  int n = 0;
  for (int i = 0; i < KJ_KEYS; i++)
    if (b->keys[i] && !has(a, b->keys[i])) log[n++] = b->mods << 8 | b->keys[i];
  return n;
}

static void fuzz(bool enabled, bool batch) {
  static kj_t s; static uint16_t want[20000], got[20000];
  for (int round = 0; round < 300; round++) {
    kj_config_t c = kj_default_config(r32); c.enabled = enabled; if (!batch) c.batch_idle = 0; c.toggle_mods = 0;
    kj_init(&s, &c, 0);
    kj_report_t in = {0}, prev; int nw = 0, ng = 0; uint64_t next = 0, now = 0;
    for (int ev = 0; ev < 400 || s.count;) {
      if (now >= next && ev < 400) {
        prev = in;
        if (r32() % 5 == 0) in.mods ^= 1u << (r32() % 8);
        else {
          int i = r32() % KJ_KEYS;
          if (in.keys[i]) in.keys[i] = 0;
          else { uint8_t k = 4 + r32() % 12; if (!has(&in, k)) in.keys[i] = k; }
        }
        nw += presses(&prev, &in, want + nw);
        kj_input(&s, 0, &in, now); ev++;
        next = now + 1000 + r32() % 90000;
      }
      prev = s.out;
      if (kj_poll(&s, now)) ng += presses(&prev, &s.out, got + ng);
      now += 1000;
    }
    kj_unplug(&s, 0, now);
    for (int i = 0; i < 1000; i++, now += 1000) kj_poll(&s, now);
    kj_report_t none = {0};
    CHECK(!s.dropped); CHECK(nw == ng); CHECK(!memcmp(want, got, nw * 2));
    CHECK(!memcmp(&s.out, &none, sizeof none));       // nothing stuck
  }
}

static void special(void) {
  static kj_t s; kj_config_t c = kj_default_config(r32); kj_init(&s, &c, 0);
  kj_report_t hot = {.mods = c.toggle_mods, .keys = {c.toggle_key}}, none = {0};
  kj_input(&s, 0, &hot, 0); CHECK(!s.cfg.enabled);
  for (uint64_t t = 0; t < 50000; t += 1000) { kj_poll(&s, t); CHECK(!has(&s.out, c.toggle_key)); }
  kj_input(&s, 0, &none, 50000); kj_input(&s, 0, &hot, 51000); CHECK(s.cfg.enabled);
  // Overflow must never leave anything stuck.
  kj_init(&s, &c, 0);
  for (int i = 0; i < 2000; i++) {
    kj_report_t r = {.mods = i % 40 == 0, .keys = {i & 1 ? 0 : 4 + i % 20}};
    kj_input(&s, 0, &r, i);
  }
  kj_unplug(&s, 0, 2000); CHECK(s.dropped);
  for (uint64_t t = 2000; t < 60000000; t += 1000) kj_poll(&s, t);
  CHECK(!memcmp(&s.out, &none, sizeof none));
  // A held key stays held.
  kj_init(&s, &c, 0); kj_report_t a = {.keys = {4}}; kj_input(&s, 0, &a, 0);
  for (uint64_t t = 0; t < 2000000; t += 1000) kj_poll(&s, t);
  CHECK(has(&s.out, 4));
}

static double corr(const double *x, const double *y, int n) {
  double mx = 0, my = 0, xy = 0, xx = 0, yy = 0;
  for (int i = 0; i < n; i++) mx += x[i] / n, my += y[i] / n;
  for (int i = 0; i < n; i++) xy += (x[i]-mx)*(y[i]-my), xx += (x[i]-mx)*(x[i]-mx), yy += (y[i]-my)*(y[i]-my);
  return xy / sqrt(xx * yy);
}

enum { K = 26, MAXN = 100000 };
static double d_in[MAXN], d_out[MAXN], f_in[MAXN], f_out[MAXN]; static int key[MAXN];

// Correlate per-key / per-digraph averages: what a patient observer would do.
static double avg_corr(const double *a, const double *b, int from, int n, bool digraph) {
  static double sa[K*K], sb[K*K], x[K*K], y[K*K]; static int c[K*K]; int m = 0;
  memset(sa, 0, sizeof sa); memset(sb, 0, sizeof sb); memset(c, 0, sizeof c);
  for (int i = from; i < n; i++) {
    int g = digraph ? key[i-1] * K + key[i] : key[i];
    sa[g] += a[i]; sb[g] += b[i]; c[g]++;
  }
  for (int g = 0; g < K*K; g++) if (c[g]) x[m] = sa[g]/c[g], y[m++] = sb[g]/c[g];
  return corr(x, y, m);
}

static void leak(bool batch, double mean_ms, int n) {
  static kj_t s; static uint64_t down[MAXN], up[MAXN], od[MAXN], ou[MAXN];
  double dm[K], fm[K][K];
  for (int i = 0; i < K; i++) { dm[i] = 95 + 15 * gauss(); for (int j = 0; j < K; j++) fm[i][j] = mean_ms * (1 + .25 * gauss()); }
  uint64_t t = 0;
  for (int i = 0; i < n; i++) {
    do key[i] = r32() % K; while (i && key[i] == key[i-1]);
    if (i) t += 1000 * fmax(25, fm[key[i-1]][key[i]] + mean_ms * .2 * gauss());
    down[i] = t; up[i] = t + 1000 * fmax(30, dm[key[i]] + 12 * gauss());
  }
  kj_config_t c = kj_default_config(r32); if (!batch) c.batch_idle = 0; kj_init(&s, &c, 0);
  int nd = 0, no = 0; static int last[K]; uint64_t now = 0;
  bool isup[8] = {0}; int win = 0;
  kj_report_t in = {0};
  while (no < n || s.out.keys[0] || s.out.keys[1] || s.out.keys[2]) {
    bool ch = false;
    for (int i = win; i < nd; i++) if (!isup[i & 7] && up[i] <= now) {
      for (int k = 0; k < KJ_KEYS; k++) if (in.keys[k] == 4 + key[i]) in.keys[k] = 0;
      isup[i & 7] = ch = true;
    }
    while (win < nd && isup[win & 7]) win++;
    if (ch) kj_input(&s, 0, &in, now);
    if (nd < n && down[nd] <= now && nd - win < 5 && !has(&in, 4 + key[nd])) {
      for (int k = 0; k < KJ_KEYS; k++) if (!in.keys[k]) { in.keys[k] = 4 + key[nd]; break; }
      isup[nd & 7] = false; nd++; kj_input(&s, 0, &in, now);
    }
    kj_report_t p = s.out;
    if (kj_poll(&s, now)) for (int k = 0; k < K; k++) {
      bool a = has(&p, 4 + k), b = has(&s.out, 4 + k);
      if (!a && b) { CHECK(key[no] == k); last[k] = no; od[no++] = now; }
      if (a && !b) ou[last[k]] = now;
    }
    now += 1000;
  }
  static double lat[MAXN]; double sum = 0;
  for (int i = 0; i < n; i++) {
    d_in[i] = up[i] - down[i]; d_out[i] = ou[i] - od[i];
    if (i) f_in[i] = down[i] - down[i-1], f_out[i] = od[i] - od[i-1];
    lat[i] = (od[i] - down[i]) / 1000.0; sum += lat[i];
  }
  int cmp(const void *a, const void *b) { double x = *(double*)a, y = *(double*)b; return (x > y) - (x < y); }
  qsort(lat, n, sizeof *lat, cmp);
  printf("%s %4.0f ms/key n=%6d | latency mean %3.0f p95 %3.0f ms | dwell r: single %+.2f avg %+.2f | interval r: single %+.2f avg %+.2f\n",
         batch ? "batch" : "fast ", mean_ms, n, sum / n, lat[n * 95 / 100], corr(d_in, d_out, n), avg_corr(d_in, d_out, 0, n, false),
         corr(f_in + 1, f_out + 1, n - 1), avg_corr(f_in, f_out, 1, n, true));
}

int main(void) {
  fuzz(true, true); fuzz(true, false); fuzz(false, false); special();
  puts("correctness: OK");
  puts("r = correlation between your timing and the output (0 = hidden, 1 = fully visible)");
  double speed[] = {90, 130, 200, 300}; int size[] = {500, 5000, 50000};
  for (int b = 0; b < 2; b++) for (int i = 0; i < 4; i++) for (int j = 0; j < 3; j++) leak(b, speed[i], size[j]);
}
