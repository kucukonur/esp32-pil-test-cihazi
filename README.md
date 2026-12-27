# ESP32 Pil Kapasite Test Cihazı

Elecrow CrowPanel 7.0" (DIS08070H, ESP32-S3) üzerinde çalışan, tek hücreli Li-ion piller için deşarj ve kapasite ölçüm cihazı.

![Ekran görüntüleri](sekiller/ekran_goruntuleri.png)

Görüntüler simülasyondan alınmıştır.

## Klasörler

| Yol | İçerik |
|---|---|
| `PilTest/` | Ana program, ekran sürücüsü ve Türkçe fontlar |
| `EkranTest/` | Ekran ve PSRAM arıza testi |
| `lv_conf.h` | LVGL ayar dosyası, `libraries` içinde `lvgl` klasörünün yanına konur |
| `KURULUM.txt` | Kütüphaneler, kart ayarları ve bağlantılar |
| `sekiller/` | Devre şemaları (SVG ve PNG) |

**Önemli kart ayarı:** Araçlar > PSRAM > **OPI PSRAM**. Kapalıysa ekran görüntü vermez.

## Güç devresi

![Güç devresi](sekiller/sema_1_guc_devresi.png)

## Sensörler ve fan

![Sensörler ve fan](sekiller/sema_2_sensor_ve_fan.png)

## Güvenlik

- Bütün GND uçları ortak olmalıdır.
- MOSFET kısa devre olursa yazılım akımı kesemez; 3 A sigorta kullanın ve testi gözetimsiz bırakmayın.
- Hasarlı, şişmiş veya 2,5 V altına düşmüş pil kullanmayın.

Fontlar Montserrat'tan üretilmiştir (SIL Open Font License).
