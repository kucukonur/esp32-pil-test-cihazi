// CrowPanel 7.0" (DIS08070H) ekran ve dokunmatik sürücüsü
// Pinler ve zamanlama: Elecrow'un resmi örnek kodu
#pragma once
#include <Arduino.h>
#include <Wire.h>
#include <lvgl.h>
#include <LovyanGFX.hpp>
#include <lgfx/v1/platforms/esp32s3/Panel_RGB.hpp>
#include <lgfx/v1/platforms/esp32s3/Bus_RGB.hpp>

#define SCREEN_WIDTH  800
#define SCREEN_HEIGHT 480
#define TFT_BL_PIN    2    // Arka ışık
#define I2C_SDA_PIN   19   // Dokunmatik ve I2C soketi aynı hat
#define I2C_SCL_PIN   20

class LGFX : public lgfx::LGFX_Device {
 public:
  lgfx::Bus_RGB   _bus;
  lgfx::Panel_RGB _panel;
  LGFX(void) {
    {
      auto cfg = _bus.config();
      cfg.panel = &_panel;
      cfg.pin_d0  = GPIO_NUM_15;  // B0
      cfg.pin_d1  = GPIO_NUM_7;
      cfg.pin_d2  = GPIO_NUM_6;
      cfg.pin_d3  = GPIO_NUM_5;
      cfg.pin_d4  = GPIO_NUM_4;   // B4
      cfg.pin_d5  = GPIO_NUM_9;   // G0
      cfg.pin_d6  = GPIO_NUM_46;
      cfg.pin_d7  = GPIO_NUM_3;
      cfg.pin_d8  = GPIO_NUM_8;
      cfg.pin_d9  = GPIO_NUM_16;
      cfg.pin_d10 = GPIO_NUM_1;   // G5
      cfg.pin_d11 = GPIO_NUM_14;  // R0
      cfg.pin_d12 = GPIO_NUM_21;
      cfg.pin_d13 = GPIO_NUM_47;
      cfg.pin_d14 = GPIO_NUM_48;
      cfg.pin_d15 = GPIO_NUM_45;  // R4
      cfg.pin_henable = GPIO_NUM_41;
      cfg.pin_vsync   = GPIO_NUM_40;
      cfg.pin_hsync   = GPIO_NUM_39;
      cfg.pin_pclk    = GPIO_NUM_0;
      cfg.freq_write  = 15000000;
      cfg.hsync_polarity    = 0;
      cfg.hsync_front_porch = 40;
      cfg.hsync_pulse_width = 48;
      cfg.hsync_back_porch  = 40;
      cfg.vsync_polarity    = 0;
      cfg.vsync_front_porch = 1;
      cfg.vsync_pulse_width = 31;
      cfg.vsync_back_porch  = 13;
      cfg.pclk_active_neg   = 1;
      cfg.de_idle_high      = 0;
      cfg.pclk_idle_high    = 0;
      _bus.config(cfg);
    }
    {
      auto cfg = _panel.config();
      cfg.memory_width  = SCREEN_WIDTH;
      cfg.memory_height = SCREEN_HEIGHT;
      cfg.panel_width   = SCREEN_WIDTH;
      cfg.panel_height  = SCREEN_HEIGHT;
      cfg.offset_x = 0;
      cfg.offset_y = 0;
      _panel.config(cfg);
    }
    _panel.setBus(&_bus);
    setPanel(&_panel);
  }
};

static LGFX lcd;
static uint8_t gt911Addr = 0;  // 0: dokunmatik bulunamadı

static bool i2cVar(uint8_t addr) {
  Wire.beginTransmission(addr);
  return Wire.endTransmission() == 0;
}

static void pcaYaz(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(0x18);
  Wire.write(reg);
  Wire.write(val);
  Wire.endTransmission();
}

// V3.x kartlarda dokunmatik, PCA9557 (0x18) üzerinden resetlenir.
// V2.x kartlarda bu çip yoktur; o durumda adım atlanır.
static void dokunmatikBaslat() {
  if (i2cVar(0x18)) {
    pcaYaz(0x02, 0x00);  // ters çevirme kapalı
    pcaYaz(0x01, 0x00);  // IO0 (reset) ve IO1 (INT) = 0
    pcaYaz(0x03, 0x00);  // hepsi çıkış
    delay(20);
    pcaYaz(0x01, 0x01);  // reset bırak
    delay(100);
    pcaYaz(0x03, 0x02);  // IO1 giriş
    delay(50);
  }
  if (i2cVar(0x5D)) gt911Addr = 0x5D;
  else if (i2cVar(0x14)) gt911Addr = 0x14;
  Serial.printf("GT911 adresi: 0x%02X\n", gt911Addr);
}

static bool gt911Oku(uint16_t reg, uint8_t *buf, uint8_t n) {
  Wire.beginTransmission(gt911Addr);
  Wire.write((uint8_t)(reg >> 8));
  Wire.write((uint8_t)(reg & 0xFF));
  if (Wire.endTransmission() != 0) return false;
  if (Wire.requestFrom((int)gt911Addr, (int)n) != n) return false;
  for (uint8_t k = 0; k < n; k++) buf[k] = Wire.read();
  return true;
}

static void my_touchpad_read(lv_indev_drv_t *, lv_indev_data_t *data) {
  static bool basili = false;
  static int16_t x = 0, y = 0;
  uint8_t durum;
  if (gt911Addr && !gt911Oku(0x814E, &durum, 1)) basili = false;
  else if (gt911Addr && (durum & 0x80)) {  // yeni veri hazır
    basili = false;
    uint8_t p[5];
    if ((durum & 0x0F) > 0 && gt911Oku(0x814F, p, 5)) {
      x = constrain(p[1] | (p[2] << 8), 0, SCREEN_WIDTH - 1);
      y = constrain(p[3] | (p[4] << 8), 0, SCREEN_HEIGHT - 1);
      basili = true;
    }
    Wire.beginTransmission(gt911Addr);  // durumu temizle
    Wire.write(0x81);
    Wire.write(0x4E);
    Wire.write(0x00);
    Wire.endTransmission();
  }
  data->state = basili ? LV_INDEV_STATE_PR : LV_INDEV_STATE_REL;
  data->point.x = x;
  data->point.y = y;
}

static void my_disp_flush(lv_disp_drv_t *disp, const lv_area_t *a, lv_color_t *c) {
  lcd.pushImage(a->x1, a->y1, a->x2 - a->x1 + 1, a->y2 - a->y1 + 1, (lgfx::rgb565_t *)&c->full);
  lv_disp_flush_ready(disp);
}

// Wire.begin() bundan önce çağrılmış olmalı
static void ekranBaslat() {
  static lv_disp_draw_buf_t draw_buf;
  static lv_color_t buf[SCREEN_WIDTH * 40];
  dokunmatikBaslat();
  lcd.begin();
  lcd.fillScreen(0x0000);
  lv_init();
  lv_disp_draw_buf_init(&draw_buf, buf, NULL, SCREEN_WIDTH * 40);
  static lv_disp_drv_t dd;
  lv_disp_drv_init(&dd);
  dd.hor_res = SCREEN_WIDTH;
  dd.ver_res = SCREEN_HEIGHT;
  dd.flush_cb = my_disp_flush;
  dd.draw_buf = &draw_buf;
  lv_disp_drv_register(&dd);
  static lv_indev_drv_t id;
  lv_indev_drv_init(&id);
  id.type = LV_INDEV_TYPE_POINTER;
  id.read_cb = my_touchpad_read;
  lv_indev_drv_register(&id);
  pinMode(TFT_BL_PIN, OUTPUT);
  digitalWrite(TFT_BL_PIN, HIGH);
}
