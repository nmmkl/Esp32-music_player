#include <Arduino.h>
#include <SPI.h>
#include <SD.h>

#define SD_CS   5
#define LED_PIN 2

bool moduleOK = false;

void setup() {
  pinMode(LED_PIN, OUTPUT);
  Serial.begin(115200);
  delay(1000);

  Serial.println("\n==================================");
  Serial.println("   STANDALONE SD MODULE TEST      ");
  Serial.println("==================================");

  // Try 400 kHz first for maximum reliability on jumper wires
  if (!SD.begin(SD_CS, SPI, 400000)) {
    Serial.println("RESULT: FAILED!");
    Serial.println("Check: 1) VCC (VIN vs 3.3V)  2) Wires  3) FAT32");
    moduleOK = false;
    return;
  }

  moduleOK = true;
  Serial.println("RESULT: SUCCESS! SD MODULE WORKING!");

  uint64_t cardSize = SD.cardSize() / (1024 * 1024);
  Serial.printf("Card Size: %llu MB\n", cardSize);
}

void loop() {
  digitalWrite(LED_PIN, HIGH);
  delay(moduleOK ? 1000 : 150);  // Slow = Working | Fast = Failed
  digitalWrite(LED_PIN, LOW);
  delay(moduleOK ? 1000 : 150);
}
