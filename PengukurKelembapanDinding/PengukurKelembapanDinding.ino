// Pengukur Kelembapan Dinding — probe kapasitif + OLED + ESP32.
//
// Masalah: cat dinding mengelupas karena dinding lembap dari dalam,
// tapi dari luar dinding terlihat kering-kering saja. Alat ini menempelkan
// probe kapasitif ke permukaan dinding dan membaca kadar air di dalamnya
// tanpa merusak cat — lalu menampilkan angkanya di OLED.
//
// Cara kerja probe kapasitif v1.2: dua jalur tembaga di papan probe
// membentuk kapasitor yang nilainya berubah mengikuti kadar air di
// sekitarnya. Rangkaian di probe mengubahnya menjadi tegangan analog:
// makin BASAH dinding, makin RENDAH tegangannya. ESP32 membaca tegangan
// itu lewat ADC dan mengubahnya menjadi persen kelembapan.
//
// Kalibrasi (ukur sekali di dindingmu, lalu sesuaikan bila perlu):
//   dinding kering / probe di udara -> ADC sekitar 3000
//   probe dicelup air / dinding basah -> ADC sekitar 1200
// Persen kelembapan = pemetaan linear di antara kedua ujung itu.
// Ambang LEMBAP 60%: di atas itu cat mulai berisiko mengelupas.
//
// Wiring:
//   Probe kapasitif AO  -> GPIO34 (ADC1, input analog)
//   Probe kapasitif VCC -> 3V3, GND -> GND
//   OLED SSD1306 128x64 -> SDA GPIO21, SCL GPIO22, alamat I2C 0x3C
//   Buzzer aktif        -> GPIO25 (HIGH = bunyi), GND
//   LED merah "LEMBAP"  -> GPIO26 via resistor 220 ohm ke GND
//   LED hijau "KERING"  -> GPIO27 via resistor 220 ohm ke GND
//   ESP32 dicatu via USB 5V
//
// Catatan: pembacaan ADC dirata-rata dari 10 sampel supaya angka di
// layar tidak lompat-lompat. Status LEMBAP/KERING memakai histeresis
// (naik di 60%, turun di 55%) supaya buzzer dan LED tidak berkedip
// saat kelembapan pas di sekitar ambang.

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// ---------------- Konfigurasi pin ----------------
const uint8_t PIN_PROBE = 34;       // AO probe kapasitif (ADC1, input-only)
const uint8_t PIN_BUZZER = 25;      // buzzer aktif, HIGH = bunyi
const uint8_t PIN_LED_MERAH = 26;   // LED merah "LEMBAP", HIGH = menyala
const uint8_t PIN_LED_HIJAU = 27;   // LED hijau "KERING", HIGH = menyala

// ---------------- Kalibrasi probe ----------------
const int ADC_KERING = 3000;  // probe di udara / dinding kering
const int ADC_BASAH = 1200;   // probe basah kuyup / dinding basah

// ---------------- Ambang status ----------------
const uint8_t AMBANG_LEMBAP = 60;  // persen: >= ini = LEMBAP
const uint8_t AMBANG_KERING = 55;  // persen: <= ini = KERING (histeresis)

// ---------------- Pengukuran ----------------
const uint8_t JUMLAH_SAMPEL = 10;            // sampel ADC per pembacaan
const unsigned long INTERVAL_UKUR_MS = 500;  // ukur tiap 500 ms
const unsigned long INTERVAL_BIP_MS = 2000;  // bip pengingat tiap 2 detik saat LEMBAP
const unsigned long DURASI_BIP_MS = 200;     // sekali bip 200 ms

// ---------------- OLED ----------------
const uint8_t LEBAR_OLED = 128;
const uint8_t TINGGI_OLED = 64;
const uint8_t ALAMAT_OLED = 0x3C;
Adafruit_SSD1306 oled(LEBAR_OLED, TINGGI_OLED, &Wire, -1);

// Keadaan alat
bool dindingLembap = false;           // status stabil saat ini
unsigned long waktuUkurTerakhir = 0;  // kapan terakhir mengukur
unsigned long waktuBipTerakhir = 0;   // kapan terakhir membunyikan bip
bool buzzerMenyala = false;           // buzzer sedang bunyi (untuk mematikan tepat waktu)
unsigned long waktuBuzzerNyala = 0;   // kapan buzzer mulai berbunyi

// Baca probe 10 kali dan kembalikan rata-ratanya (0..4095).
int bacaProbeRataRata() {
  long jumlah = 0;
  for (uint8_t i = 0; i < JUMLAH_SAMPEL; i++) {
    jumlah += analogRead(PIN_PROBE);
    delay(5);
  }
  return (int)(jumlah / JUMLAH_SAMPEL);
}

// Ubah nilai ADC mentah menjadi persen kelembapan (0..100).
// ADC tinggi = kering, ADC rendah = basah, jadi pemetaan dibalik.
uint8_t adcKePersen(int adc) {
  int persen = map(adc, ADC_KERING, ADC_BASAH, 0, 100);
  return (uint8_t)constrain(persen, 0, 100);
}

// Tampilkan persen + status di OLED (bar + teks besar).
void tampilkanOled(uint8_t persen, bool lembap) {
  oled.clearDisplay();
  oled.setTextColor(SSD1306_WHITE);
  oled.setTextSize(1);
  oled.setCursor(0, 0);
  oled.println("KELEMBAPAN DINDING");
  oled.setTextSize(3);
  oled.setCursor(28, 16);
  oled.print(persen);
  oled.print("%");
  // Bar kelembapan (0..100 -> 0..120 px)
  oled.drawRect(4, 46, 120, 10, SSD1306_WHITE);
  oled.fillRect(6, 48, (int)(persen * 116 / 100), 6, SSD1306_WHITE);
  oled.setTextSize(1);
  oled.setCursor(0, 58 - 2);
  oled.print(lembap ? "LEMBAP - KERINGKAN!" : "KERING - AMAN");
  oled.display();
}

// Nyalakan tepat satu LED sesuai status: merah bila LEMBAP, hijau bila KERING.
void tampilkanLed(bool lembap) {
  digitalWrite(PIN_LED_MERAH, lembap ? HIGH : LOW);
  digitalWrite(PIN_LED_HIJAU, lembap ? LOW : HIGH);
}

// Bunyikan buzzer sekali (non-blocking: dimatikan di loop).
void bunyikanBuzzer() {
  digitalWrite(PIN_BUZZER, HIGH);
  buzzerMenyala = true;
  waktuBuzzerNyala = millis();
  waktuBipTerakhir = millis();
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_LED_MERAH, OUTPUT);
  pinMode(PIN_LED_HIJAU, OUTPUT);
  digitalWrite(PIN_BUZZER, LOW);
  analogReadResolution(12);  // ADC 12-bit (0..4095)

  if (!oled.begin(SSD1306_SWITCHCAPVCC, ALAMAT_OLED)) {
    Serial.println("OLED tidak ditemukan di 0x3C, cek kabel SDA/SCL!");
    while (true) { delay(1000); }  // berhenti: tanpa layar alat tidak berguna
  }
  oled.clearDisplay();
  oled.display();

  // Pembacaan awal supaya layar dan LED langsung benar begitu dinyalakan.
  uint8_t persenAwal = adcKePersen(bacaProbeRataRata());
  dindingLembap = persenAwal >= AMBANG_LEMBAP;
  tampilkanOled(persenAwal, dindingLembap);
  tampilkanLed(dindingLembap);
  Serial.print("Pengukur kelembapan dinding siap. Awal: ");
  Serial.print(persenAwal);
  Serial.println(dindingLembap ? "% - LEMBAP" : "% - KERING");
}

void loop() {
  unsigned long sekarang = millis();

  // Matikan buzzer setelah durasi bip habis.
  if (buzzerMenyala && sekarang - waktuBuzzerNyala >= DURASI_BIP_MS) {
    digitalWrite(PIN_BUZZER, LOW);
    buzzerMenyala = false;
  }

  // Ukur tiap interval, bukan tiap loop, supaya angka stabil.
  if (sekarang - waktuUkurTerakhir < INTERVAL_UKUR_MS) {
    return;
  }
  waktuUkurTerakhir = sekarang;

  int adc = bacaProbeRataRata();
  uint8_t persen = adcKePersen(adc);

  // Status baru dengan histeresis: naik di 60%, turun di 55%.
  bool lembapBaru = dindingLembap;
  if (persen >= AMBANG_LEMBAP) {
    lembapBaru = true;
  } else if (persen <= AMBANG_KERING) {
    lembapBaru = false;
  }
  if (lembapBaru != dindingLembap) {
    dindingLembap = lembapBaru;
    tampilkanLed(dindingLembap);
    if (dindingLembap) {
      bunyikanBuzzer();  // bunyi sekali saat baru ketahuan lembap
    }
    Serial.print("Status berubah -> ");
    Serial.println(dindingLembap ? "LEMBAP" : "KERING");
  }

  // Pengingat berkala selama dinding masih lembap.
  if (dindingLembap && sekarang - waktuBipTerakhir >= INTERVAL_BIP_MS) {
    bunyikanBuzzer();
  }

  tampilkanOled(persen, dindingLembap);
  Serial.print("ADC ");
  Serial.print(adc);
  Serial.print(" -> ");
  Serial.print(persen);
  Serial.println(dindingLembap ? "% LEMBAP" : "% KERING");
}
