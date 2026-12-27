#include "panel.h"

#include <Arduino.h>
#include <driver/spi_master.h>
#include <esp_heap_caps.h>

namespace panel {

static const int PIN_CS = 12, PIN_CLK = 11, PIN_D0 = 4, PIN_D1 = 5, PIN_D2 = 6, PIN_D3 = 7;
static const size_t BAND_BYTES = WIDTH * BAND * 2;

static spi_device_handle_t dev = nullptr;
static uint16_t *buffer = nullptr;
static int offset = 0;
static bool failed = false;  // the SPI driver refused a transfer

// A transfer starts with an opcode and the panel command in the middle byte of a 24-bit address.
// 0x02: parameters on one data line, 0x32: pixels on four.
static void send(uint8_t opcode, uint8_t cmd, const void *data, size_t len) {
  spi_transaction_t t = {};
  t.cmd = opcode;
  t.addr = (uint32_t)cmd << 8;
  t.length = len * 8;
  if (opcode == 0x32) t.flags = SPI_TRANS_MODE_QIO;
  if (len == 0) {
    // neither flag nor buffer: the driver refuses an empty transfer that has one
  } else if (len <= 4) {
    t.flags |= SPI_TRANS_USE_TXDATA;
    memcpy(t.tx_data, data, len);
  } else {
    t.tx_buffer = data;
  }
  if (spi_device_polling_transmit(dev, &t) != ESP_OK) failed = true;
}

static void command(uint8_t cmd) { send(0x02, cmd, nullptr, 0); }
static void command(uint8_t cmd, uint8_t value) { send(0x02, cmd, &value, 1); }
static void range(uint8_t cmd, int from, int to) {
  uint8_t b[4] = {(uint8_t)(from >> 8), (uint8_t)from, (uint8_t)(to >> 8), (uint8_t)to};
  send(0x02, cmd, b, sizeof(b));
}

bool begin(int columnOffset) {
  offset = columnOffset;
  buffer = (uint16_t *)heap_caps_calloc(1, BAND_BYTES, MALLOC_CAP_DMA);
  if (!buffer) return false;

  spi_bus_config_t bus = {};
  bus.data0_io_num = PIN_D0;
  bus.data1_io_num = PIN_D1;
  bus.data2_io_num = PIN_D2;
  bus.data3_io_num = PIN_D3;
  bus.sclk_io_num = PIN_CLK;
  bus.data4_io_num = bus.data5_io_num = bus.data6_io_num = bus.data7_io_num = -1;
  bus.max_transfer_sz = BAND_BYTES;
  bus.flags = SPICOMMON_BUSFLAG_MASTER;
  if (spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO) != ESP_OK) return false;

  spi_device_interface_config_t cfg = {};
  cfg.command_bits = 8;
  cfg.address_bits = 24;
  cfg.clock_speed_hz = 40 * 1000 * 1000;
  cfg.spics_io_num = PIN_CS;
  cfg.flags = SPI_DEVICE_HALFDUPLEX;
  cfg.queue_size = 1;
  if (spi_bus_add_device(SPI2_HOST, &cfg, &dev) != ESP_OK) return false;

  // The board has already reset the panel (board.cpp). A software reset, then the vendor's start sequence
  command(0x01);
  delay(120);
  command(0xFE, 0x00);  // command page 0
  command(0xC4, 0x80);  // pixels over four lines
  command(0x3A, 0x55);  // RGB565
  command(0x36, 0x00);  // orientation
  command(0x35, 0x00);
  command(0x53, 0x20);  // brightness by command 0x51
  command(0x51, 0x00);
  command(0x63, 0xFF);
  command(0x11);  // wake up
  delay(120);
  for (int y = 0; y < HEIGHT; y += BAND) sendBand(y);  // the memory of the panel starts with noise
  command(0x29);  // display on
  return !failed;
}

void brightness(uint8_t level) {
  if (dev) command(0x51, level);
}

uint16_t *band() { return buffer; }

void sendBand(int y) {
  if (!dev) return;
  range(0x2A, offset, offset + WIDTH - 1);
  range(0x2B, y, y + BAND - 1);
  send(0x32, 0x2C, buffer, BAND_BYTES);
}

}  // namespace panel
