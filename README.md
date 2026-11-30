# XMX01-Binary-Console-Game
Firmware ESP32 untuk alat peraga edukasi XMX-01 Binary Console Game
# XMX-01: Binary Console Game (ESP32)

Firmware untuk alat peraga edukasi interaktif konversi bilangan biner 8-bit ke desimal berbasis mikrokontroler **ESP32** dengan tampilan ganda (**LCD 16x2** dan **OLED SSD1306**).

## Fitur Utama
* **Sistem Akun & Memori NVS:** Mendukung hingga 35 akun siswa beserta penyimpanan skor tertinggi permanen di memori internal ESP32 (`Preferences.h`).
* **Generator Soal Otomatis 8-Bit:** Menghasilkan variasi soal biner 8-bit (`0000 0001` – `1111 1111`) berdasarkan 3 tingkat kesulitan (*Easy*, *Hard*, *Expert*).
* **Dual-Display & Audio Feedback:** Pembagian antarmuka informasi soal pada LCD 16x2, animasi status pada OLED SSD1306, serta efek suara pada Buzzer.
* **Scoreboard Terpisah:** Papan peringkat terpisah untuk masing-masing kategori kesulitan (*Easy*, *Hard*, dan *Expert*).

## Daftar Library Pendukung (Arduino IDE)
Pastikan *library* berikut sudah terinstal melalui **Library Manager** sebelum melakukan kompilasi:
1. `LiquidCrystal_I2C` (by Frank de Brabander)
2. `Adafruit_GFX` (by Adafruit)
3. `Adafruit_SSD1306` (by Adafruit)
4. `Keypad` (by Mark Stanley, Alexander Brevig)
5. `Preferences` & `Wire` *(Library bawaan paket board ESP32)*

## Konfigurasi Pin ESP32
| Komponen | Pin ESP32 | Keterangan |
| :--- | :--- | :--- |
| **LCD 16x2 & OLED SSD1306** | GPIO 21 (SDA), GPIO 22 (SCL) | Komunikasi I2C (`0x27` & `0x3C`) |
| **Buzzer** | GPIO 2 | Efek suara navigasi & jawaban |
| **LED Hijau** | GPIO 4 | Indikator jawaban benar |
| **LED Merah** | GPIO 15 | Indikator jawaban salah |
| **Keypad 4x4 (Baris)** | GPIO 13, 12, 14, 27 | R1 – R4 |
| **Keypad 4x4 (Kolom)** | GPIO 26, 25, 33, 32 | C1 – C4 |
