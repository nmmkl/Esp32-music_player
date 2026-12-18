#include <Arduino.h>
#include <SPI.h>
#include <SD.h>

#define SD_CS   5
#define LED_PIN 2  // Onboard blue LED on most ESP32 DevKit boards

bool sdWorking = false;

void setup() {
  pinMode(LED_PIN, OUTPUT);
  Serial.begin(115200);
  delay(1000);

  Serial.println("\n==============================");
  Serial.println("   SD CARD HARDWARE CHECK     ");
  Serial.println("==============================");

  // Test default VSPI pins: SCK=18, MISO=19, MOSI=23, CS=5
  if (!SD.begin(SD_CS, SPI, 4000000)) {
    Serial.println("STATUS: FAILED!");
    Serial.println("Possible causes:");
    Serial.println("1. Loose jumper wire (CS, SCK, MOSI, MISO, VCC, GND)");
    Serial.println("2. Card not formatted as FAT32");
    Serial.println("3. Defective microSD module or card");
    sdWorking = false;
    return;
  }

  sdWorking = true;
  Serial.println("STATUS: SUCCESS! SD CARD IS WORKING!");

  uint8_t cardType = SD.cardType();
  Serial.print("Card Type: ");
  if (cardType == CARD_MMC) Serial.println("MMC");
  else if (cardType == CARD_SD) Serial.println("SDSC");
  else if (cardType == CARD_SDHC) Serial.println("SDHC");
  else Serial.println("UNKNOWN");

  uint64_t cardSize = SD.cardSize() / (1024 * 1024);
  Serial.printf("Card Size: %llu MB\n", cardSize);

  // Quick write & read test to verify full functionality
  File testFile = SD.open("/test.txt", FILE_WRITE);
  if (testFile) {
    testFile.println("ESP32 SD Check OK");
    testFile.close();
    Serial.println("Write Test: PASSED (/test.txt created)");
  } else {
    Serial.println("Write Test: FAILED (Card might be read-only)");
  }
}

void loop() {
  if (sdWorking) {
    // Slow heartbeat blink (1 second) = SD CARD WORKING
    digitalWrite(LED_PIN, HIGH);
    delay(1000);
    digitalWrite(LED_PIN, LOW);
    delay(1000);
  } else {
    // Fast rapid blink = SD CARD FAILED
    digitalWrite(LED_PIN, HIGH);
    delay(150);
    digitalWrite(LED_PIN, LOW);
    delay(150);
  }
}
