// CrowPanel 7" DIS08070H EKRAN TESTİ
// Pil, MOSFET ve sensör bağlamadan çalıştırın. Seri Port Ekranı: 115200 baud
#include <Arduino.h>
#include <Wire.h>
#include <LovyanGFX.hpp>
#include <lgfx/v1/platforms/esp32s3/Panel_RGB.hpp>
#include <lgfx/v1/platforms/esp32s3/Bus_RGB.hpp>
#define SCREEN_WIDTH 800
#define SCREEN_HEIGHT 480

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

bool ekranOk = false;

void pcaYaz(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(0x18);
  Wire.write(reg);
  Wire.write(val);
  Wire.endTransmission();
}

void setup() {
  pinMode(38, OUTPUT);
  digitalWrite(38, LOW);
  pinMode(2, OUTPUT);  // arka ışık: 3 kez yanıp söner
  for (int k = 0; k < 3; k++) {
    digitalWrite(2, HIGH);
    delay(400);
    digitalWrite(2, LOW);
    delay(400);
  }
  digitalWrite(2, HIGH);

  Serial.begin(115200);
  delay(1500);
  Serial.println("\n=== EKRAN TESTI ===");
  Serial.printf("1) Cip: %s, SDK: %s\n", ESP.getChipModel(), ESP.getSdkVersion());
  Serial.printf("2) Reset nedeni: %d\n", (int)esp_reset_reason());
  Serial.printf("3) Flash: %u MB, PSRAM: %u bayt\n", (unsigned)(ESP.getFlashChipSize() / 1048576), (unsigned)ESP.getPsramSize());

  Wire.begin(19, 20);
  Serial.print("4) I2C cihazlari:");
  for (int a = 1; a < 127; a++) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) Serial.printf(" 0x%02X", a);
  }
  Serial.println();
  pcaYaz(0x01, 0x01);
  pcaYaz(0x03, 0x02);

  if (ESP.getPsramSize() == 0) {
    Serial.println("SONUC: PSRAM YOK! Araclar > PSRAM > OPI PSRAM secip yeniden yukleyin.");
    return;
  }
  Serial.println("5) Ekran baslatiliyor...");
  Serial.flush();
  ekranOk = lcd.begin();
  Serial.printf("6) lcd.begin: %s\n", ekranOk ? "TAMAM" : "BASARISIZ");
}

void loop() {
  static int n = 0;
  const uint32_t renk[] = {0xFF0000U, 0x00FF00U, 0x0000FFU, 0xFFFFFFU};
  const char *ad[] = {"KIRMIZI", "YESIL", "MAVI", "BEYAZ"};
  if (ekranOk) {
    lcd.fillScreen(renk[n]);
    lcd.setTextColor(0x000000U);
    lcd.setTextSize(5);
    lcd.setCursor(250, 210);
    lcd.print(ad[n]);
    Serial.printf("Renk: %s\n", ad[n]);
    n = (n + 1) % 4;
  } else {
    Serial.println("Ekran baslatilamadi, yukaridaki satirlara bakin (RESET ile tekrar)");
  }
  delay(2000);
}
