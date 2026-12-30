// core0: USB device towards the PC, plus the scheduler.
// core1: USB host (PIO) towards the keyboard. PIO USB is timing critical,
//        so that core does nothing else. The cores talk through two queues.
#include <string.h>
#include "config.h"
#include "hardware/clocks.h"
#include "hardware/gpio.h"
#include "pico/multicore.h"
#include "pico/rand.h"
#include "pico/stdlib.h"
#include "pico/util/queue.h"
#include "pio_usb.h"
#include "sched.h"
#include "tusb.h"

typedef struct { uint64_t at; kj_report_t report; uint8_t iface; bool unplug; } msg_t;
static queue_t to_device, to_host;

// ---- core1: host side ------------------------------------------------------
static struct { uint8_t dev, inst; bool used; } kbd[KJ_IFACES];

static int find_kbd(uint8_t dev, uint8_t inst) {
  for (int i = 0; i < KJ_IFACES; i++)
    if (kbd[i].used && kbd[i].dev == dev && kbd[i].inst == inst) return i;
  return -1;
}

void tuh_hid_mount_cb(uint8_t dev, uint8_t inst, const uint8_t *desc, uint16_t len) {
  (void)desc; (void)len;
  // TinyUSB selects boot protocol by default, so the format is fixed.
  if (tuh_hid_interface_protocol(dev, inst) != HID_ITF_PROTOCOL_KEYBOARD) return;
  for (int i = 0; i < KJ_IFACES; i++) {
    if (kbd[i].used) continue;
    kbd[i].dev = dev; kbd[i].inst = inst; kbd[i].used = true;
    tuh_hid_receive_report(dev, inst);
    return;
  }
}

void tuh_hid_umount_cb(uint8_t dev, uint8_t inst) {
  int i = find_kbd(dev, inst);
  if (i < 0) return;
  kbd[i].used = false;
  msg_t m = {.at = time_us_64(), .iface = i, .unplug = true};
  queue_add_blocking(&to_device, &m);
}

void tuh_hid_report_received_cb(uint8_t dev, uint8_t inst, const uint8_t *data, uint16_t len) {
  int i = find_kbd(dev, inst);
  if (i >= 0 && len >= sizeof(kj_report_t)) {
    msg_t m = {.at = time_us_64(), .iface = i};
    memcpy(&m.report, data, sizeof m.report);
    queue_add_blocking(&to_device, &m);
  }
  tuh_hid_receive_report(dev, inst);
}

static void core1_main(void) {
  sleep_ms(10);
  pio_usb_configuration_t cfg = PIO_USB_DEFAULT_CONFIG;
  cfg.pin_dp = KJ_HOST_DP_PIN;
  tuh_configure(1, TUH_CFGID_RPI_PIO_USB_CONFIGURATION, &cfg);
  tuh_init(1);
  static uint8_t leds;  // must outlive the async transfer
  while (true) {
    tuh_task();
    if (queue_try_remove(&to_host, &leds))
      for (int i = 0; i < KJ_IFACES; i++)
        if (kbd[i].used)
          tuh_hid_set_report(kbd[i].dev, kbd[i].inst, 0, HID_REPORT_TYPE_OUTPUT, &leds, 1);
  }
}

// ---- core0: device side ----------------------------------------------------
static kj_t sched;

uint16_t tud_hid_get_report_cb(uint8_t inst, uint8_t id, hid_report_type_t type,
                               uint8_t *buf, uint16_t len) {
  (void)inst; (void)id;
  if (type != HID_REPORT_TYPE_INPUT || len < sizeof sched.out) return 0;
  memcpy(buf, &sched.out, sizeof sched.out);
  return sizeof sched.out;
}

// Caps/Num/Scroll Lock LEDs, passed on to the real keyboard.
void tud_hid_set_report_cb(uint8_t inst, uint8_t id, hid_report_type_t type,
                           const uint8_t *buf, uint16_t len) {
  (void)inst; (void)id;
  if (type == HID_REPORT_TYPE_OUTPUT && len) queue_try_add(&to_host, buf);
}

int main(void) {
  set_sys_clock_khz(120000, true);  // PIO USB needs a multiple of 12 MHz
  queue_init(&to_device, sizeof(msg_t), 64);
  queue_init(&to_host, 1, 8);
#if KJ_LED_PIN >= 0
  gpio_init(KJ_LED_PIN);
  gpio_set_dir(KJ_LED_PIN, GPIO_OUT);
#endif
#if KJ_HOST_5V_PIN >= 0
  gpio_init(KJ_HOST_5V_PIN);
  gpio_set_dir(KJ_HOST_5V_PIN, GPIO_OUT);
  gpio_put(KJ_HOST_5V_PIN, 1);
#endif

  kj_config_t cfg = kj_default_config(get_rand_32);
  kj_init(&sched, &cfg, time_us_64());
  multicore_launch_core1(core1_main);
  tud_init(0);

  bool unsent = false;
  while (true) {
    tud_task();
    msg_t m;
    while (queue_try_remove(&to_device, &m)) {
      if (m.unplug) kj_unplug(&sched, m.iface, m.at);
      else kj_input(&sched, m.iface, &m.report, m.at);
      if (tud_suspended()) tud_remote_wakeup();
    }
#if KJ_LED_PIN >= 0
    gpio_put(KJ_LED_PIN, sched.cfg.enabled);
#endif
    if (tud_hid_ready()) {
      if (!unsent) unsent = kj_poll(&sched, time_us_64());
      if (unsent && tud_hid_report(0, &sched.out, sizeof sched.out)) unsent = false;
    }
  }
}
