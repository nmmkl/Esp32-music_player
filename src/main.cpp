// ================== OFFLINE SCIENCE ASSISTANT (ESP32) ==================
// Display : 1.8" ST7735 128x160 (SPI)
// Audio   : ESP32 internal DAC (GPIO25) -> PAM8403 -> speaker
// Buttons : UP, DOWN, SELECT, BACK  (to GND, internal pullups)
// Files   : LittleFS (put everything in the /data folder of the repo)
//
// WIRING
//   TFT  VCC->3.3V  GND->GND  LED/BL->3.3V
//   TFT  CS->GPIO5  RESET->GPIO17  A0/DC->GPIO16  SDA/MOSI->GPIO23  SCK->GPIO18
//   BTN  UP->GPIO32  DOWN->GPIO33  SELECT->GPIO27  BACK->GPIO14  (other leg -> GND)
//   AUDIO GPIO25 -> 1uF cap -> PAM8403 L-in (or R-in), GND -> PAM8403 GND
//   PAM8403 VCC -> 5V (VIN pin), speaker on its L-out (+/-)

#include <Arduino.h>
#include <vector>
#include <LittleFS.h>
#include <SPI.h>
#include <Preferences.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include "AudioFileSourceFS.h"
#include "AudioGeneratorMP3.h"
#include "AudioOutputI2S.h"

// ---------- pins ----------
#define TFT_CS   5
#define TFT_DC   16
#define TFT_RST  17
#define PIN_UP   32
#define PIN_DOWN 33
#define PIN_OK   27
#define PIN_BACK 14

// ---------- display ----------
#define W 128
#define H 160
#define RGB(r,g,b) ((uint16_t)((((r)&0xF8)<<8)|(((g)&0xFC)<<3)|((b)>>3)))
const uint16_t C_BG   = RGB(10, 14, 30);
const uint16_t C_HEAD = RGB(30, 60, 140);
const uint16_t C_HL   = RGB(255, 200, 40);
const uint16_t C_TXT  = RGB(235, 235, 245);
const uint16_t C_DIM  = RGB(120, 130, 160);
const uint16_t C_OK   = RGB(60, 200, 120);
const uint16_t C_RED  = RGB(230, 60, 60);

Adafruit_ST7735 tft(TFT_CS, TFT_DC, TFT_RST);
GFXcanvas16 *cv;           // everything is drawn here, then sent in one go (no flicker)

void push() { tft.drawRGBBitmap(0, 0, cv->getBuffer(), W, H); }

void ctext(const String &s, int y, int size, uint16_t col) {
  cv->setTextSize(size);
  cv->setTextColor(col);
  int w = s.length() * 6 * size;
  cv->setCursor((W - w) / 2, y);
  cv->print(s);
}

// ---------- buttons ----------
enum { UP, DN, SEL, BK };
const uint8_t PINS[4] = {PIN_UP, PIN_DOWN, PIN_OK, PIN_BACK};
struct Btn {
  bool st = false, ev = false, rel = false;
  uint32_t t = 0, lastRep = 0, lastChange = 0, hold = 0;
};
Btn b[4];
bool repeatOK = false;   // lets SELECT auto-repeat (Tetris move right)

void scan() {
  uint32_t n = millis();
  for (int i = 0; i < 4; i++) {
    bool r = !digitalRead(PINS[i]);
    if (r != b[i].st && n - b[i].lastChange > 30) {
      b[i].lastChange = n;
      b[i].st = r;
      if (r) { b[i].ev = true; b[i].t = n; b[i].lastRep = n; }
      else   { b[i].rel = true; b[i].hold = n - b[i].t; }
    } else if (r && (i == UP || i == DN || (i == SEL && repeatOK)) && n - b[i].t > 350 && n - b[i].lastRep > 110) {
      b[i].ev = true;               // auto-repeat when UP/DOWN is held
      b[i].lastRep = n;
    }
  }
}
bool pressed(int i)  { bool r = b[i].ev;  b[i].ev = false;  return r; }
bool released(int i) { bool r = b[i].rel; b[i].rel = false; return r; }
void clearEvents()   { for (auto &x : b) { x.ev = false; x.rel = false; } }
void waitFrame(uint32_t start, uint32_t ms = 33) { while (millis() - start < ms) { scan(); delay(1); } }

// ---------- audio ----------
AudioGeneratorMP3 *mp3 = nullptr;
AudioFileSourceFS *src = nullptr;
AudioOutputI2S *aout = nullptr;
std::vector<String> aq;   // queue of mp3 files to play one after another

void audioStop() {
  aq.clear();
  if (mp3 && mp3->isRunning()) mp3->stop();
  if (src) { delete src; src = nullptr; }
}
void audioStart(const String &p) {
  if (!LittleFS.exists(p)) return;
  src = new AudioFileSourceFS(LittleFS, p.c_str());
  mp3->begin(src, aout);
}
void audioPlay(const String &p) { audioStop(); audioStart(p); }
void audioTick() {
  if (mp3->isRunning()) {
    if (!mp3->loop()) { mp3->stop(); if (src) { delete src; src = nullptr; } }
  } else if (!aq.empty()) {
    String p = aq.front();
    aq.erase(aq.begin());
    audioStart(p);
  }
}

// ---------- generic menu ----------
int runMenu(const char *title, const char *const *items, int n, int rowH, bool voice) {
  int sel = 0, top = 0;
  int vis = (H - 24 - 14) / rowH;
  bool redraw = true;
  clearEvents();
  if (voice) audioPlay("/select1.mp3");
  while (true) {
    scan();
    audioTick();
    if (pressed(UP)) { sel = (sel + n - 1) % n; redraw = true; if (voice) audioPlay("/select" + String(sel + 1) + ".mp3"); }
    if (pressed(DN)) { sel = (sel + 1) % n;     redraw = true; if (voice) audioPlay("/select" + String(sel + 1) + ".mp3"); }
    if (pressed(SEL)) return sel;
    if (pressed(BK)) return -1;
    if (sel < top) top = sel;
    if (sel >= top + vis) top = sel - vis + 1;
    if (redraw) {
      cv->fillScreen(C_BG);
      cv->fillRect(0, 0, W, 20, C_HEAD);
      ctext(title, 6, 1, C_TXT);
      for (int i = 0; i < vis && top + i < n; i++) {
        int y = 24 + i * rowH;
        bool s = (top + i == sel);
        if (s) cv->fillRoundRect(3, y, W - 6, rowH - 3, 5, C_HL);
        else   cv->drawRoundRect(3, y, W - 6, rowH - 3, 5, C_DIM);
        int ts = rowH >= 26 ? 2 : 1;
        cv->setTextSize(ts);
        cv->setTextColor(s ? C_BG : C_TXT);
        cv->setCursor(12, y + (rowH - 3 - 8 * ts) / 2);
        cv->print(items[top + i]);
      }
      if (n > vis) {   // scrollbar
        int bh = (H - 38) * vis / n;
        int by = 24 + (H - 38 - bh) * top / (n - vis);
        cv->fillRect(W - 2, by, 2, bh, C_DIM);
      }
      cv->setTextSize(1);
      cv->setTextColor(C_DIM);
      ctext("UP/DN move  OK select", H - 10, 1, C_DIM);
      push();
      redraw = false;
    }
    delay(5);
  }
}

// ---------- text viewer (Introduction + Study) ----------
String readTxt(const String &path) {
  File f = LittleFS.open(path, "r");
  if (!f) return "File not found:\n" + path;
  String s;
  while (f.available() && s.length() < 8000) s += (char)f.read();
  f.close();
  return s;
}

void wrapText(const String &s, std::vector<String> &lines) {
  const int MAXC = 20;   // characters per line
  lines.clear();
  String line, word;
  auto flushWord = [&]() {
    if (word.length() == 0) return;
    if (line.length() + (line.length() ? 1 : 0) + word.length() <= MAXC) {
      if (line.length()) line += ' ';
      line += word;
    } else {
      if (line.length()) lines.push_back(line);
      line = word;
    }
    while (line.length() > MAXC) { lines.push_back(line.substring(0, MAXC)); line = line.substring(MAXC); }
    word = "";
  };
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c == '\n') { flushWord(); lines.push_back(line); line = ""; }
    else if (c == ' ') flushWord();
    else if (c != '\r') word += c;
  }
  flushWord();
  if (line.length()) lines.push_back(line);
}

void viewText(const String &title, const String &base) {
  std::vector<String> lines;
  wrapText(readTxt("/" + base + ".txt"), lines);
  audioPlay("/" + base + ".mp3");
  const int VIS = 13, PITCH = 9;
  int top = 0;
  bool redraw = true;
  clearEvents();
  while (true) {
    scan();
    audioTick();
    int maxTop = max(0, (int)lines.size() - VIS);
    if (pressed(UP) && top > 0) { top--; redraw = true; }
    if (pressed(DN) && top < maxTop) { top++; redraw = true; }
    if (pressed(SEL)) audioPlay("/" + base + ".mp3");   // replay
    if (pressed(BK)) { audioStop(); return; }
    if (redraw) {
      cv->fillScreen(C_BG);
      cv->fillRect(0, 0, W, 20, C_HEAD);
      ctext(title, 6, 1, C_TXT);
      cv->setTextSize(1);
      cv->setTextColor(C_TXT);
      for (int i = 0; i < VIS && top + i < (int)lines.size(); i++) {
        cv->setCursor(3, 25 + i * PITCH);
        cv->print(lines[top + i]);
      }
      if (maxTop > 0) {
        int bh = 120 * VIS / lines.size();
        int by = 24 + (120 - bh) * top / maxTop;
        cv->fillRect(W - 3, by, 2, bh, C_HL);
      }
      ctext("OK:replay BACK:exit", H - 10, 1, C_DIM);
      push();
      redraw = false;
    }
    delay(5);
  }
}

#include "calc.h"
#include "tetris.h"
#include "flappy.h"

// ======================= SCREENS =======================
const int NSUBJ = 9;
const char *SUBJ_NAME[NSUBJ] = {"Physics", "Chemistry", "Biology", "Maths", "Computer", "History", "Geography", "Economics", "Civics"};
const char *SUBJ_FILE[NSUBJ] = {"phy", "chem", "bio", "maths", "comp", "his", "geo", "eco", "civics"};

void screenStudy() {
  while (true) {
    int s = runMenu("STUDY", SUBJ_NAME, NSUBJ, 17, false);
    if (s < 0) return;
    viewText(SUBJ_NAME[s], SUBJ_FILE[s]);
  }
}

void screenGames() {
  const char *g[2] = {"Flappy", "Tetris"};
  while (true) {
    int s = runMenu("FUN", g, 2, 30, false);
    if (s < 0) return;
    if (s == 0) gameFlappy();
    if (s == 1) gameTetris();
  }
}

void setup() {
  Serial.begin(115200);
  for (int i = 0; i < 4; i++) pinMode(PINS[i], INPUT_PULLUP);

  tft.initR(INITR_BLACKTAB);    // if the picture is shifted/wrong colours try INITR_GREENTAB or INITR_REDTAB
  tft.setRotation(0);
  cv = new GFXcanvas16(W, H);

  aout = new AudioOutputI2S(0, AudioOutputI2S::INTERNAL_DAC);
  aout->SetOutputModeMono(true);
  aout->SetGain(0.6);           // volume 0.0 - 4.0
  mp3 = new AudioGeneratorMP3();

  randomSeed(esp_random());

  cv->fillScreen(C_BG);
  ctext("SCIENCE", 50, 2, C_HL);
  ctext("ASSISTANT", 72, 2, C_HL);
  ctext("offline & smart", 100, 1, C_DIM);
  push();

  if (!LittleFS.begin(false)) {
    cv->fillScreen(C_BG);
    ctext("FILE SYSTEM ERROR", 60, 1, C_RED);
    ctext("flash littlefs.bin", 76, 1, C_TXT);
    push();
    while (true) delay(1000);
  }
  delay(1200);
}

void loop() {
  const char *mm[4] = {"Intro", "Calc", "Study", "Fun"};
  int s = runMenu("SCIENCE ASSISTANT", mm, 4, 30, true);
  audioStop();
  switch (s) {
    case 0: viewText("INTRODUCTION", "intro"); break;
    case 1: screenCalc(); break;
    case 2: screenStudy(); break;
    case 3: screenGames(); break;
  }
}
