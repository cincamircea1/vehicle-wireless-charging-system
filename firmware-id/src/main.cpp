/**
 * firmware-id — ESP32 Board Identifier
 *
 * Flasheaza pe fiecare NodeMCU-32S si afiseaza in Serial Monitor:
 *   - ID-ul unic al placutei (MAC address + Chip ID)
 *   - Informatii despre platforma
 *
 * MAC-ul este cel care va fi folosit ulterior pentru adresarea
 * in retea prin ESP-NOW.
 */

#include <Arduino.h>
#include <esp_wifi.h>

// ────────────────────────────────────────────────────────────────────────────
//  Helper: printeaza un MAC address in format hex
// ────────────────────────────────────────────────────────────────────────────
static void printMACBytes(const uint8_t* mac) {
    for (int i = 0; i < 6; i++) {
        if (mac[i] < 0x10) Serial.print('0');
        Serial.print(mac[i], HEX);
        if (i < 5) Serial.print(':');
    }
}

// ────────────────────────────────────────────────────────────────────────────
//  Helper: afiseaza toate ID-urile disponibile
// ────────────────────────────────────────────────────────────────────────────
static void printDeviceInfo() {
    uint64_t chipId = ESP.getEfuseMac();          // MAC unic din eFuse (48-bit)
    uint32_t chipId32_lo = (uint32_t)(chipId & 0xFFFFFFFF);
    uint32_t chipId32_hi = (uint32_t)(chipId >> 32);

    // Citim MAC-urile o singura data
    uint8_t macSTA[6];
    uint8_t macAP[6];
    esp_read_mac(macSTA, ESP_MAC_WIFI_STA);
    esp_read_mac(macAP, ESP_MAC_WIFI_SOFTAP);

    Serial.println();
    Serial.println(F("╔══════════════════════════════════════════════════════╗"));
    Serial.println(F("║          ESP32 BOARD IDENTIFIER — firmware-id       ║"));
    Serial.println(F("╠══════════════════════════════════════════════════════╣"));

    // ── ESP32 Chip ID (unic per cip) ──────────────────────────────────────
    Serial.printf ("║  Chip ID    : %08X%08X          ║\n", chipId32_hi, chipId32_lo);
    Serial.printf ("║  Chip Model : %-39s ║\n", ESP.getChipModel());
    Serial.printf ("║  Chip Rev   : %d                                      ║\n",
                   ESP.getChipRevision());
    Serial.printf ("║  CPU Freq   : %u MHz                                ║\n",
                   ESP.getCpuFreqMHz());
    Serial.printf ("║  Flash Size : %u MB                                  ║\n",
                   ESP.getFlashChipSize() / (1024 * 1024));
    Serial.printf ("║  Free Heap  : %u bytes                          ║\n",
                   ESP.getFreeHeap());
    Serial.println(F("╠══════════════════════════════════════════════════════╣"));

    // ── MAC addresses ─────────────────────────────────────────────────────
    Serial.print(F("║  MAC (STA)  : "));
    printMACBytes(macSTA);
    Serial.println(F("       ║"));

    Serial.print(F("║  MAC (AP)   : "));
    printMACBytes(macAP);
    Serial.println(F("       ║"));

    Serial.println(F("╚══════════════════════════════════════════════════════╝"));
    Serial.println();

    // ── ID-ul recomandat pentru ESP-NOW (ultimii 2 octeți MAC STA) ───────
    Serial.println(F("┌──────────────────────────────────────────────────────┐"));
    Serial.println(F("│  ESP-NOW Peer ID (ultimii 2 octeți MAC STA):         │"));
    Serial.printf ("│  > 0x%02X%02X                                          │\n",
                   macSTA[4], macSTA[5]);
    Serial.println(F("│  Folosește acest ID pentru a adresa dispozitivul     │"));
    Serial.println(F("│  în rețeaua ESP-NOW.                                 │"));
    Serial.println(F("└──────────────────────────────────────────────────────┘"));
    Serial.println();
}

// ────────────────────────────────────────────────────────────────────────────
//  Setup & Loop
// ────────────────────────────────────────────────────────────────────────────

void setup() {
    Serial.begin(115200);
    delay(300);   // așteaptă stabilizarea bridge-ului USB-serial

    printDeviceInfo();

    Serial.println(F("[INFO]  Placuta este pregatita pentru ESP-NOW."));
    Serial.println(F("[INFO]  Noteaza ID-ul de mai sus si foloseste-l"));
    Serial.println(F("        in firmware-ul de comunicare ESP-NOW."));
    Serial.println();
    Serial.println(F("━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"));
    Serial.println();
}

void loop() {
    // Placeholder — aici se va adauga logica ESP-NOW
    delay(5000);
    Serial.println(F("[HEARTBEAT] firmware-id activ..."));
}
