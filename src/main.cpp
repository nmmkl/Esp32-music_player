#include <Arduino.h>
#include <SPI.h>
#include "SdFat.h"

#define SD_CS   5
#define LED_PIN 2

// SdFs automatically supports FAT16, FAT32, AND exFAT!
SdFs sd;
FsFile file;

bool sdWorking = false;

void setup() {
  pinMode(LED_PIN, OUTPUT);
  Serial.begin(115200);
  delay(1000);

  Serial.println("\n==============================");
  Serial.println("   SdFat (exFAT/FAT32) CHECK  ");
  Serial.println("==============================");

  // Use 4 MHz SPI clock for rock-solid stability on jumper wires
  if (!sd.begin(SdSpiConfig(SD_CS, DEDICATED_SPI, SD_SCK_MHZ(4)))) {
    Serial.println("STATUS: FAILED!");
    sd.initErrorPrint(&Serial);
    sdWorking = false;
    return;
  }

  sdWorking = true;
  Serial.println("STATUS: SUCCESS! CARD DETECTED!");

  // Print detected file system (FAT16, FAT32, or exFAT)
  uint8_t fatType = sd.fatType();
  Serial.print("File System: ");
  if (fatType == FAT_TYPE_EXFAT) {
    Serial.println("exFAT");
  } else {
    Serial.printf("FAT%d\n", fatType);
  }

  uint64_t cardSize = (uint64_t)sd.card()->sectorCount() * 512 / (1024 * 1024);
  Serial.printf("Card Size: %llu MB\n", cardSize);

  // List files on the card
  Serial.println("Files on card:");
  sd.ls(&Serial, LS_R);
}

void loop() {
  if (sdWorking) {
    digitalWrite(LED_PIN, HIGH);
    delay(1000);
    digitalWrite(LED_PIN, LOW);
    delay(1000);
  } else {
    digitalWrite(LED_PIN, HIGH);
    delay(150);
    digitalWrite(LED_PIN, LOW);
    delay(150);
  }
}
