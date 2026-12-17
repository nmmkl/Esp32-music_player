#include <SPI.h>
#include <SD.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>

// TFT pins
#define TFT_CS   15
#define TFT_RST  4
#define TFT_DC   2

// SD card pin
#define SD_CS    5

// Shared SPI pins
#define SPI_SCK  18
#define SPI_MOSI 23
#define SPI_MISO 19

Adafruit_ST7735 tft(TFT_CS, TFT_DC, TFT_RST);

void printLine(String msg, uint16_t color) {
  Serial.println(msg);
  tft.setTextColor(color);
  tft.println(msg);
}

void setup() {
  Serial.begin(115200);

  // 1. Deselect BOTH SPI devices BEFORE starting SPI or TFT
  pinMode(TFT_CS, OUTPUT);
  pinMode(SD_CS, OUTPUT);
  digitalWrite(TFT_CS, HIGH);
  digitalWrite(SD_CS, HIGH);

  SPI.begin(SPI_SCK, SPI_MISO, SPI_MOSI);

  tft.initR(INITR_BLACKTAB);
  tft.setRotation(1);
  tft.fillScreen(ST77XX_BLACK);
  tft.setTextSize(1);
  tft.setCursor(5, 5);

  printLine("CAPRI DIAGNOSTICS", ST77XX_CYAN);
  printLine("----------------", ST77XX_WHITE);

  printLine("Checking SD card...", ST77XX_YELLOW);

  // 2. Ensure TFT is deselected and use 4MHz speed for stability
  digitalWrite(TFT_CS, HIGH);
  if (!SD.begin(SD_CS, SPI, 4000000)) {
    printLine("SD CARD FAILED!", ST77XX_RED);
    printLine("Check wiring/FAT32", ST77XX_WHITE);
    return;
  }

  printLine("SD CARD DETECTED!", ST77XX_GREEN);

  uint64_t size = SD.cardSize() / (1024 * 1024);

  tft.setTextColor(ST77XX_WHITE);
  tft.print("Capacity: ");
  tft.print(size);
  tft.println(" MB");

  Serial.print("Capacity: ");
  Serial.print(size);
  Serial.println(" MB");

  printLine("Files:", ST77XX_CYAN);

  File root = SD.open("/");
  if (!root || !root.isDirectory()) {
    printLine("Root open failed!", ST77XX_RED);
    return;
  }

  int count = 0;

  while (true) {
    File file = root.openNextFile();
    if (!file) break;

    if (tft.getCursorY() > 110) {
      delay(2000); // Pause so you can read the screen before it clears
      tft.fillScreen(ST77XX_BLACK);
      tft.setCursor(5, 5);
      printLine("MORE FILES:", ST77XX_CYAN);
    }

    tft.setTextColor(ST77XX_WHITE);
    tft.println(file.name());
    Serial.println(file.name());

    file.close();
    count++;
  }

  root.close();

  printLine("----------------", ST77XX_WHITE);
  tft.setTextColor(ST77XX_YELLOW);
  tft.print("TOTAL FILES: ");
  tft.println(count);
  Serial.print("Total files: ");
  Serial.println(count);
}

void loop() {
}
