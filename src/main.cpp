#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include "AudioTools.h"
#include "BluetoothA2DPSink.h"
#include <math.h>
#include <string.h>

// TFT pins
#define TFT_CS 5
#define TFT_DC 16
#define TFT_RST 17

Adafruit_ST7735 tft(TFT_CS, TFT_DC, TFT_RST);

// Bluetooth audio through internal DAC (GPIO 25 = Left, GPIO 26 = Right)
AnalogAudioStream audioOut;
BluetoothA2DPSink a2dp_sink(audioOut);

// Song information
char songTitle[40] = "Waiting for music...";
char artistName[40] = "Connect your phone";

volatile bool metadataChanged = true;
volatile bool isPlaying = false;

// Animation variables
float angle = 0;
float oldAngle = 0;
int radius = 32;
int oldRadius = 32;
int direction = 1;

unsigned long lastFrame = 0;

// Receive song metadata
void metadata_callback(uint8_t id, const uint8_t *text) {
  if (text == nullptr) return;

  if (id == ESP_AVRC_MD_ATTR_TITLE) {
    strncpy(songTitle, (const char*)text, 39);
    songTitle[39] = '\0';
    metadataChanged = true;
  }

  if (id == ESP_AVRC_MD_ATTR_ARTIST) {
    strncpy(artistName, (const char*)text, 39);
    artistName[39] = '\0';
    metadataChanged = true;
  }
}

// Receive playback status
void playback_callback(esp_avrc_playback_stat_t status) {
  isPlaying = (status == ESP_AVRC_PLAYBACK_PLAYING);
  metadataChanged = true;
}

// Draw center music note
void drawNote() {
  tft.fillCircle(58, 65, 6, ST7735_CYAN);
  tft.drawLine(63, 65, 63, 38, ST7735_CYAN);
  tft.drawLine(63, 38, 76, 35, ST7735_CYAN);
  tft.drawLine(76, 35, 76, 59, ST7735_CYAN);
  tft.fillCircle(71, 61, 5, ST7735_CYAN);
}

// Draw or erase the 3 orbiting particles
void drawParticles(float a, uint16_t color) {
  for (int i = 0; i < 3; i++) {
    float rad = (a + i * 120.0) * 3.14159 / 180.0;
    int x = 64 + cos(rad) * 47;
    int y = 65 + sin(rad) * 47;
    tft.fillCircle(x, y, 2, color);
  }
}

// Update song information on screen
void updateInfo() {
  if (!metadataChanged) return;
  metadataChanged = false;

  // Clear bottom text area
  tft.fillRect(0, 114, 128, 46, ST7735_BLACK);

  tft.setTextSize(1);
  
  // Title
  tft.setTextColor(ST7735_WHITE);
  tft.setCursor(3, 116);
  tft.print(songTitle);

  // Artist
  tft.setTextColor(ST7735_CYAN);
  tft.setCursor(3, 130);
  tft.print(artistName);

  // Status
  tft.setTextColor(ST7735_GREEN);
  tft.setCursor(3, 146);
  if (isPlaying) {
    tft.print("PLAYING");
  } else {
    tft.print("PAUSED / READY");
  }
}

void setup() {
  // Initialize SPI (SCK=18, MISO=-1, MOSI=23, CS=5)
  SPI.begin(18, -1, 23, 5);

  tft.initR(INITR_BLACKTAB);
  tft.setRotation(0);
  tft.setTextWrap(false); // Prevents long song titles from overlapping lines
  tft.fillScreen(ST7735_BLACK);

  // Header
  tft.setTextSize(1);
  tft.setTextColor(ST7735_CYAN);
  tft.setCursor(28, 5);
  tft.print("CAPRI PLAYER");

  // Draw static elements once
  tft.drawCircle(64, 65, 27, ST7735_BLUE);
  drawNote();

  // Bluetooth metadata callbacks
  a2dp_sink.set_avrc_metadata_callback(metadata_callback);
  a2dp_sink.set_avrc_rn_playstatus_callback(playback_callback);

  // Start Bluetooth receiver
  a2dp_sink.start("CAPRI");

  updateInfo();
}

void loop() {
  updateInfo();

  if (millis() - lastFrame < 40) return;
  lastFrame = millis();

  // 1. Erase previous frame's moving parts
  tft.drawCircle(64, 65, oldRadius, ST7735_BLACK);
  drawParticles(oldAngle, ST7735_BLACK);

  // 2. Update animation math
  radius += direction;
  if (radius >= 42) direction = -1;
  if (radius <= 31) direction = 1;

  angle += 5.0;
  if (angle >= 360.0) angle -= 360.0;

  // 3. Draw new frame
  tft.drawCircle(64, 65, radius, ST7735_CYAN);
  drawParticles(angle, ST7735_CYAN);

  // Save positions for next erase cycle
  oldRadius = radius;
  oldAngle = angle;
}
