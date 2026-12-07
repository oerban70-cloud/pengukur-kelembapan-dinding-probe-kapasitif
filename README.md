# Pengukur Kelembapan Dinding — Probe Kapasitif + OLED — ESP32

Cat dindingmu mengelupas lagi, padahal baru dicat? Penyebabnya sering
bukan catnya, melainkan dinding yang lembap dari dalam — dan dari luar
dinding terlihat kering-kering saja. Alat ini menempelkan probe kapasitif
ke permukaan dinding dan membaca kadar air di dalamnya tanpa merusak cat,
lalu menampilkan angkanya di OLED: di atas 60% berarti LEMBAP, buzzer
bunyi dan LED merah menyala; di bawah itu KERING, LED hijau menyala.
Kamu jadi tahu dinding mana yang harus dikeringkan dulu sebelum mengecat
ulang — bukan menebak, lalu cat mengelupas lagi dan uang terbuang.

Video penjelasan (60 detik):
https://www.youtube.com/shorts/PGfn9hBaEwQ

## Komponen

| Bagian | Keterangan |
|---|---|
| ESP32 DevKit | Otak alat |
| Probe kapasitif v1.2 | Tempel ke permukaan dinding, tanpa merusak cat |
| OLED SSD1306 128x64 I2C | Alamat 0x3C, tampil persen + bar + status |
| Buzzer aktif | Bunyi saat dinding LEMBAP |
| LED merah + resistor 220 Ω | Tanda LEMBAP, menyala di atas 60% |
| LED hijau + resistor 220 Ω | Tanda KERING, menyala di bawah 55% |

## Wiring

| Dari | Ke |
|---|---|
| Probe kapasitif AO | ESP32 GPIO34 (ADC1) |
| Probe kapasitif VCC | 3V3 |
| Probe kapasitif GND | GND |
| OLED SDA | ESP32 GPIO21 |
| OLED SCL | ESP32 GPIO22 |
| OLED VCC | 3V3 |
| OLED GND | GND |
| Buzzer (+) | ESP32 GPIO25 (HIGH = bunyi) |
| Buzzer (-) | GND |
| LED merah anoda | ESP32 GPIO26 via resistor 220 Ω |
| LED hijau anoda | ESP32 GPIO27 via resistor 220 Ω |
| LED merah + hijau katoda | GND (digabung) |
| ESP32 GND | GND (digabung) |
| ESP32 | Dicatu via USB 5V |

Skema lengkap: [schematic.png](schematic.png)

## Cara kerja

1. Probe kapasitif v1.2 punya dua jalur tembaga yang membentuk kapasitor;
   nilainya berubah mengikuti kadar air di sekitarnya, dan rangkaian di
   probe mengubahnya menjadi tegangan analog: makin basah dinding, makin
   rendah tegangannya.
2. ESP32 membaca tegangan itu lewat ADC GPIO34 (12-bit, 0..4095) dan
   merata-rata 10 sampel supaya angka di layar tidak lompat-lompat.
3. Nilai ADC dipetakan linear menjadi persen kelembapan: dinding kering /
   probe di udara sekitar ADC 3000 = 0%, probe basah kuyup sekitar ADC
   1200 = 100%. Kalibrasi dua ujung ini di awal sketch (`ADC_KERING`,
   `ADC_BASAH`) — ukur sekali di dindingmu dan sesuaikan bila perlu.
4. Status memakai histeresis supaya buzzer dan LED tidak berkedip saat
   kelembapan pas di sekitar ambang: naik jadi LEMBAP di 60%, turun jadi
   KERING di 55%.
5. OLED menampilkan persen besar, bar kelembapan, dan status
   "LEMBAP - KERINGKAN!" atau "KERING - AMAN". Saat baru ketahuan lembap,
   buzzer bunyi sekali; selama masih lembap, buzzer berbunyi singkat tiap
   2 detik sebagai pengingat.
6. Setiap pembacaan juga dicetak ke Serial (115200) untuk debug.

## Konfigurasi (di awal sketch)

- `PIN_PROBE` (34) — AO probe kapasitif, ADC1.
- `PIN_BUZZER` (25) — buzzer aktif, HIGH = bunyi.
- `PIN_LED_MERAH` (26) — LED merah LEMBAP, HIGH = menyala.
- `PIN_LED_HIJAU` (27) — LED hijau KERING, HIGH = menyala.
- `ADC_KERING` (3000) — nilai ADC saat probe di udara / dinding kering.
- `ADC_BASAH` (1200) — nilai ADC saat probe basah kuyup.
- `AMBANG_LEMBAP` (60) — persen: di atas ini = LEMBAP.
- `AMBANG_KERING` (55) — persen: di bawah ini = KERING.
- `JUMLAH_SAMPEL` (10) — sampel ADC yang dirata-rata per pembacaan.
- `INTERVAL_UKUR_MS` (500) — ukur tiap 500 ms.

## Library yang dibutuhkan

- Adafruit SSD1306 (layar OLED)
- Adafruit GFX Library (dibutuhkan SSD1306)
- Adafruit BusIO (dibutuhkan SSD1306)

Ketiganya ada di folder `libraries/` sebagai ZIP — instal lewat
Arduino IDE (Sketch > Include Library > Add .ZIP Library) atau salin ke
folder libraries Arduino.

## Compile

```sh
arduino-cli compile --fqbn esp32:esp32:esp32 PengukurKelembapanDinding
```

Terverifikasi 7 Des 2026: sketch 335.969 byte (25% flash),
RAM 24.888 byte (7%), ESP32 core 4.0.0.

## Lisensi

MIT — lihat [LICENSE](LICENSE).
