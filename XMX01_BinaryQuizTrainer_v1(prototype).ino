#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Keypad.h>
#include <Preferences.h>

// =========================================================================
// BAGIAN 1: KONFIGURASI HARDWARE, VARIABEL & DATABASE (JANGAN DIUBAH)
// =========================================================================

LiquidCrystal_I2C lcd(0x27, 16, 2);
Adafruit_SSD1306 oled(128, 64, &Wire, -1);
Preferences pref;

const int pinBuzzer   = 2;
const int pinLEDHijau = 4;
const int pinLEDMerah = 15;

const byte ROWS = 4;
const byte COLS = 4;
char keys[ROWS][COLS] = {
  {'D', 'C', 'B', 'A'},
  {'#', '9', '6', '3'},
  {'0', '8', '5', '2'},
  {'*', '7', '4', '1'}
};
byte rowPins[ROWS] = {13, 12, 14, 27};
byte colPins[COLS] = {26, 33, 32, 18};
Keypad customKeypad = Keypad(makeKeymap(keys), rowPins, colPins, ROWS, COLS);

const String ADMIN_SECRET_CODE = "2148";

enum State {
  BOOTING, LOGIN, LOGIN_PASS, MAIN_MENU, MENU_DIFFICULTY,
  GAMEPLAY, REACTION, RESULT, SCOREBOARD_SELECT, SCOREBOARD_VIEW,
  TIME_OUT, ADMIN_MENU, ADMIN_REG_ID, ADMIN_REG_PASS, ADMIN_DEL_ID
};
State currentState = BOOTING;

String inputLogin = "";
String inputJawaban = "";
int currentLoginID = 0;
int tempAdminID = 0;

int mainMenuIndex = 0;
const int totalMainMenu = 4;
String daftarMainMenu[] = {
  "1. Single Player",
  "2. Local Multi",
  "3. Tournament",
  "4. Score Board"
};

int diffMenuIndex = 0;
const int totalDiffMenu = 3;
String daftarDiff[] = {"1. Easy ", "2. Hard ", "3. Expert "};

int currentStage = 1;
const int totalStage = 5;
int totalSkor = 0;
int totalBenar = 0;
int timeBonus = 0;
int finalScoreWithBonus = 0;

const int MAX_GAME_TIME_SEC = 150;
unsigned long startTime = 0;
int elapsedTimeSec = 0;
int remainingTimeSec = 150;

struct UserData {
  int id;
  String password;
  int score[3]; // 0: Easy, 1: Hard, 2: Expert
  bool registered;
};
UserData users[36];
int sortedRank[35];
int scrollBoardIndex = 0;

String soalBiner = "1010 1010";
int kunciJawaban = 170;

// --- FUNGSI BANTUAN AUDIO & DATABASE ---
void playClick() { tone(pinBuzzer, 1800, 15); }
void playTypingSound() { tone(pinBuzzer, 2200, 15); delay(15); noTone(pinBuzzer); }

void sfxBenar() {
  digitalWrite(pinLEDHijau, HIGH);
  tone(pinBuzzer, 523, 60); delay(70);
  tone(pinBuzzer, 659, 60); delay(70);
  tone(pinBuzzer, 784, 100); delay(110);
  delay(400);
  digitalWrite(pinLEDHijau, LOW);
}

void sfxSalah() {
  digitalWrite(pinLEDMerah, HIGH);
  tone(pinBuzzer, 150, 120); delay(130);
  delay(400);
  digitalWrite(pinLEDMerah, LOW);
}

void sfxTimeOut() {
  for (int i = 0; i < 3; i++) {
    digitalWrite(pinLEDMerah, HIGH);
    tone(pinBuzzer, 200, 200); delay(250);
    digitalWrite(pinLEDMerah, LOW); delay(100);
  }
}
void loadDataFromFlash() {
  pref.begin("xmx01_data", true);
  for (int i = 1; i <= 35; i++) {
    String prefix = "u" + String(i);
    users[i].id = i;
    users[i].registered = pref.getBool((prefix + "_reg").c_str(), false);
    users[i].password = pref.getString((prefix + "_pass").c_str(), "");
    users[i].score[0] = pref.getInt((prefix + "_sc0").c_str(), 0); // Skor Easy
    users[i].score[1] = pref.getInt((prefix + "_sc1").c_str(), 0); // Skor Hard
    users[i].score[2] = pref.getInt((prefix + "_sc2").c_str(), 0); // Skor Expert
  }
  pref.end();
}
void saveUserToFlash(int id) {
  pref.begin("xmx01_data", false);
  String prefix = "u" + String(id);
  pref.putBool((prefix + "_reg").c_str(), users[id].registered);
  pref.putString((prefix + "_pass").c_str(), users[id].password);
  pref.putInt((prefix + "_sc0").c_str(), users[id].score[0]);
  pref.putInt((prefix + "_sc1").c_str(), users[id].score[1]);
  pref.putInt((prefix + "_sc2").c_str(), users[id].score[2]);
  pref.end();
}
void clearAllFlashMemo() {
  pref.begin("xmx01_data", false);
  pref.clear();
  pref.end();
  for (int i = 1; i <= 35; i++) {
    users[i].registered = false;
    users[i].password = "";
    users[i].score[0] = 0; users[i].score[1] = 0; users[i].score[2] = 0;
  }
}

void updateRanking(int mode) {
  for (int i = 0; i < 35; i++) sortedRank[i] = i + 1;
  for (int i = 0; i < 34; i++) {
    for (int j = i + 1; j < 35; j++) {
      if (users[sortedRank[j]].score[mode] > users[sortedRank[i]].score[mode]) {
        int temp = sortedRank[i];
        sortedRank[i] = sortedRank[j];
        sortedRank[j] = temp;
      }
    }
  }
}

int getPlayerRank(int id, int mode) {
  updateRanking(mode);
  for (int i = 0; i < 35; i++) {
    if (sortedRank[i] == id) return i + 1;
  }
  return 35;
}
// --- GENERATOR SOAL OTOMATIS BERDASARKAN DIFFICULTY ---
void generateSoalBiner() {
  int jumlahBit = 8; // Kunci di angka 8 agar semua mode tampil 8 digit penuh
  int minVal = 1;
  int maxVal = 15;

  // Tentukan range angka saja (jumlahBit tetap 8)
  if (diffMenuIndex == 0) {        // Easy: 0000 0001 - 0000 1111
    minVal = 1; maxVal = 15;
  } else if (diffMenuIndex == 1) { // Hard: 0001 0000 - 0011 1111
    minVal = 16; maxVal = 63;
  } else if (diffMenuIndex == 2) { // Expert: 0100 0000 - 1111 1111
    minVal = 64; maxVal = 255;
  }

  // Acak angka baru (pastikan tidak kembar dengan soal sebelumnya)
  int angkaBaru = random(minVal, maxVal + 1);
  while (angkaBaru == kunciJawaban) {
    angkaBaru = random(minVal, maxVal + 1);
  }
  kunciJawaban = angkaBaru;

  // Ubah angka desimal menjadi teks biner 8-bit dengan spasi di tengah
  soalBiner = "";
  for (int i = jumlahBit - 1; i >= 0; i--) {
    soalBiner += ((kunciJawaban >> i) & 1) ? "1" : "0";
    if (i == 4) {
      soalBiner += " "; // Spasi pemisah setelah 4 digit pertama
    }
  }
}

// =========================================================================
// BAGIAN 2: KHUSUS TAMPILAN LCD 16x2 (SILAKAN EDIT TEKS/POSISI DI SINI)
// =========================================================================

// Efek mengetik huruf demi huruf khusus LCD
void lcdKetikPerHuruf(int baris, String teks, int jedaMs) {
  lcd.setCursor(0, baris); // Mulai dari kolom 0, baris 0 atau 1
  for (int i = 0; i < teks.length(); i++) {
    lcd.print(teks[i]);    // Cetak 1 karakter
    playTypingSound();     // Bunyi ketikan
    delay(jedaMs);         // Jeda antar huruf
  }
}

// 1. Tampilan LCD saat Booting
void tampilLCD_Booting() {
  lcd.clear();                                   // Bersihkan layar LCD
  lcdKetikPerHuruf(0, "power on", 120);          // Ketik "power on" di baris atas (0)
  delay(1200);                                   // Tahan 1.2 detik
  lcd.clear();                                   // Bersihkan layar LCD
  lcdKetikPerHuruf(0, "SERI: XMX-01-V1", 90);    // Ketik kode seri di baris atas (0)
  lcdKetikPerHuruf(1, "STATUS: READY!", 70);     // Ketik status siap di baris bawah (1)
  delay(1500);                                   // Tahan 1.5 detik
}

// 2. Tampilan LCD saat Login Absen & Password
void tampilLCD_Login() {
  lcd.clear();
  if (currentState == LOGIN) {
    lcd.setCursor(0, 0); lcd.print("NO ABSEN (1-35):"); // Baris 0: Judul
    String visibleLogin = inputLogin.substring(0, min((int)inputLogin.length(), 2)); // Batasi tampil 2 digit
    lcd.setCursor(0, 1); lcd.print(">" + visibleLogin); // Baris 1: Angka absen yang diketik
  } else if (currentState == LOGIN_PASS) {
    lcd.setCursor(0, 0); lcd.print("PASS (DDMMYY):");   // Baris 0: Judul password
    lcd.setCursor(0, 1); lcd.print(">");                // Baris 1: Simbol awal
    for (int i = 0; i < inputLogin.length(); i++) lcd.print("*"); // Ubah angka jadi bintang (*)
  }
}

// 3. Tampilan LCD saat Main Menu
void tampilLCD_MainMenu() {
  lcd.clear();
  lcd.setCursor(0, 0); lcd.print("== MAIN MENU ==");          // Baris 0: Header
  lcd.setCursor(0, 1); lcd.print(daftarMainMenu[mainMenuIndex]); // Baris 1: Pilihan menu aktif
}

// 4. Tampilan LCD saat Pilih Tingkat Kesulitan
void tampilLCD_Difficulty() {
  lcd.clear();
  lcd.setCursor(0, 0); lcd.print("DIFFICULTY MODE");          // Baris 0: Header
  lcd.setCursor(0, 1); lcd.print(daftarDiff[diffMenuIndex]);    // Baris 1: Pilihan difficulty aktif
}

// 5. Tampilan LCD saat Menu Admin
void tampilLCD_Admin() {
  lcd.clear();
  if (currentState == ADMIN_MENU) {
    lcd.setCursor(0, 0); lcd.print("1.REG 2.DEL");      // Baris 0: Pilihan 1 & 2
    lcd.setCursor(0, 1); lcd.print("3.CLR MEMO");       // Baris 1: Pilihan 3
  } else if (currentState == ADMIN_REG_ID) {
    lcd.setCursor(0, 0); lcd.print("REG ID (1-35):");   // Baris 0: Judul daftar ID
    lcd.setCursor(0, 1); lcd.print(">" + inputLogin);   // Baris 1: Input ID
  } else if (currentState == ADMIN_REG_PASS) {
    lcd.setCursor(0, 0); lcd.print("SET DDMMYY:");      // Baris 0: Judul buat password
    lcd.setCursor(0, 1); lcd.print(">" + inputLogin);   // Baris 1: Input password
  } else if (currentState == ADMIN_DEL_ID) {
    lcd.setCursor(0, 0); lcd.print("DEL ID (1-35):");   // Baris 0: Judul hapus ID
    lcd.setCursor(0, 1); lcd.print(">" + inputLogin);   // Baris 1: Input ID
  }
}

// 6. Tampilan LCD saat Hitung Mundur Mulai Game
void tampilLCD_Countdown(int angka) {
  lcd.clear();
  if (angka > 0) {
    lcd.setCursor(0, 0); lcd.print(" READY TO START "); // Baris 0: Teks siap
    lcd.setCursor(7, 1); lcd.print(angka);              // Baris 1 tengah: Angka 3, 2, 1
  } else {
    lcd.setCursor(0, 0); lcd.print("=== START! ===");   // Baris 0: Mulai
    lcd.setCursor(6, 1); lcd.print("GO!!");             // Baris 1 tengah: GO!!
  }
}

// 7. Tampilan LCD saat Bermain (Soal & Input Jawaban)
void tampilLCD_Gameplay() {
  lcd.clear();
  lcd.setCursor(0, 0); lcd.print(soalBiner);              // Baris 0: Soal angka biner
  lcd.setCursor(0, 1); lcd.print("Jwb: " + inputJawaban); // Baris 1: Jawaban yang diketik siswa
}

// 8. Tampilan LCD untuk Kalimat Reaksi Peringkat
void tampilLCD_Reaction(int ranking) {
  lcd.clear();
  if (ranking <= 10) {
    lcd.setCursor(0, 0); lcd.print("Overheat ya :)");   // Baris 0: Reaksi Top 1-10
  } else if (ranking <= 20) {
    lcd.setCursor(0, 0); lcd.print("ok gas, otw top");  // Baris 0: Reaksi Top 11-20
    lcd.setCursor(0, 1); lcd.print("10 langsung gas");  // Baris 1: Lanjutan teks
  } else {
    lcd.setCursor(0, 0); lcd.print("kasih understand"); // Baris 0: Reaksi Rank 21-35
    lcd.setCursor(0, 1); lcd.print("biar peapole2 know");     // Baris 1: Lanjutan teks
  }
}

// 9. Tampilan LCD saat Waktu Habis
void tampilLCD_TimeOut() {
  lcd.clear();
  lcd.setCursor(0, 0); lcd.print("   TIME OUT!    ");   // Baris 0: Peringatan waktu habis
  lcd.setCursor(0, 1); lcd.print("  GAME OVER!    ");   // Baris 1: Game over
}

// 10. Tampilan LCD saat Skor Akhir Muncul
void tampilLCD_Result() {
  lcd.clear();
  lcd.setCursor(0, 0); lcd.print("STAGE CLEARED!");                       // Baris 0: Selesai
  lcd.setCursor(0, 1); lcd.print("SCORE: " + String(finalScoreWithBonus)); // Baris 1: Total skor
}

// 11. Tampilan LCD saat Melihat Scoreboard
void tampilLCD_Scoreboard(int rankKe, int idSiswa, int skorSiswa) {
  lcd.clear();
  lcd.setCursor(0, 0); lcd.print("== SCOREBOARD ==");   // Baris 0: Header
  lcd.setCursor(0, 1);                                  // Baris 1: Info ringkas ranking
  lcd.print("#"); lcd.print(rankKe);
  lcd.print(" ID:"); lcd.print(idSiswa);
  lcd.print(" "); lcd.print(skorSiswa);
}


// =========================================================================
// BAGIAN 3: KHUSUS TAMPILAN OLED 128x64 (SILAKAN EDIT KOORDINAT/UKURAN DI SINI)
// =========================================================================

// 1. Gambar Logo Tombol Power di OLED saat Booting
void tampilOLED_PowerLogo() {
  oled.clearDisplay();
  oled.drawCircle(64, 36, 18, SSD1306_WHITE);           // Lingkaran luar (X=64, Y=36, Radius=18)
  oled.drawCircle(64, 36, 17, SSD1306_WHITE);           // Lingkaran dalam untuk menebalkan garis
  oled.fillRect(58, 16, 12, 10, SSD1306_BLACK);         // Kotak hitam pemotong bagian atas lingkaran
  oled.fillRect(63, 14, 3, 18, SSD1306_WHITE);          // Garis vertikal putih di tengah
  oled.display();                                       // Tampilkan ke layar OLED
}

// 2. Tampilan OLED saat Login Absen & Password
void tampilOLED_Login() {
  oled.clearDisplay();
  oled.setTextSize(1);
  oled.setTextColor(WHITE);
  oled.setCursor(22, 28);
  oled.print("XMX-01 STANDBY");
  oled.display();
}

// 3. Tampilan OLED saat Main Menu
void tampilOLED_MainMenu() {
  oled.clearDisplay();
  oled.setTextSize(1); oled.setTextColor(WHITE);
  oled.setCursor(0, 0);  oled.println("=== GAME MENU ===");
  oled.setCursor(0, 16); oled.println("-------------------");
  oled.setCursor(0, 32); oled.println(daftarMainMenu[mainMenuIndex]);
  oled.display();
}

// 4. Tampilan OLED saat Pilih Tingkat Kesulitan
void tampilOLED_Difficulty() {
  oled.clearDisplay();
  oled.setTextSize(1); oled.setTextColor(WHITE);
  oled.setCursor(0, 0);  oled.println("=== DIFFICULTY ===");
  oled.setCursor(0, 16); oled.println("-------------------");
  oled.setCursor(0, 32); oled.println(daftarDiff[diffMenuIndex]);
  oled.display();
}

// 5. Tampilan OLED saat Menu Admin
void tampilOLED_Admin() {
  oled.clearDisplay();
  oled.setTextSize(1); oled.setTextColor(WHITE);
  oled.setCursor(0, 0);  oled.println("=== ADMIN MENU ===");
  oled.setCursor(0, 16); oled.println("--------------------");
}

// 6. Tampilan OLED saat Hitung Mundur Mulai Game
void tampilOLED_Countdown(int angka) {
  oled.clearDisplay();
  oled.setTextColor(WHITE);
  if (angka > 0) {
    oled.setTextSize(1); oled.setCursor(30, 0); oled.println("GET READY!");
    oled.setTextSize(3); oled.setCursor(55, 25); oled.print(angka); // Angka besar di tengah
  } else {
    oled.setTextSize(3); oled.setCursor(40, 20); oled.print("GO!");   // Teks GO! besar
  }
  oled.display();
}

// 7. Tampilan OLED Dashboard Utama saat Bermain
void tampilOLED_Gameplay() {
  oled.clearDisplay();
  oled.setTextSize(1); oled.setTextColor(WHITE);
  oled.setCursor(0, 4);  oled.print("STAGE : "); oled.print(currentStage); oled.print("/"); oled.print(totalStage);
  oled.setCursor(0, 18); oled.print("TIMER : "); oled.print(remainingTimeSec); oled.print("s");
  oled.setCursor(0, 32); oled.print("SCORE : "); oled.print(totalSkor); oled.print(" PTS");
  oled.setCursor(0, 46); oled.print("BENAR : "); oled.print(totalBenar); oled.print(" SOAL");
  oled.display();
}

// 8. Tampilan OLED Cutscene Jawaban Benar / Salah (1.2 Detik)
void tampilOLED_Cutscene(bool isCorrect, int corrAns) {
  oled.clearDisplay();
  oled.setTextColor(SSD1306_WHITE);
  if (isCorrect) {
    oled.setTextSize(2); oled.setCursor(16, 10); oled.print("MANTAP!");
    oled.setTextSize(1); oled.setCursor(8, 38);  oled.print("JAWABAN BENAR!");
  } else {
    oled.setTextSize(1); oled.setCursor(10, 8);  oled.print("! JAWABAN SALAH !");
    oled.setCursor(10, 32); oled.print("JAWABANNYA : ");
    oled.setTextSize(2); oled.print(corrAns); // Kunci jawaban ditampilkan besar
  }
  oled.display();
  delay(1200); // Tahan cutscene selama 1.2 detik
}

// 9. Tampilan OLED untuk Kalimat Reaksi Peringkat
void tampilOLED_Reaction(int ranking) {
  oled.clearDisplay();
  oled.setTextColor(WHITE); oled.setTextSize(1);
  oled.setCursor(10, 0); oled.print("== Game Clear ==");
  if (ranking <= 10) {
    oled.setCursor(0, 24); oled.print("Overheat ya :)");
  } else if (ranking <= 20) {
    oled.setCursor(0, 24); oled.print("ok gas2, otw top 10");
    oled.setCursor(0, 36); oled.print("langsung gas");
  } else {
    oled.setCursor(0, 24); oled.print("kasih understand");
    oled.setCursor(0, 36); oled.print("biar peapole know");
  }
  oled.setCursor(0, 54); oled.print("Tekan [*] NEXT");
  oled.display();
}

// 10. Tampilan OLED saat Waktu Habis
void tampilOLED_TimeOut() {
  oled.clearDisplay();
  oled.setTextSize(2); oled.setTextColor(WHITE);
  oled.setCursor(10, 10); oled.println("TIME OUT!");
  oled.setTextSize(1);
  oled.setCursor(0, 35);  oled.println("Waktu Habis!");
  oled.display();
}

// 11. Tampilan OLED saat Skor Akhir Muncul
void tampilOLED_Result() {
  oled.clearDisplay();
  oled.setTextSize(1); oled.setTextColor(WHITE);
  oled.setCursor(10, 0); oled.println("=== SCORE RESULT ==");
  oled.setCursor(0, 12); oled.println("--------------------");
  oled.setCursor(0, 22); oled.print("Base Score : "); oled.println(totalSkor);
  oled.setCursor(0, 32); oled.print("Time Left  : "); oled.print(remainingTimeSec); oled.println("s");
  oled.setCursor(0, 42); oled.print("Time Bonus : +"); oled.println(timeBonus);
  oled.setCursor(0, 54); oled.print("TOTAL SKOR : "); oled.println(finalScoreWithBonus);
  oled.display();
}

// 12. Tampilan OLED saat Melihat Scoreboard
void tampilOLED_Scoreboard(int rankKe, int idSiswa, int skorSiswa) {
  oled.clearDisplay();
  oled.setTextSize(1); oled.setTextColor(WHITE);
  oled.setCursor(0, 0);  oled.print("SCOREBOARD (1-35)");
  oled.setCursor(0, 12); oled.println("--------------------");
  oled.setCursor(0, 24); oled.print("RANK : #"); oled.println(rankKe);
  oled.setCursor(0, 36); oled.print("ABSEN: "); oled.println(idSiswa);
  oled.setCursor(0, 48); oled.print("SCORE: "); oled.print(skorSiswa); oled.println(" PTS");
  oled.display();
}


// =========================================================================
// BAGIAN 4: PENGGABUNG TAMPILAN & LOGIKA SISTEM UTAMA (JANGAN DIUBAH)
// =========================================================================

void updateLayarLogin()      { tampilLCD_Login(); tampilOLED_Login(); }
void updateLayarMainMenu()   { tampilLCD_MainMenu(); tampilOLED_MainMenu(); }
void updateLayarDifficulty() { tampilLCD_Difficulty(); tampilOLED_Difficulty(); }
void updateLayarAdmin()      { tampilLCD_Admin(); tampilOLED_Admin(); }
void updateLayarGameplay()   { tampilLCD_Gameplay(); tampilOLED_Gameplay(); }
void updateLayarResult()     { tampilLCD_Result(); tampilOLED_Result(); }

void updateLayarReaction() {
  int myRank = getPlayerRank(currentLoginID, diffMenuIndex);
  tampilLCD_Reaction(myRank);
  tampilOLED_Reaction(myRank);
}

void updateLayarScoreboard() {
  updateRanking(diffMenuIndex);
  int id = sortedRank[scrollBoardIndex];
  tampilLCD_Scoreboard(scrollBoardIndex + 1, id, users[id].score[diffMenuIndex]);
  tampilOLED_Scoreboard(scrollBoardIndex + 1, id, users[id].score[diffMenuIndex]);
}

void jalankanCountdown() {
  for (int i = 3; i >= 1; i--) {
    tampilLCD_Countdown(i);
    tampilOLED_Countdown(i);
    tone(pinBuzzer, 440, 80); delay(1000);
  }
  tampilLCD_Countdown(0);
  tampilOLED_Countdown(0);
  digitalWrite(pinLEDHijau, HIGH); tone(pinBuzzer, 880, 250); delay(300); digitalWrite(pinLEDHijau, LOW);
}

void setup() {
  lcd.init();
  lcd.backlight();
  oled.begin(SSD1306_SWITCHCAPVCC, 0x3C);

  pinMode(pinBuzzer, OUTPUT);
  pinMode(pinLEDHijau, OUTPUT);
  pinMode(pinLEDMerah, OUTPUT);

  loadDataFromFlash();
  randomSeed(esp_random());
  // Jalankan Booting Terpisah
  tampilOLED_PowerLogo();
  tampilLCD_Booting();

  currentState = LOGIN;
  updateLayarLogin();
}

void loop() {
  // Timer Gameplay
  if (currentState == GAMEPLAY) {
    int currentElapsed = (millis() - startTime) / 1000;
    if (currentElapsed != elapsedTimeSec) {
      elapsedTimeSec = currentElapsed;
      remainingTimeSec = MAX_GAME_TIME_SEC - elapsedTimeSec;

      if (remainingTimeSec <= 0) {
        remainingTimeSec = 0;
        currentState = TIME_OUT;
        if (totalSkor > users[currentLoginID].score[diffMenuIndex]) {
          users[currentLoginID].score[diffMenuIndex] = totalSkor;
          saveUserToFlash(currentLoginID);
        }
        tampilLCD_TimeOut();
        tampilOLED_TimeOut();
        sfxTimeOut();
        delay(2000);
        currentState = REACTION;
        updateLayarReaction();
        return;
      }
      updateLayarGameplay();
    }
  }

  char key = customKeypad.getKey();

  if (key) {
    playClick();

    // 1. INPUT ANGKA (0 - 9)
    if (key >= '0' && key <= '9') {
      if (currentState == LOGIN) {
        if (inputLogin.length() < 4) { inputLogin += key; updateLayarLogin(); }
      }
      else if (currentState == LOGIN_PASS) {
        if (inputLogin.length() < 6) { inputLogin += key; updateLayarLogin(); }
      }
      else if (currentState == ADMIN_REG_ID || currentState == ADMIN_DEL_ID) {
        if (inputLogin.length() < 2) { inputLogin += key; updateLayarAdmin(); }
      }
      else if (currentState == ADMIN_REG_PASS) {
        if (inputLogin.length() < 6) { inputLogin += key; updateLayarAdmin(); }
      }
      else if (currentState == GAMEPLAY && inputJawaban.length() < 3) {
        inputJawaban += key; updateLayarGameplay();
      }
      else if (currentState == ADMIN_MENU) {
        if (key == '1') { currentState = ADMIN_REG_ID; inputLogin = ""; updateLayarAdmin(); }
        else if (key == '2') { currentState = ADMIN_DEL_ID; inputLogin = ""; updateLayarAdmin(); }
        else if (key == '3') {
          clearAllFlashMemo(); lcd.clear(); lcd.setCursor(0, 0); lcd.print("MEMORY CLEARED!");
          delay(1500); inputLogin = ""; updateLayarAdmin();
        }
      }
    }
    // 2. NAVIGASI ATAS (A)
    else if (key == 'A') {
      if (currentState == MAIN_MENU) {
        mainMenuIndex = (mainMenuIndex - 1 + totalMainMenu) % totalMainMenu;
        updateLayarMainMenu();
      } else if (currentState == MENU_DIFFICULTY || currentState == SCOREBOARD_SELECT) {
        diffMenuIndex = (diffMenuIndex - 1 + totalDiffMenu) % totalDiffMenu;
        updateLayarDifficulty();
      } else if (currentState == SCOREBOARD_VIEW) {
        if (scrollBoardIndex > 0) scrollBoardIndex--;
        updateLayarScoreboard();
      }
    }
    // 3. NAVIGASI BAWAH (B)
    else if (key == 'B') {
      if (currentState == MAIN_MENU) {
        mainMenuIndex = (mainMenuIndex + 1) % totalMainMenu;
        updateLayarMainMenu();
      } else if (currentState == MENU_DIFFICULTY || currentState == SCOREBOARD_SELECT) {
        diffMenuIndex = (diffMenuIndex + 1) % totalDiffMenu;
        updateLayarDifficulty();
      } else if (currentState == SCOREBOARD_VIEW) {
        if (scrollBoardIndex < 34) scrollBoardIndex++;
        updateLayarScoreboard();
      }
    }
    // 4. CLEAR ALL (C)
    else if (key == 'C') {
      if (currentState == LOGIN || currentState == LOGIN_PASS) {
        inputLogin = ""; updateLayarLogin();
      } else if (currentState == ADMIN_REG_ID || currentState == ADMIN_REG_PASS || currentState == ADMIN_DEL_ID) {
        inputLogin = ""; updateLayarAdmin();
      } else if (currentState == GAMEPLAY) {
        inputJawaban = ""; updateLayarGameplay();
      }
    }
    // 5. BACKSPACE (D)
    else if (key == 'D') {
      if ((currentState == LOGIN || currentState == LOGIN_PASS) && inputLogin.length() > 0) {
        inputLogin.remove(inputLogin.length() - 1); updateLayarLogin();
      } else if ((currentState == ADMIN_REG_ID || currentState == ADMIN_REG_PASS || currentState == ADMIN_DEL_ID) && inputLogin.length() > 0) {
        inputLogin.remove(inputLogin.length() - 1); updateLayarAdmin();
      } else if (currentState == GAMEPLAY && inputJawaban.length() > 0) {
        inputJawaban.remove(inputJawaban.length() - 1); updateLayarGameplay();
      }
    }
    // 6. BACK (#)
    else if (key == '#') {
      if (currentState == MAIN_MENU || currentState == LOGIN_PASS || currentState == ADMIN_MENU) {
        currentState = LOGIN; inputLogin = ""; updateLayarLogin();
      } else if (currentState == MENU_DIFFICULTY || currentState == SCOREBOARD_VIEW) {
        currentState = MAIN_MENU; updateLayarMainMenu();
      } else if (currentState == ADMIN_REG_ID || currentState == ADMIN_REG_PASS || currentState == ADMIN_DEL_ID) {
        currentState = ADMIN_MENU; inputLogin = ""; updateLayarAdmin();
      } else if (currentState == TIME_OUT || currentState == RESULT) {
        currentState = MAIN_MENU; updateLayarMainMenu();
      }
    }
    // 7. CONFIRM / ENTER (*)
    else if (key == '*') {
      if (currentState == LOGIN) {
        if (inputLogin == ADMIN_SECRET_CODE) {
          inputLogin = ""; currentState = ADMIN_MENU; updateLayarAdmin();
        } else {
          int absenNum = inputLogin.toInt();
          if (absenNum >= 1 && absenNum <= 35) {
            if (users[absenNum].registered) {
              currentLoginID = absenNum;
              inputLogin = ""; currentState = LOGIN_PASS; updateLayarLogin();
            } else {
              lcd.clear(); lcd.setCursor(0, 0); lcd.print("NOT REGISTERED!");
              sfxSalah(); delay(1500); inputLogin = ""; updateLayarLogin();
            }
          } else {
            lcd.clear(); lcd.setCursor(0, 0); lcd.print("ABSEN INVALID!");
            sfxSalah(); delay(1500); inputLogin = ""; updateLayarLogin();
          }
        }
      }
      else if (currentState == LOGIN_PASS) {
        if (inputLogin == users[currentLoginID].password) {
          sfxBenar(); currentState = MAIN_MENU; updateLayarMainMenu();
        } else {
          lcd.clear(); lcd.setCursor(0, 0); lcd.print("WRONG PASSWORD!");
          sfxSalah(); delay(1500); inputLogin = ""; updateLayarLogin();
        }
      }
      else if (currentState == MAIN_MENU) {
        if (mainMenuIndex == 3) {
          currentState = SCOREBOARD_SELECT; updateLayarDifficulty(); // 1. Masuk pilih kategori dulu
        } else {
          currentState = MENU_DIFFICULTY; updateLayarDifficulty();
        }
      }
      else if (currentState == SCOREBOARD_SELECT) { // 2. Setelah pilih kategori, tampilkan daftar skor
        scrollBoardIndex = 0; currentState = SCOREBOARD_VIEW; updateLayarScoreboard();
      }
      else if (currentState == MENU_DIFFICULTY) {
        jalankanCountdown();
        currentStage = 1; totalSkor = 0; totalBenar = 0; timeBonus = 0; finalScoreWithBonus = 0; inputJawaban = "";
        generateSoalBiner();
        startTime = millis(); elapsedTimeSec = 0; remainingTimeSec = MAX_GAME_TIME_SEC;
        currentState = GAMEPLAY; updateLayarGameplay();
      }
      else if (currentState == GAMEPLAY && inputJawaban.length() > 0) {
        if (inputJawaban.toInt() == kunciJawaban) {
          totalSkor += 100; totalBenar++; sfxBenar(); tampilOLED_Cutscene(true, kunciJawaban);
        } else {
          sfxSalah(); tampilOLED_Cutscene(false, kunciJawaban);
        }

        if (currentStage < totalStage) {
          currentStage++; inputJawaban = ""; generateSoalBiner(); updateLayarGameplay();
        } else {
          timeBonus = remainingTimeSec / 2; // (Ganti angka 10 sesuai pengurangan bonusmu)
          finalScoreWithBonus = totalSkor + timeBonus;
          if (finalScoreWithBonus > users[currentLoginID].score[diffMenuIndex]) { // 3. Simpan skor sesuai mode
            users[currentLoginID].score[diffMenuIndex] = finalScoreWithBonus;
            saveUserToFlash(currentLoginID);
          }
          currentState = REACTION; updateLayarReaction();
        }
      }
      else if (currentState == REACTION) {
        currentState = RESULT; updateLayarResult();
      }
      else if (currentState == RESULT) {
        currentState = MAIN_MENU; updateLayarMainMenu();
      }
      else if (currentState == ADMIN_REG_ID) {
        int idVal = inputLogin.toInt();
        if (idVal >= 1 && idVal <= 35) {
          if (users[idVal].registered) {
            lcd.clear(); lcd.print("ALREADY REG!"); delay(1500);
            currentState = ADMIN_MENU; inputLogin = ""; updateLayarAdmin();
          } else {
            tempAdminID = idVal; currentState = ADMIN_REG_PASS; inputLogin = ""; updateLayarAdmin();
          }
        }
      }
      else if (currentState == ADMIN_REG_PASS) {
        if (inputLogin.length() == 6) {
          int dd = inputLogin.substring(0, 2).toInt();
          int mm = inputLogin.substring(2, 4).toInt();
          if (dd >= 1 && dd <= 31 && mm >= 1 && mm <= 12) {
            users[tempAdminID].registered = true;
            users[tempAdminID].password = inputLogin;
            users[tempAdminID].score[0] = 0; users[tempAdminID].score[1] = 0; users[tempAdminID].score[2] = 0;
            saveUserToFlash(tempAdminID);
            lcd.clear(); lcd.print("SUCCESS REG!"); sfxBenar(); delay(1500);
            currentState = ADMIN_MENU; inputLogin = ""; updateLayarAdmin();
          }
        }
      }
      else if (currentState == ADMIN_DEL_ID) {
        int idVal = inputLogin.toInt();
        if (idVal >= 1 && idVal <= 35) {
          users[idVal].score[0] = 0; users[idVal].score[1] = 0; users[idVal].score[2] = 0;
          saveUserToFlash(idVal);
          lcd.clear(); lcd.print("USER DELETED!"); sfxBenar(); delay(1500);
          currentState = ADMIN_MENU; inputLogin = ""; updateLayarAdmin();
        }
      }
    }
  }
}
