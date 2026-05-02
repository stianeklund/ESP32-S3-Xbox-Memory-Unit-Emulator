#if ARDUINO_USB_MODE
#warning This sketch should be used when USB is in OTG mode
void setup() {}
void loop() {}
#else

#include "USB.h"
#include "USBMSC.h"
#include "esp_partition.h"
#include "tusb.h"

USBMSC MSC;

static const uint16_t SECTOR_SIZE = 512;
static const esp_partition_t *fatxPartition = NULL;
static uint32_t sectorCount = 0;
static uint8_t pageBuf[4096];

static const tusb_desc_device_t xmu_descriptor = {
    .bLength            = sizeof(tusb_desc_device_t),
    .bDescriptorType    = TUSB_DESC_DEVICE,
    .bcdUSB             = 0x0110,
    .bDeviceClass       = 0x00,
    .bDeviceSubClass    = 0x00,
    .bDeviceProtocol    = 0x00,
    .bMaxPacketSize0    = 64,
    .idVendor           = 0x045E,
    .idProduct          = 0x0280,
    .bcdDevice          = 0x000E,
    .iManufacturer      = 0x00,
    .iProduct           = 0x00,
    .iSerialNumber      = 0x00,
    .bNumConfigurations = 0x01
};

extern "C" const uint8_t *tud_descriptor_device_cb(void) {
  return (const uint8_t *)&xmu_descriptor;
}

extern "C" const uint16_t *tud_descriptor_string_cb(uint8_t index, uint16_t langid) {
  (void)index;
  (void)langid;
  return NULL;
}

static const uint8_t xmu_config_descriptor[] = {
  0x09, 0x02, 0x20, 0x00, 0x01, 0x01, 0x00, 0x80, 0xFA,
  0x09, 0x04, 0x00, 0x00, 0x02, 0x08, 0x06, 0x50, 0x00,
  0x07, 0x05, 0x81, 0x02, 0x40, 0x00, 0x00,
  0x07, 0x05, 0x02, 0x02, 0x40, 0x00, 0x00,
};

extern "C" const uint8_t *tud_descriptor_configuration_cb(uint8_t index) {
  (void)index;
  return xmu_config_descriptor;
}

static int32_t onRead(uint32_t lba, uint32_t offset, void *buffer, uint32_t bufsize) {
  uint32_t addr = (lba * SECTOR_SIZE) + offset;
  if (esp_partition_read(fatxPartition, addr, buffer, bufsize) == ESP_OK) {
    return bufsize;
  }
  return -1;
}

static int32_t onWrite(uint32_t lba, uint32_t offset, uint8_t *buffer, uint32_t bufsize) {
  uint32_t addr = (lba * SECTOR_SIZE) + offset;
  uint32_t remaining = bufsize;
  uint32_t srcOff = 0;
  while (remaining > 0) {
    uint32_t cur = addr + srcOff;
    uint32_t pageAddr = cur & ~0xFFF;
    uint32_t pageOff = cur - pageAddr;
    uint32_t chunk = remaining < (4096 - pageOff) ? remaining : (4096 - pageOff);

    esp_partition_read(fatxPartition, pageAddr, pageBuf, 4096);
    memcpy(pageBuf + pageOff, buffer + srcOff, chunk);
    esp_partition_erase_range(fatxPartition, pageAddr, 4096);
    esp_partition_write(fatxPartition, pageAddr, pageBuf, 4096);

    remaining -= chunk;
    srcOff += chunk;
  }
  return bufsize;
}

static bool onStartStop(uint8_t power_condition, bool start, bool load_eject) {
  return true;
}

void setup() {
  fatxPartition = esp_partition_find_first(
      ESP_PARTITION_TYPE_DATA,
      ESP_PARTITION_SUBTYPE_ANY,
      "fatximg");

  if (!fatxPartition) {
    while (1) delay(1000);
  }

  sectorCount = fatxPartition->size / SECTOR_SIZE;

  USB.usbClass(0);
  USB.usbSubClass(0);
  USB.usbProtocol(0);
  USB.usbAttributes(0);
  USB.usbPower(500);

  MSC.vendorID("Xbox");
  MSC.productID("Memory Unit");
  MSC.productRevision("1.0");
  MSC.onStartStop(onStartStop);
  MSC.onRead(onRead);
  MSC.onWrite(onWrite);
  MSC.mediaPresent(true);
  MSC.begin(sectorCount, SECTOR_SIZE);

  USB.begin();
}

void loop() {
}

#endif
