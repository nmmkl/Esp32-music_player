#include <Arduino.h>
#include <SPI.h>

#define SD_CS   5
#define SD_SCK  18
#define SD_MISO 19
#define SD_MOSI 23
#define LED_PIN 2

void setup() {
  pinMode(LED_PIN, OUTPUT);
  Serial.begin(115200);
  delay(1000);

  Serial.println("\n=========================================");
  Serial.println("   MICROSD MODULE ELECTRICAL DIAGNOSTIC  ");
  Serial.println("=========================================");

  // 1. Check MISO resting state (tests if module level-shifter is powered & alive)
  pinMode(SD_MISO, INPUT_PULLDOWN);
  delay(50);
  int misoPullDown = digitalRead(SD_MISO);

  pinMode(SD_MISO, INPUT_PULLUP);
  delay(50);
  int misoPullUp = digitalRead(SD_MISO);

  Serial.printf("1. MISO Line State -> With PullDown: %d | With PullUp: %d\n", misoPullDown, misoPullUp);

  if (misoPullDown == 1 && misoPullUp == 1) {
    Serial.println("   [OK] Module level-shifter is powered and actively driving MISO HIGH!");
  } else if (misoPullDown == 0 && misoPullUp == 1) {
    Serial.println("   [WARNING] MISO is floating! Check VCC/GND power or MISO wire.");
  } else {
    Serial.println("   [FAULT] MISO is shorted to GND! Check for solder bridges.");
  }

  // 2. Test SPI Clock & Data pulse without a card
  pinMode(SD_CS, OUTPUT);
  digitalWrite(SD_CS, LOW);
  SPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);
  SPI.beginTransaction(SPISettings(4000000, MSBFIRST, SPI_MODE0));

  uint8_t response = SPI.transfer(0xFF);
  SPI.endTransaction();
  digitalWrite(SD_CS, HIGH);

  Serial.printf("2. Empty Slot SPI Response: 0x%02X\n", response);
  if (response == 0xFF) {
    Serial.println("   [OK] Bus idle state is 0xFF (Normal for an empty SD slot).");
  } else if (response == 0x00) {
    Serial.println("   [FAULT] Bus stuck at 0x00 (Short circuit or dead level-shifter).");
  } else {
    Serial.println("   [WARNING] Noisy response—check loose jumper wires.");
  }

  Serial.println("=========================================");
}

void loop() {
  digitalWrite(LED_PIN, HIGH);
  delay(500);
  digitalWrite(LED_PIN, LOW);
  delay(500);
}
