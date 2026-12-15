#include <Arduino.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <math.h>
#include "BluetoothA2DPSink.h"

#define TFT_CS 5
#define TFT_DC 16
#define TFT_RST 17

Adafruit_ST7735 tft(TFT_CS, TFT_DC, TFT_RST);
BluetoothA2DPSink a2dp_sink;

float angle1 = 0;
float angle2 = 180;
float pulse = 0;
int direction = 1;
unsigned long lastFrame = 0;
const float PI2 = 6.28318;

void drawNote() {
  tft.fillCircle(58, 65, 6, ST7735_CYAN);
  tft.drawLine(63, 65, 63, 38, ST7735_CYAN);
  tft.drawLine(63, 38, 76, 35, ST7735_CYAN);
  tft.drawLine(76, 35, 76, 59, ST7735_CYAN);
  tft.fillCircle(71, 61, 5, ST7735_CYAN);
}

void drawOrbit(float angle, int distance, uint16_t color) {
  float rad = angle * PI2 / 360.0;
  int x = 64 + cos(rad) * distance;
  int y = 65 + sin(rad) * distance;
  tft.fillCircle(x, y, 3, color);
}

void setup() {
  // Enable ESP32 built-in DAC for Bluetooth audio (GPIO 25 = Left, GPIO 26 = Right)
  i2s_pin_config_t my_pin_config = {
      .bck_io_num = I2S_PIN_NO_CHANGE,
      .ws_io_num = I2S_PIN_NO_CHANGE,
      .data_out_num = I2S_PIN_NO_CHANGE,
      .data_in_num = I2S_PIN_NO_CHANGE
  };
  a2dp_sink.set_pin_config(my_pin_config);
  a2dp_sink.start("CAPRI MUSIC");

  // Start ST7735 TFT Display
  SPI.begin(18, -1, 23, 5);
  tft.initR(INITR_BLACKTAB);
  tft.setRotation(0);
  tft.fillScreen(ST7735_BLACK);

  tft.setTextSize(1);
  tft.setTextColor(ST7735_WHITE);
  tft.setCursor(25, 125);
  tft.print("NOW PLAYING");

  tft.setTextColor(ST7735_CYAN);
  tft.setCursor(37, 140);
  tft.print("CAPRI MUSIC");
}

void loop() {
  if (millis() - lastFrame < 40) return;
  lastFrame = millis();

  tft.fillRect(0, 15, 128, 100, ST7735_BLACK);

  pulse += direction * 0.8;
  if (pulse >= 5) direction = -1;
  if (pulse <= 0) direction = 1;

  angle1 += 5;
  angle2 -= 3;
  if (angle1 >= 360) angle1 -= 360;
  if (angle2 < 0) angle2 += 360;

  tft.drawCircle(64, 65, 39 + pulse, ST7735_CYAN);
  tft.drawCircle(64, 65, 29 + pulse * 0.5, ST7735_BLUE);

  drawOrbit(angle1, 45 + pulse, ST7735_CYAN);
  drawOrbit(angle1 + 120, 45 + pulse, ST7735_CYAN);
  drawOrbit(angle1 + 240, 45 + pulse, ST7735_CYAN);

  drawOrbit(angle2, 34, ST7735_BLUE);
  drawOrbit(angle2 + 180, 34, ST7735_BLUE);

  drawNote();
}


