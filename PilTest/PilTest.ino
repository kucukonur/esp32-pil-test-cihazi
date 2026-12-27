// ESP32 PİL KAPASİTE TEST CİHAZI v2.1
// Kart: Elecrow CrowPanel 7.0" DIS08070H (ESP32-S3-N4R8)
#include <Arduino.h>
#include <Wire.h>
#include <lvgl.h>
#include <Adafruit_INA219.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include "crowpanel_7.h"

LV_FONT_DECLARE(font_tr_14);
LV_FONT_DECLARE(font_tr_20);
LV_FONT_DECLARE(font_tr_28);

// ---------------- PİNLER ----------------
#define MOSFET_PIN   38  // GPIO_D soketi. Gate-GND arasına 10k direnç ŞART
#define TEMP_BUS_PIN 13  // microSD yuvası MISO (DS18B20, 3.3V'a 4.7k direnç)
#define FAN_PIN      12  // microSD yuvası CLK (transistör/MOSFET ile sürün)

// ---------------- AYARLAR (tek hücre Li-ion) ----------------
const float HEDEF_AKIM_MA   = 500.0;
const float KESME_V         = 3.00;
const float BASLAMA_MIN_V   = 3.20;   // altındaysa test başlamaz
const float BASLAMA_MAX_V   = 4.30;   // üstündeyse tek hücre değildir
const float TAM_AKIM_MA     = 1900.0; // PWM %100 iken akım: 4.2V / 2.2 ohm
const float MAX_AKIM_MA     = HEDEF_AKIM_MA * 1.3 + 100.0;
const float MAX_SICAKLIK_C  = 50.0;
const bool  SICAKLIK_SENSORU_ZORUNLU = true;
const uint32_t MAX_SURE_SN  = 24UL * 3600UL;

const uint32_t OLCUM_MS = 200;
const int PWM_MAX = 1023;  // 10 bit
const int PWM_HZ  = 5000;
#define PWM_KANAL 4

Adafruit_INA219 ina219;
OneWire oneWire(TEMP_BUS_PIN);
DallasTemperature sensors(&oneWire);

// ---------------- DURUM ----------------
bool  testAktif = false, inaVar = false, inaOk = false, sicaklikOk = false;
float voltaj = 0, akim = 0, sicaklik = 0, kapasite_mAh = 0, enerji_Wh = 0, gorev = 0;
uint32_t testBaslangic = 0, gecenSn = 0, sonOlcum = 0, sonSaniye = 0;
int sayKesme = 0, sayAsiri = 0, sayAkimYok = 0, sayIna = 0, saySicaklik = 0;

// ---------------- ARAYÜZ ----------------
#define NOKTA 240
static lv_coord_t gecmis[NOKTA];
int noktaSay = 0;
uint32_t noktaAralik = 1, sonNokta = 0;  // saniye
static lv_obj_t *label_v, *label_i, *label_mah, *label_wh, *label_time, *label_temp;
static lv_obj_t *label_status, *btn_test, *btn_label, *chart;
static lv_chart_series_t *ser_v;

// ---------------- PWM ----------------
void pwmBaslat() {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcAttach(MOSFET_PIN, PWM_HZ, 10);
#else
  ledcSetup(PWM_KANAL, PWM_HZ, 10);
  ledcAttachPin(MOSFET_PIN, PWM_KANAL);
#endif
}

void yukAyarla(float oran) {
  gorev = constrain(oran, 0.0f, 1.0f);
  int d = (int)(gorev * PWM_MAX);
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWrite(MOSFET_PIN, d);
#else
  ledcWrite(PWM_KANAL, d);
#endif
}

// ---------------- TEST KONTROLÜ ----------------
void durumYaz(const char *metin, uint32_t renk) {
  lv_label_set_text(label_status, metin);
  lv_obj_set_style_text_color(label_status, lv_color_hex(renk), 0);
}

void testDurdur(const char *neden, uint32_t renk) {
  yukAyarla(0);  // önce yükü kes
  testAktif = false;
  digitalWrite(FAN_PIN, LOW);
  lv_label_set_text(btn_label, "TESTİ BAŞLAT");
  lv_obj_set_style_bg_color(btn_test, lv_palette_main(LV_PALETTE_GREEN), 0);
  durumYaz(neden, renk);
}

void testBaslat() {
  const uint32_t KIRMIZI = 0xFF6B6B;
  if (!inaOk) { durumYaz("BAŞLATILAMADI: INA219 sensörü okunamıyor", KIRMIZI); return; }
  if (SICAKLIK_SENSORU_ZORUNLU && !sicaklikOk) { durumYaz("BAŞLATILAMADI: Sıcaklık sensörü yok", KIRMIZI); return; }
  if (sicaklikOk && sicaklik >= MAX_SICAKLIK_C) { durumYaz("BAŞLATILAMADI: Pil çok sıcak", KIRMIZI); return; }
  if (voltaj < BASLAMA_MIN_V) { durumYaz("BAŞLATILAMADI: Pil takılı değil veya boş", KIRMIZI); return; }
  if (voltaj > BASLAMA_MAX_V) { durumYaz("BAŞLATILAMADI: Voltaj tek hücre için yüksek", KIRMIZI); return; }

  kapasite_mAh = enerji_Wh = 0;
  gecenSn = 0;
  sayKesme = sayAsiri = sayAkimYok = sayIna = saySicaklik = 0;
  noktaSay = 0;
  noktaAralik = 1;
  sonNokta = 0;
  for (int k = 0; k < NOKTA; k++) gecmis[k] = LV_CHART_POINT_NONE;
  lv_chart_refresh(chart);
  testBaslangic = millis();
  testAktif = true;
  yukAyarla(0);  // akım sıfırdan yavaşça yükselir
  digitalWrite(FAN_PIN, HIGH);
  lv_label_set_text(btn_label, "TESTİ DURDUR");
  lv_obj_set_style_bg_color(btn_test, lv_palette_main(LV_PALETTE_RED), 0);
  durumYaz("DURUM: DEŞARJ EDİLİYOR...", 0xFFB703);
}

static void btn_event_cb(lv_event_t *) {
  if (testAktif) testDurdur("DURUM: KULLANICI DURDURDU", 0xA0AEC0);
  else testBaslat();
}

// Grafik dolunca noktaları ikiye bir seyreltir; böylece tüm test ekranda kalır
void grafigeEkle(int mV) {
  if (noktaSay == NOKTA) {
    for (int k = 0; k < NOKTA / 2; k++) gecmis[k] = gecmis[2 * k];
    for (int k = NOKTA / 2; k < NOKTA; k++) gecmis[k] = LV_CHART_POINT_NONE;
    noktaSay = NOKTA / 2;
    noktaAralik *= 2;
  }
  gecmis[noktaSay++] = mV;
  lv_chart_refresh(chart);
}

static void chart_eksen_cb(lv_event_t *e) {
  lv_obj_draw_part_dsc_t *d = lv_event_get_draw_part_dsc(e);
  if (!lv_obj_draw_part_check_type(d, &lv_chart_class, LV_CHART_DRAW_PART_TICK_LABEL)) return;
  if (d->id == LV_CHART_AXIS_PRIMARY_Y && d->text)
    lv_snprintf(d->text, d->text_length, "%d.%d", (int)d->value / 1000, (int)(d->value % 1000) / 100);
}

static lv_obj_t *kart(lv_obj_t *scr, int x, const char *baslik, const char *deger, uint32_t renk) {
  lv_obj_t *c = lv_obj_create(scr);
  lv_obj_set_size(c, 175, 110);
  lv_obj_set_pos(c, x, 55);
  lv_obj_clear_flag(c, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_pad_all(c, 10, 0);
  lv_obj_set_style_bg_color(c, lv_color_hex(0x1B2333), 0);
  lv_obj_set_style_border_color(c, lv_color_hex(renk), 0);
  lv_obj_t *t = lv_label_create(c);
  lv_label_set_text(t, baslik);
  lv_obj_set_style_text_color(t, lv_color_hex(0x8898AA), 0);
  lv_obj_align(t, LV_ALIGN_TOP_MID, 0, 4);
  lv_obj_t *v = lv_label_create(c);
  lv_label_set_text(v, deger);
  lv_obj_set_style_text_font(v, &font_tr_28, 0);
  lv_obj_set_style_text_color(v, lv_color_hex(renk), 0);
  lv_obj_align(v, LV_ALIGN_CENTER, 0, 12);
  return v;
}

static lv_obj_t *bilgi(lv_obj_t *p, int y, const char *baslik, const char *deger) {
  lv_obj_t *t = lv_label_create(p);
  lv_label_set_text(t, baslik);
  lv_obj_set_style_text_color(t, lv_color_hex(0x8898AA), 0);
  lv_obj_set_pos(t, 0, y);
  lv_obj_t *v = lv_label_create(p);
  lv_label_set_text(v, deger);
  lv_obj_set_style_text_font(v, &font_tr_20, 0);
  lv_obj_set_style_text_color(v, lv_color_hex(0xFFFFFF), 0);
  lv_obj_set_pos(v, 0, y + 20);
  return v;
}

void create_ui() {
  lv_obj_t *scr = lv_scr_act();
  lv_obj_set_style_bg_color(scr, lv_color_hex(0x141923), 0);
  lv_obj_set_style_text_font(scr, &font_tr_14, 0);
  lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

  lv_obj_t *title = lv_label_create(scr);
  lv_label_set_text(title, "ESP32 PİL KAPASİTE TEST CİHAZI v2.1");
  lv_obj_set_style_text_color(title, lv_color_hex(0xFFFFFF), 0);
  lv_obj_set_style_text_font(title, &font_tr_20, 0);
  lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 15);

  label_v   = kart(scr, 20,  "PİL VOLTAJI",  "0.000 V", 0x00D2FF);
  label_i   = kart(scr, 215, "DEŞARJ AKIMI", "0 mA",    0xFFB703);
  label_mah = kart(scr, 410, "KAPASİTE",     "0 mAh",   0x2EC4B6);
  label_wh  = kart(scr, 605, "ENERJİ",       "0.00 Wh", 0xE0AAFF);

  chart = lv_chart_create(scr);
  lv_obj_set_size(chart, 510, 240);
  lv_obj_set_pos(chart, 60, 180);
  lv_chart_set_type(chart, LV_CHART_TYPE_LINE);
  lv_chart_set_point_count(chart, NOKTA);
  lv_chart_set_range(chart, LV_CHART_AXIS_PRIMARY_Y, 2500, 4500);
  lv_chart_set_div_line_count(chart, 5, 5);
  lv_chart_set_axis_tick(chart, LV_CHART_AXIS_PRIMARY_Y, 6, 0, 5, 1, true, 45);
  lv_obj_set_style_bg_color(chart, lv_color_hex(0x151B26), 0);
  lv_obj_set_style_border_color(chart, lv_color_hex(0x2A3650), 0);
  lv_obj_set_style_line_color(chart, lv_color_hex(0x2A3650), LV_PART_MAIN);
  lv_obj_set_style_text_color(chart, lv_color_hex(0x8898AA), LV_PART_TICKS);
  lv_obj_set_style_line_color(chart, lv_color_hex(0x2A3650), LV_PART_TICKS);
  lv_obj_set_style_size(chart, 0, LV_PART_INDICATOR);
  lv_obj_add_event_cb(chart, chart_eksen_cb, LV_EVENT_DRAW_PART_BEGIN, NULL);
  ser_v = lv_chart_add_series(chart, lv_color_hex(0x00D2FF), LV_CHART_AXIS_PRIMARY_Y);
  for (int k = 0; k < NOKTA; k++) gecmis[k] = LV_CHART_POINT_NONE;
  lv_chart_set_ext_y_array(chart, ser_v, gecmis);

  lv_obj_t *p = lv_obj_create(scr);
  lv_obj_set_size(p, 190, 240);
  lv_obj_set_pos(p, 590, 180);
  lv_obj_clear_flag(p, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_pad_all(p, 14, 0);
  lv_obj_set_style_bg_color(p, lv_color_hex(0x1B2333), 0);
  lv_obj_set_style_border_color(p, lv_color_hex(0x2A3650), 0);
  label_time = bilgi(p, 4,  "SÜRE", "00:00:00");
  label_temp = bilgi(p, 66, "PİL SICAKLIĞI", "-- °C");

  btn_test = lv_btn_create(p);
  lv_obj_set_size(btn_test, 158, 54);
  lv_obj_align(btn_test, LV_ALIGN_BOTTOM_MID, 0, 0);
  lv_obj_set_style_bg_color(btn_test, lv_palette_main(LV_PALETTE_GREEN), 0);
  lv_obj_add_event_cb(btn_test, btn_event_cb, LV_EVENT_CLICKED, NULL);
  btn_label = lv_label_create(btn_test);
  lv_label_set_text(btn_label, "TESTİ BAŞLAT");
  lv_obj_center(btn_label);

  label_status = lv_label_create(scr);
  lv_label_set_text(label_status, "DURUM: HAZIR / TEST BEKLENİYOR");
  lv_obj_set_style_text_color(label_status, lv_color_hex(0xA0AEC0), 0);
  lv_obj_align(label_status, LV_ALIGN_BOTTOM_MID, 0, -20);
}

// ---------------- ÖLÇÜM ----------------
// PWM'li akımı doğru ölçmek için INA219'u 128 örnek ortalamasına alır (yaklaşık 68 ms)
bool inaBaslat() {
  if (!ina219.begin(&Wire)) return false;
  Wire.beginTransmission(0x40);
  Wire.write(0x00);
  Wire.write(0x3F);
  Wire.write(0xFF);
  return Wire.endTransmission() == 0;
}

void inaOku() {
  if (!inaVar) return;
  float i = ina219.getCurrent_mA();
  bool ok = ina219.success();
  float vb = ina219.getBusVoltage_V();
  ok = ok && ina219.success();
  float vs = ina219.getShuntVoltage_mV();
  ok = ok && ina219.success();
  inaOk = ok;
  if (ok) {
    akim = i;
    voltaj = vb + vs / 1000.0f;  // şönt düşümü eklenir: gerçek pil voltajı
  }
}

void testAdimi(float dt) {
  const uint32_t KIRMIZI = 0xFF6B6B;
  if (!inaOk) {
    if (++sayIna >= 3) testDurdur("HATA: INA219 bağlantısı koptu", KIRMIZI);
    return;
  }
  sayIna = 0;
  if (akim < -30) { testDurdur("HATA: Akım ters, INA219 VIN+ / VIN- uçlarını kontrol edin", KIRMIZI); return; }

  kapasite_mAh += akim * dt / 3600.0f;
  enerji_Wh += akim * voltaj * dt / 3600000.0f;

  sayAsiri = akim > MAX_AKIM_MA ? sayAsiri + 1 : 0;
  if (sayAsiri >= 2) { testDurdur("HATA: Aşırı akım, yük devresini kontrol edin", KIRMIZI); return; }

  sayKesme = voltaj <= KESME_V ? sayKesme + 1 : 0;
  if (sayKesme >= 3) { testDurdur("TEST TAMAMLANDI (kesme voltajına ulaşıldı)", 0x2EC4B6); return; }

  sayAkimYok = (gorev >= 0.99f && akim < HEDEF_AKIM_MA * 0.2f) ? sayAkimYok + 1 : 0;
  if (sayAkimYok >= 15) { testDurdur("HATA: Yük akım çekmiyor, MOSFET ve direnci kontrol edin", KIRMIZI); return; }

  // Kapalı çevrim: ölçülen akım hedefe yaklaşana kadar PWM düzeltilir
  yukAyarla(gorev + 0.3f * (HEDEF_AKIM_MA - akim) / TAM_AKIM_MA);
}

void sicaklikOku() {
  float t = sensors.getTempCByIndex(0);
  sicaklikOk = t > -55.0f && t < 125.0f;
  if (sicaklikOk) sicaklik = t;
  sensors.requestTemperatures();  // beklemeden bir sonraki ölçümü başlatır
  if (!testAktif) return;
  if (sicaklikOk) saySicaklik = 0;
  else if (SICAKLIK_SENSORU_ZORUNLU && ++saySicaklik >= 3) {
    testDurdur("HATA: Sıcaklık sensörü koptu", 0xFF6B6B);
    return;
  }
  if (sicaklikOk && sicaklik >= MAX_SICAKLIK_C) testDurdur("HATA: Pil aşırı ısındı, test durduruldu", 0xFF6B6B);
}

void ekraniGuncelle() {
  char b[24];
  if (inaOk) {
    snprintf(b, sizeof b, "%.3f V", voltaj);
    lv_label_set_text(label_v, b);
    snprintf(b, sizeof b, "%d mA", (int)lroundf(akim));
    lv_label_set_text(label_i, b);
  } else {
    lv_label_set_text(label_v, "-- V");
    lv_label_set_text(label_i, "-- mA");
  }
  if (sicaklikOk) snprintf(b, sizeof b, "%.1f °C", sicaklik);
  else snprintf(b, sizeof b, "SENSÖR YOK");
  lv_label_set_text(label_temp, b);
  snprintf(b, sizeof b, "%.0f mAh", kapasite_mAh);
  lv_label_set_text(label_mah, b);
  snprintf(b, sizeof b, "%.2f Wh", enerji_Wh);
  lv_label_set_text(label_wh, b);
  snprintf(b, sizeof b, "%02u:%02u:%02u", (unsigned)(gecenSn / 3600), (unsigned)(gecenSn / 60 % 60), (unsigned)(gecenSn % 60));
  lv_label_set_text(label_time, b);
}

void setup() {
  pinMode(MOSFET_PIN, OUTPUT);  // ilk iş: yük kapalı
  digitalWrite(MOSFET_PIN, LOW);
  pinMode(FAN_PIN, OUTPUT);
  digitalWrite(FAN_PIN, LOW);
  Serial.begin(115200);

  Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN);
  Wire.setClock(400000);
  ekranBaslat();
  pwmBaslat();
  yukAyarla(0);

  inaVar = inaBaslat();
  Serial.println(inaVar ? "INA219 bulundu" : "INA219 bulunamadi!");
  sensors.begin();
  sensors.setWaitForConversion(false);
  sensors.requestTemperatures();

  create_ui();
  if (!inaVar) durumYaz("UYARI: INA219 bulunamadı, bağlantıyı kontrol edip kartı yeniden başlatın", 0xFF6B6B);
  sonOlcum = sonSaniye = millis();
}

void loop() {
  lv_timer_handler();
  uint32_t simdi = millis();

  if (simdi - sonOlcum >= OLCUM_MS) {
    float dt = (simdi - sonOlcum) / 1000.0f;
    sonOlcum = simdi;
    inaOku();
    if (testAktif) testAdimi(dt);
  }

  if (simdi - sonSaniye >= 1000) {
    sonSaniye += 1000;
    sicaklikOku();
    if (testAktif) {
      gecenSn = (simdi - testBaslangic) / 1000;
      if (inaOk && (noktaSay == 0 || gecenSn - sonNokta >= noktaAralik)) {
        sonNokta = gecenSn;
        grafigeEkle((int)(voltaj * 1000));
      }
      if (gecenSn >= MAX_SURE_SN) testDurdur("DURDURULDU: Azami süre doldu", 0xFFB703);
    }
    ekraniGuncelle();
  }
  delay(5);
}
