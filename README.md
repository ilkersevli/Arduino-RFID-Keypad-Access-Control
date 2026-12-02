# Arduino RFID & Keypad Access Control

An **Arduino** access control sketch combining an **MFRC522 RFID reader** and a **4x3 matrix keypad** with **EEPROM** password persistence, a 4-digit admin-protected PIN change flow, input timeouts, LED/buzzer feedback, relay actuation, and periodic self-reset.

---

## Features

- **RFID Card Authentication:** Reads MIFARE/RFID UIDs via `MFRC522` over SPI and compares them against authorized 4-byte UIDs.
- **Keypad PIN Entry & Change Mode:**
  - Supports 4-digit PIN verification (`0–9` digits) for door/relay access.
  - Pressing `*` three times (`yildizBasmaSayaci == 3`) enters the admin PIN change flow (`yoneticiSifresi`), allowing a new 4-digit PIN to be written to **EEPROM** (addresses `0–3`, with marker byte at address `6`).
- **Timeouts & Auto-Reset:**
  - Enforces a 10-second (`10000 ms`) timeout (`SIFRE_ZAMAN_ASIMI`) on normal PIN entry as well as admin and new PIN entry loops.
  - Automatically triggers a software reset (`asm volatile("jmp 0")`) after 48 hours (`172800000 ms`) of continuous uptime (`YENIDEN_BASLAT_SURESI`).
- **Visual & Audible Feedback:** Drives relay output, green/red LEDs, and piezo buzzer tones alongside `9600` baud Serial Monitor status logs.

---

## Pinout & Hardware

- **RFID (MFRC522):** `SDA/SS` -> `Pin 10`, `RST` -> `Pin 9`, plus hardware SPI (`SCK`, `MOSI`, `MISO`)
- **Keypad (4x3):** Rows -> `A5, A4, A3, A2`; Columns -> `A1, A0, Pin 2`
- **Relay:** `Pin 3` (`ROLE_PIN`)
- **Buzzer:** `Pin 4` (`BUZZER_PIN`)
- **LEDs:** `Pin 6` (`KIRMIZI_LED_PIN`), `Pin 7` (`YESIL_LED_PIN`) (`Pin 5` defined as `MAVI_LED_PIN`)
- **Serial Monitor:** `9600` baud

---

## Setup & Usage

1. Install the **MFRC522** and **Keypad** libraries in the Arduino IDE (`EEPROM`, `SPI`, and `Wire` are built-in AVR libraries).
2. Review and update `gecerliKartlar` (UIDs) and `yoneticiSifresi` in the `.ino` sketch before deploying or publishing.
3. Upload the sketch to the Arduino board and open the **Serial Monitor** at `9600` baud to view status and error messages.
