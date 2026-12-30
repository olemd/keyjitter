#include <string.h>
#include "config.h"
#include "tusb.h"

static const tusb_desc_device_t device = {
    .bLength = sizeof(tusb_desc_device_t), .bDescriptorType = TUSB_DESC_DEVICE,
    .bcdUSB = 0x0200, .bMaxPacketSize0 = CFG_TUD_ENDPOINT0_SIZE,
    .idVendor = KJ_USB_VID, .idProduct = KJ_USB_PID, .bcdDevice = 0x0100,
    .iManufacturer = 1, .iProduct = 2, .iSerialNumber = 0,  // no unique serial
    .bNumConfigurations = 1};
static const uint8_t hid_report[] = {TUD_HID_REPORT_DESC_KEYBOARD()};
static const uint8_t configuration[] = {
    TUD_CONFIG_DESCRIPTOR(1, 1, 0, TUD_CONFIG_DESC_LEN + TUD_HID_DESC_LEN,
                          TUSB_DESC_CONFIG_ATT_REMOTE_WAKEUP, 250),
    TUD_HID_DESCRIPTOR(0, 0, HID_ITF_PROTOCOL_KEYBOARD, sizeof hid_report,
                       0x81, CFG_TUD_HID_EP_BUFSIZE, 1)};

const uint8_t *tud_descriptor_device_cb(void) { return (const uint8_t *)&device; }
const uint8_t *tud_hid_descriptor_report_cb(uint8_t i) { (void)i; return hid_report; }
const uint8_t *tud_descriptor_configuration_cb(uint8_t i) { (void)i; return configuration; }

const uint16_t *tud_descriptor_string_cb(uint8_t index, uint16_t lang) {
  (void)lang;
  static uint16_t buf[32];
  static const char *const text[] = {NULL, "Generic", "USB Keyboard"};
  size_t n = 1;
  if (index == 0) buf[1] = 0x0409;
  else if (index < 3) for (n = 0; text[index][n]; n++) buf[n + 1] = text[index][n];
  else return NULL;
  buf[0] = (uint16_t)(TUSB_DESC_STRING << 8 | (2 * n + 2));
  return buf;
}
