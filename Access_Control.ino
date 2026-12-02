
#include <EEPROM.h>
#include <SPI.h>
#include <MFRC522.h>
#include <Wire.h>
#include <Keypad.h>

// Röle ve LED bağlantı pinleri
#define ROLE_PIN 3           // Kapıyı açan rölenin bağlı olduğu pin
#define BUZZER_PIN 4         // Sesli geri bildirim için buzzer
#define MAVI_LED_PIN 5       // Hatalı işlemde yanan kırmızı LED
#define KIRMIZI_LED_PIN 6    // Hatalı işlemde yanan kırmızı LED
#define YESIL_LED_PIN 7      // Doğru işlemde yanan yeşil LED

// Süre sabitleri
#define YENIDEN_BASLAT_SURESI 172800000 // 48 saat (ms cinsinden)
#define SIFRE_ZAMAN_ASIMI 10000         // 10 saniye (ms cinsinden), şifre giriş süresi sınırı

MFRC522 rfid(10, 9); // RFID modülü için pin tanımları
char tusTakimiDizilimi[4][3] = {
    {'1', '2', '3'},
    {'4', '5', '6'},
    {'7', '8', '9'},
    {'*', '0', '#'}
};

Keypad tusTakimi(makeKeymap(tusTakimiDizilimi), (byte[4]) { A5, A4, A3, A2 }, (byte[3]) { A1, A0, 2 }, 4, 3);


// EEPROM'da saklanan şifreler
char kayitliSifre[4];         // EEPROM'dan yüklenen geçerli şifre
char girilenSifre[4];         // Kullanıcı tarafından girilen şifre
char yoneticiSifresi[4] = {'1', '9', '2', '3'}; // Şifre değiştirme yetkisi için yönetici şifresi

// Geçerli kart UID'leri
byte gecerliKartlar[][5] = {
    {160, 138, 135, 32}, // Beyaz kart
    {14, 17, 72, 250},     // Antalya kart
    {144, 228, 12, 125},   // Anahtar kart
    {64, 123, 148, 125},   // Anahtar kart 2
    {78, 223, 123, 110}    // Anahtar kart 3
};

// Durum değişkenleri
unsigned long sonTusaBasimZamani = 0;   // Son tuşa basıldığı zamanın kaydı
unsigned long sistemBaslangicZamani = 0; // Sistem başlangıç zamanı
int sifreIndex = 0;                     // Girilen şifrenin geçerli uzunluğu
int yildizBasmaSayaci = 0;              // Yönetici şifre moduna geçiş için '*' tuşunun basılma sayısı


//----------------------------------------------------------------------------------------------------------------------------------------
void setup() {
    delay(1000);
    Serial.begin(9600);
    
    // Giriş/çıkış pinleri ayarlandı
    pinMode(ROLE_PIN, OUTPUT);
    pinMode(YESIL_LED_PIN, OUTPUT);
    pinMode(KIRMIZI_LED_PIN, OUTPUT);
    pinMode(BUZZER_PIN, OUTPUT);
    digitalWrite(ROLE_PIN, LOW);

    SPI.begin();
    rfid.PCD_Init();
    rfid.PCD_AntennaOn();  // Anteni aç

    // EEPROM'dan şifreyi yükle, boş ise varsayılan şifre ayarla
    if (EEPROM.read(6) == 255) {
        EEPROM.write(6, 1); // EEPROM'a bir işaretçi yazılır (şifre var mı kontrolü için)
        EEPROM.write(0, '1');
        EEPROM.write(1, '2');
        EEPROM.write(2, '3');
        EEPROM.write(3, '4');
    }

    for (int i = 0; i < 4; i++) {
        kayitliSifre[i] = EEPROM.read(i);
    }

    // Sistem başlangıç zamanı
    sistemBaslangicZamani = millis();
}
//----------------------------------------------------------------------------------------------------------------------------------------
void loop() {
    unsigned long mevcutZaman = millis();
    char basilanTus = tusTakimi.getKey();

    // Tuş takımı kontrolü
    if (basilanTus) {
        tusIsle(basilanTus);            // Girilen tuşa göre işlem yapar
        sonTusaBasimZamani = mevcutZaman; // Zaman kaydını günceller
    }

    // Şifre giriş süresi doldu kontrolü
    if (sifreIndex > 0 && (mevcutZaman - sonTusaBasimZamani > SIFRE_ZAMAN_ASIMI)) {
        sifreyiSifirla();               // Şifre giriş süresi dolarsa giriş sıfırlanır
        geriBildirim(false, "Şifre giriş süresi doldu!");
    }

    // Kart işlemleri
    if (rfid.PICC_IsNewCardPresent() && rfid.PICC_ReadCardSerial()) {
        if (kartDogrula(rfid.uid.uidByte)) {
            erisimOnay();               // Geçerli kartla kapıyı açar
        } else {
            geriBildirim(false, "Yetkisiz Kart"); // Yetkisiz kart uyarısı
            ekranaYazdir();
        }
        rfid.PICC_HaltA();              // RFID işlemini sonlandırır
    }

    // Otomatik yeniden başlatma
    if (mevcutZaman - sistemBaslangicZamani >= YENIDEN_BASLAT_SURESI) {
        sistemiYenidenBaslat();         // Sistem otomatik olarak yeniden başlatılır
    }
}
// Girilen tuşları işler---------------------------------------------------------------------------------------------------------
void tusIsle(char tus) {
    tone(BUZZER_PIN, 523, 100);          // Her tuşa basıldığında kısa sesli geri bildirim
    delay(50);                           // Ses arasında kısa bir gecikme (isteğe bağlı)

    if (tus == '*') {
        yildizBasmaSayaci++;            // '*' tuşuna basıldıkça sayaç artırılır
        if (yildizBasmaSayaci == 3) {   // 3 kez '*' tuşuna basılırsa şifre değiştirme moduna geçilir
            sifreDegistir();
            return;
        } else if (yildizBasmaSayaci > 3) { // 3’ten fazla '*' tuşuna basılırsa hata olarak değerlendirilir
            Serial.println("Hatalı tuşlama!");
            geriBildirim(false, "Geçersiz Tuş"); // Kullanıcıya uyarı verilir
            sifreyiSifirla();             // Şifre girişi sıfırlanır
            return;
        }
    } else {
        yildizBasmaSayaci = 0;          // Farklı bir tuş basıldığında yıldız sayacı sıfırlanır
    }

    if (sifreIndex < 4) {
        girilenSifre[sifreIndex++] = tus; // Girilen tuş şifre dizisine eklenir
    }

    if (sifreIndex == 4) {              // 4 haneli şifre tamamlandığında kontrol yapılır
        if (strncmp(girilenSifre, kayitliSifre, 4) == 0) {
            erisimOnay();               // Şifre doğruysa erişim sağlanır
        } else {
            geriBildirim(false, "Yanlış Şifre"); // Şifre yanlışsa uyarı verilir
        }
        sifreyiSifirla();               // Her durumda şifre girişi sıfırlanır
    }
}

// Yönetici şifresi doğrulanır ve şifre değiştirilir----------------------------------------------------------------------------------
void sifreDegistir() {
    sifreyiSifirla();                   // Her ihtimale karşı şifre durumu sıfırlanır
    yildizBasmaSayaci = 0;             // Yıldız sayacı da sıfırlanır

    Serial.println("Yönetici şifresini giriniz:");
    int yoneticiSifreIndex = 0;        // Giriş sayacı
    char girilenYoneticiSifresi[4];    // Geçici şifre dizisi
    unsigned long baslangicZamani = millis(); // Zaman aşımı kontrolü için başlangıç zamanı

    // Yönetici şifresi giriş döngüsü
    while (yoneticiSifreIndex < 4) {
        if (millis() - baslangicZamani > SIFRE_ZAMAN_ASIMI) {
            Serial.println("Yönetici şifre girişi zaman aşımına uğradı.");
            geriBildirim(false, "Zaman Aşımı"); // Uyarı verir
            return;
        }

        char tus = tusTakimi.getKey(); // Tuş kontrolü yapılır
        if (tus) {
            if (tus < '0' || tus > '9') { // Sadece rakam kabul edilir
                Serial.println("Geçersiz tuş. Şifre giriş iptal.");
                geriBildirim(false, "Geçersiz Tuş"); // Hatalı tuş uyarısı
                return;
            }

            tone(BUZZER_PIN, 523, 100); // Sesli geri bildirim
            girilenYoneticiSifresi[yoneticiSifreIndex++] = tus; // Tuş dizisine eklenir
            baslangicZamani = millis(); // Her tuşta süre sıfırlanır
            delay(50);
        }
    }

    // Yönetici şifresi doğrulama
    if (strncmp(girilenYoneticiSifresi, yoneticiSifresi, 4) == 0) {
        Serial.println("Yönetici şifresi doğru. Yeni şifreyi giriniz:");
        int yeniSifreIndex = 0;
        baslangicZamani = millis();    // Süre yeniden başlatılır

        // Yeni şifre giriş döngüsü
        while (yeniSifreIndex < 4) {
            if (millis() - baslangicZamani > SIFRE_ZAMAN_ASIMI) {
                Serial.println("Yeni şifre giriş süresi doldu.");
                geriBildirim(false, "Zaman Aşımı"); // Uyarı verir
                return;
            }

            char tus = tusTakimi.getKey();
            if (tus) {
                if (tus < '0' || tus > '9') { // Sadece rakam kabul edilir
                    Serial.println("Geçersiz tuş. Şifre ayarlanamadı.");
                    geriBildirim(false, "Geçersiz Tuş"); // Uyarı verir
                    return;
                }

                tone(BUZZER_PIN, 523, 100); // Sesli geri bildirim
                kayitliSifre[yeniSifreIndex] = tus;   // Yeni şifre dizisine eklenir
                EEPROM.write(yeniSifreIndex, tus);    // EEPROM’a yazılır
                yeniSifreIndex++;
                baslangicZamani = millis();           // Süre sıfırlanır
                delay(50);
            }
        }

        Serial.println("Şifre başarıyla değiştirildi.");
        digitalWrite(YESIL_LED_PIN, HIGH);
        tone(BUZZER_PIN, 1000, 1000);   // Sesli ve görsel başarı bildirimi
        delay(700);
        digitalWrite(YESIL_LED_PIN, LOW);
    } else {
        Serial.println("Yönetici şifresi yanlış. Şifre değiştirme iptal edildi.");
        geriBildirim(false, "Yanlış Yönetici Şifresi"); // Uyarı verir
    }
}

// Geçerli kartların UID'lerini kontrol eder------------------------------------------------------------------------------------------
bool kartDogrula(byte* kartUID) {
    for (auto& kart : gecerliKartlar) {
        if (memcmp(kart, kartUID, 4) == 0) {
            return true; // Kart geçerliyse true döner
        }
    }
    return false; // Kart geçerli değilse false döner
}
// Erişim onay işlemleri---------------------------------------------------------------------------------------------------------
void erisimOnay() {
    Serial.println("Erişim Onaylandı");
    digitalWrite(YESIL_LED_PIN, HIGH);
    tone(BUZZER_PIN, 523, 300);        // Yeşil LED ve sesli geri bildirim
    digitalWrite(ROLE_PIN, HIGH);     // Röleyi açar (kapıyı açar)
    delay(300);
    digitalWrite(YESIL_LED_PIN, LOW);
    digitalWrite(ROLE_PIN, LOW);      // Röleyi kapatır (kapıyı kapatır)
}
// Sesli ve LED'li geri bildirim sağlar---------------------------------------------------------------------------------------------------------
void geriBildirim(bool basarili, const char* mesaj) {
    Serial.println(mesaj);
    digitalWrite(basarili ? YESIL_LED_PIN : KIRMIZI_LED_PIN, HIGH);
    tone(BUZZER_PIN, basarili ? 523 : 392, 700); // Başarı için farklı ton
    delay(600);
    digitalWrite(basarili ? YESIL_LED_PIN : KIRMIZI_LED_PIN, LOW);
}
// Şifre giriş durumunu sıfırlar---------------------------------------------------------------------------------------------------------
void sifreyiSifirla() {
    sifreIndex = 0;
    yildizBasmaSayaci = 0;
}
// Kard id ekrana yazdırır---------------------------------------------------------------------------------------------------------
void ekranaYazdir() {
  Serial.print("ID Numarasi: ");
  for (int sayac = 0; sayac < 4; sayac++) {
    Serial.print(rfid.uid.uidByte[sayac]);
    Serial.print(" ");
  }
  Serial.println("");
}
// Sistemi yeniden başlatır---------------------------------------------------------------------------------------------------------
void sistemiYenidenBaslat() {
    Serial.println("Arduino yeniden başlatılıyor...");
    delay(1000);
    asm volatile("jmp 0"); // Arduino'yu sıfırlar
}
