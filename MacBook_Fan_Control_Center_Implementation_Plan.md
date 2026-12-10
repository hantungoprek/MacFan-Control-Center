# MacBook Fan Control Center

## Implementation Plan

**Status:** Draft spesifikasi implementasi\
**Nama kerja:** MacBook Fan Control Center\
**Platform:** macOS dan Windows melalui Boot Camp\
**Arsitektur:** Qt 6 + C++\
**Target perangkat:** MacBook berbasis Intel

------------------------------------------------------------------------

## 1. Ringkasan Proyek

MacBook Fan Control Center adalah aplikasi desktop gratis dan
open-source untuk memantau serta mengatur kipas pada MacBook berbasis
Intel. Aplikasi ini dikembangkan sebagai alternatif gratis terhadap
perangkat lunak fan control berbayar. Proyek ini bukan kloning produk
tertentu; desain, arsitektur, antarmuka, dan implementasinya
dikembangkan secara mandiri.

Sasaran utamanya adalah menyediakan pengalaman yang konsisten pada
MacBook Intel, baik ketika menjalankan macOS maupun Windows melalui
Apple Boot Camp.

## 2. Tujuan

1.  Menyediakan aplikasi fan control gratis dan open-source.
2.  Mendukung MacBook Intel pada macOS dan Windows melalui Boot Camp.
3.  Memantau suhu, kecepatan kipas, dan status perangkat keras yang
    tersedia.
4.  Menyediakan kontrol RPM manual dan automatic fan curve jika backend
    perangkat mendukungnya.
5.  Memisahkan akses perangkat keras untuk setiap sistem operasi.
6.  Mengutamakan keselamatan perangkat dan tidak menjalankan perintah
    kontrol yang belum tervalidasi.
7.  Berjalan secara lokal tanpa ketergantungan cloud atau telemetri.

## 3. Batasan Ruang Lingkup

### Termasuk

-   MacBook berbasis prosesor Intel.
-   macOS pada MacBook Intel.
-   Windows yang dijalankan melalui Apple Boot Camp pada MacBook Intel.
-   Antarmuka aplikasi Qt 6.
-   Pemantauan sensor dan kipas yang dapat diakses.
-   Kontrol RPM manual jika mekanisme kontrol telah tervalidasi.
-   Automatic fan curve jika mekanisme kontrol dan pembacaan sensor
    telah tervalidasi.
-   Profil pengaturan kipas lokal.

### Tidak termasuk pada tahap awal

-   PC desktop Windows umum.
-   Laptop Windows dari merek lain.
-   Mac berbasis Apple Silicon.
-   Dukungan universal seluruh model MacBook Intel tanpa pengujian.
-   Modifikasi firmware atau kernel untuk mengendalikan kipas.
-   Ketergantungan pada layanan cloud.

**Catatan:** Windows Boot Camp tidak otomatis memberikan akses perangkat
keras yang sama dengan macOS. Backend Windows harus diteliti,
diimplementasikan, dan diuji secara terpisah. Dukungan kontrol kipas
tidak boleh diasumsikan hanya karena aplikasi dapat membaca sensor.

## 4. Platform dan Teknologi

  -----------------------------------------------------------------------
  Komponen                            Pilihan
  ----------------------------------- -----------------------------------
  Bahasa utama                        C++

  Framework UI                        Qt 6

  Sistem operasi                      macOS dan Windows melalui Boot Camp

  Arsitektur CPU                      Intel x86_64

  Backend macOS                       AppleSMC / IOKit

  Backend Windows                     Investigasi ACPI, SMC, Embedded
                                      Controller, dan antarmuka khusus
                                      Boot Camp

  Komunikasi proses istimewa          Mekanisme native OS yang sesuai

  Penyimpanan konfigurasi             Lokal

  Distribusi macOS                    DMG atau format distribusi yang
                                      sesuai

  Distribusi Windows                  Installer atau paket portable
                                      setelah kebutuhan driver/service
                                      dipastikan
  -----------------------------------------------------------------------

macOS Ventura 13 menjadi baseline pengembangan awal. Versi minimum
Windows dan macOS final ditetapkan berdasarkan validasi perangkat target
serta ketersediaan API yang diperlukan.

## 5. Prinsip Arsitektur

Aplikasi menggunakan satu basis kode untuk UI dan logika umum. Akses
perangkat keras ditempatkan pada backend terpisah sesuai sistem operasi.

### Komponen bersama

-   Fan Engine
-   Fan Curve Engine
-   Temperature and Sensor Model
-   Fan and Hardware Model
-   Profile Manager
-   Safety Controller
-   Logging and Diagnostics

### Backend macOS

Backend macOS meneliti dan menggunakan AppleSMC melalui IOKit. Akses
baca dan tulis dipisahkan secara jelas.

Jika operasi tertentu membutuhkan hak istimewa, gunakan helper native
macOS dengan kewenangan minimum. Jangan meminta hak administrator untuk
seluruh proses UI jika tidak diperlukan.

### Backend Windows Boot Camp

Backend Windows merupakan jalur penelitian dan pengujian tersendiri.
Area investigasi: - Ketersediaan akses sensor dan kipas pada Windows
Boot Camp. - Kemungkinan akses terhadap SMC atau antarmuka perangkat
keras yang relevan. - ACPI dan antarmuka Embedded Controller yang
benar-benar tersedia pada perangkat target. - Driver atau service yang
diperlukan, termasuk persyaratan hak administrator. - Perbedaan
implementasi antar-model MacBook Intel dan versi Windows.

Jangan melakukan penulisan register Embedded Controller secara generik.
Setiap mekanisme kontrol harus memiliki dasar teknis, batas perangkat
yang jelas, serta pengujian pada model yang didukung.

Jika kontrol RPM belum dapat dibuktikan aman, backend Windows hanya
boleh menyediakan fungsi monitoring yang telah tervalidasi.

## 6. Rancangan Struktur Proyek

``` text
MacBook-Fan-Control-Center/
├── CMakeLists.txt
├── README.md
├── LICENSE
├── Core/
│   ├── FanEngine/
│   ├── FanCurve/
│   ├── Sensors/
│   ├── Profiles/
│   ├── Safety/
│   └── Diagnostics/
├── Hardware/
│   ├── Common/
│   ├── macOS/
│   │   ├── AppleSMC/
│   │   └── IOKit/
│   └── Windows/
│       ├── BootCamp/
│       ├── ACPI/
│       ├── EmbeddedController/
│       └── VendorAdapters/
├── Services/
│   ├── macOS/
│   │   └── PrivilegedHelper/
│   └── Windows/
│       └── FanControlService/
├── UI/
│   ├── Dashboard/
│   ├── FanControl/
│   ├── FanCurve/
│   ├── Sensors/
│   ├── Profiles/
│   └── Settings/
├── Tests/
│   ├── Core/
│   ├── HardwareMocks/
│   └── Integration/
├── Documentation/
│   ├── HardwareCompatibility.md
│   ├── SafetyDesign.md
│   └── BackendNotes/
└── Packaging/
    ├── macOS/
    └── Windows/
```

Struktur ini merupakan rancangan awal. Detail direktori dapat
disesuaikan selama implementasi tanpa mengubah pemisahan tanggung jawab
antar-komponen.

## 7. Fitur Aplikasi

### 7.1 Dashboard

-   Menampilkan temperatur sensor yang berhasil dibaca.
-   Menampilkan RPM kipas jika tersedia.
-   Menampilkan status mode kontrol.
-   Menampilkan status dukungan perangkat keras.
-   Menampilkan peringatan jika sensor atau kipas tidak dapat dibaca.

### 7.2 Manual Fan Control

-   Pengguna dapat memilih kipas yang tersedia.
-   Pengguna dapat menentukan target RPM dalam batas yang telah
    divalidasi.
-   Aplikasi menampilkan RPM aktual jika tersedia.
-   Kontrol manual hanya aktif pada backend dan model yang telah
    dinyatakan mendukungnya.
-   Pengguna dapat mengembalikan kontrol ke mode otomatis bawaan sistem.

### 7.3 Automatic Fan Curve

-   Pengguna dapat membuat kurva berdasarkan temperatur sensor.
-   Pengguna dapat menentukan titik temperatur dan target kipas.
-   Perubahan kurva diterapkan secara bertahap.
-   Gunakan hysteresis untuk mengurangi perubahan RPM terlalu sering.
-   Sediakan profil bawaan konservatif setelah pengujian.

### 7.4 Profiles

-   Menyimpan profil secara lokal.
-   Mengganti profil secara manual.
-   Memvalidasi profil sebelum diterapkan.
-   Tidak menerapkan profil yang menggunakan sensor atau rentang RPM
    yang tidak didukung perangkat.

### 7.5 Diagnostics

-   Menampilkan sensor yang terdeteksi.
-   Menampilkan kipas yang terdeteksi.
-   Menampilkan kemampuan backend: monitoring, RPM read, manual control,
    dan fan curve.
-   Menyediakan log diagnostik.
-   Tidak menampilkan kemampuan yang belum divalidasi sebagai fitur yang
    didukung.

## 8. Desain Keselamatan

Keselamatan merupakan persyaratan utama.

1.  **Read-only sebagai tahap awal:** implementasi pertama hanya membaca
    data perangkat keras.
2.  **Validasi sensor:** nilai tidak masuk akal, tidak tersedia, atau
    tidak stabil tidak boleh digunakan sebagai dasar kontrol.
3.  **Batas RPM:** target minimum dan maksimum harus berasal dari data
    perangkat yang tervalidasi.
4.  **Ramp limiting:** perubahan kecepatan kipas dilakukan secara
    bertahap.
5.  **Hysteresis:** mencegah kipas terus naik-turun akibat fluktuasi
    suhu kecil.
6.  **Critical override:** temperatur kritis harus mengutamakan
    pendinginan dan mengesampingkan profil pengguna.
7.  **Watchdog:** jika proses kontrol berhenti atau kehilangan
    komunikasi, aplikasi menjalankan prosedur pemulihan yang aman.
8.  **Restore default:** pengguna dapat mengembalikan kendali kipas ke
    pengelolaan otomatis sistem.
9.  **No unsafe fallback:** jika backend gagal atau kemampuan kontrol
    tidak diketahui, jangan mengirim perintah tulis.
10. **Least privilege:** helper atau service hanya memperoleh hak akses
    yang diperlukan.

Aplikasi tidak boleh meminta pengguna menonaktifkan System Integrity
Protection, memodifikasi firmware, atau memasang kernel extension hanya
untuk mengaktifkan fitur utama.

## 9. Tahapan Implementasi

### Milestone 1 --- Riset dan SMC Read-only pada macOS

-   Mengidentifikasi data sensor dan kipas pada MacBook Intel target.
-   Membuktikan kestabilan pembacaan AppleSMC.
-   Mendokumentasikan key, satuan, dan interpretasi data relevan.
-   Membuat diagnostic utility sederhana.
-   Belum mengirim perintah untuk mengubah RPM.

**Kriteria selesai:** pembacaan sensor dan RPM konsisten, dapat diulang,
serta terdokumentasi.

### Milestone 2 --- Riset Windows Boot Camp

-   Menguji Windows pada MacBook Intel yang sama.
-   Menginventarisasi sensor dan informasi kipas yang dapat dibaca.
-   Meneliti jalur akses perangkat keras yang tersedia di Boot Camp.
-   Menguji apakah kontrol kipas dapat dilakukan dengan aman.
-   Mendokumentasikan perbedaan antar-model dan versi Windows.

**Kriteria selesai:** kemampuan monitoring dan kontrol Windows dipetakan
berdasarkan pengujian, bukan asumsi.

### Milestone 3 --- Core Engine dan UI Qt 6

-   Membuat struktur proyek CMake.
-   Mengimplementasikan model sensor dan kipas.
-   Membuat Fan Engine dan Fan Curve Engine.
-   Membuat dashboard dan halaman diagnostik.
-   Menggunakan hardware mock untuk menguji logika tanpa menulis ke
    perangkat keras.

**Kriteria selesai:** UI dan logika inti berjalan menggunakan data
simulasi dan backend read-only.

### Milestone 4 --- Backend macOS dan Monitoring Windows

-   Mengintegrasikan backend macOS read-only.
-   Mengintegrasikan monitoring Windows jika jalurnya telah tervalidasi.
-   Menampilkan kemampuan setiap backend secara eksplisit.
-   Menguji kegagalan sensor, kipas, dan komunikasi.

**Kriteria selesai:** aplikasi melakukan monitoring secara stabil pada
platform yang sudah didukung.

### Milestone 5 --- Manual Fan Control

-   Mengimplementasikan kontrol RPM hanya pada model yang telah
    tervalidasi.
-   Menambahkan batas RPM dan validasi input.
-   Mengimplementasikan prosedur restore default.
-   Menguji pemulihan setelah aplikasi ditutup paksa atau kehilangan
    komunikasi.

**Kriteria selesai:** kontrol manual lulus pengujian keselamatan pada
perangkat yang dinyatakan didukung.

### Milestone 6 --- Automatic Fan Curve

-   Mengimplementasikan kurva kipas.
-   Menambahkan hysteresis dan ramp limiting.
-   Menambahkan critical override dan watchdog.
-   Menguji berbagai skenario beban dan temperatur.

**Kriteria selesai:** kontrol otomatis stabil dan tidak mengganggu
mekanisme perlindungan perangkat.

### Milestone 7 --- Packaging dan Dokumentasi

-   Menyiapkan paket distribusi macOS.
-   Menyiapkan paket Windows sesuai kebutuhan backend.
-   Menulis panduan instalasi dan penggunaan.
-   Menulis daftar kompatibilitas perangkat.
-   Menjelaskan fitur yang didukung, terbatas, atau belum tersedia.

## 10. Strategi Pengujian

Pengujian dilakukan pada perangkat keras nyata. Simulasi hanya digunakan
untuk menguji logika aplikasi, bukan sebagai bukti bahwa backend
perangkat keras aman.

### Perangkat referensi awal

MacBook Pro 15-inch 2017 dengan Intel Core i7 dan Radeon Pro 560 menjadi
perangkat referensi utama.

### Matriks pengujian

  -----------------------------------------------------------------------
  Area                    macOS                   Windows Boot Camp
  ----------------------- ----------------------- -----------------------
  Deteksi perangkat       Wajib diuji             Wajib diuji

  Pembacaan sensor        Wajib diuji             Wajib diuji

  Pembacaan RPM           Wajib diuji             Wajib diuji

  Kontrol manual          Setelah validasi        Setelah validasi
                                                  terpisah

  Fan curve               Setelah kontrol         Setelah kontrol
                          tervalidasi             tervalidasi terpisah

  Restore default         Wajib diuji             Wajib diuji

  Recovery saat aplikasi  Wajib diuji             Wajib diuji
  gagal                                           
  -----------------------------------------------------------------------

Setiap model perangkat yang didukung harus dicatat secara eksplisit.
Hasil pada satu MacBook tidak otomatis membuktikan kompatibilitas model
lain.

## 11. Distribusi dan Lisensi

-   Aplikasi ditujukan sebagai perangkat lunak gratis dan open-source.
-   Tidak ada paywall untuk fitur inti.
-   Tidak ada telemetri wajib.
-   Tidak ada ketergantungan cloud.
-   Lisensi proyek dan lisensi setiap dependensi harus diperiksa sebelum
    rilis.
-   Dokumentasi harus menjelaskan bahwa dukungan perangkat bergantung
    pada hasil validasi perangkat keras.

Lisensi proyek final ditetapkan sebelum publikasi repositori.

## 12. Kriteria Rilis Awal

Rilis awal dapat dipublikasikan ketika: - Aplikasi Qt 6 dapat dibangun
untuk macOS dan Windows. - Backend macOS read-only stabil pada perangkat
referensi. - Backend Windows Boot Camp telah diuji secara terpisah. -
Status kemampuan perangkat ditampilkan secara jujur. - Tidak ada kontrol
tulis yang aktif pada jalur yang belum tervalidasi. - Dokumentasi
instalasi, kompatibilitas, dan batasan tersedia.

Fitur manual fan control dan automatic fan curve hanya boleh dinyatakan
tersedia pada kombinasi perangkat dan sistem operasi yang telah lulus
pengujian.

## 13. Prinsip Akhir Proyek

**Satu aplikasi, satu basis kode UI, dua jalur akses perangkat keras
yang diuji secara terpisah.**

Prioritas proyek adalah menghadirkan alternatif gratis dan open-source
yang aman, transparan, dan benar-benar berfungsi pada MacBook Intel.
Cakupan kompatibilitas ditentukan oleh hasil pengujian, bukan klaim
universal.
