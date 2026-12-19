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

// ---------- calculator ----------
// UP: cycle digit 0-9 | SELECT tap: lock digit | DOWN: cycle + - * /
// SELECT hold (1s): calculate + speak | BACK: clear (exit if already clear)
String fmtNum(double v) {
  char buf[24];
  if (v == floor(v)) { snprintf(buf, sizeof buf, "%lld", (long long)v); return String(buf); }
  String s = String(v, 2);
  while (s.endsWith("0")) s.remove(s.length() - 1);
  if (s.endsWith(".")) s.remove(s.length() - 1);
  return s;
}

void screenCalc() {
  const char OPS[4] = {'+', '-', '*', '/'};
  const char *OPSND[4] = {"/Plus.mp3", "/Minus.mp3", "/Times.mp3", "/Divide-by.mp3"};
  String n1 = "", n2 = "", resultStr = "";
  int pend = -1, phase = 0, opIdx = 0;
  bool done = false, redraw = true, longFired = false;
  audioStop();
  clearEvents();

  auto lockDigit = [&](String &n) {
    if (pend < 0) return;
    if (n.length() < 8) { if (n == "0") n = ""; n += String(pend); }
    pend = -1;
  };
  auto reset = [&]() { n1 = ""; n2 = ""; pend = -1; phase = 0; opIdx = 0; resultStr = ""; done = false; };
  auto speakNumber = [&](String n) { for (size_t i = 0; i < n.length(); i++) aq.push_back("/" + String(n[i]) + ".mp3"); };

  auto calculate = [&]() {
    lockDigit(phase == 0 ? n1 : n2);
    if (phase == 0 || n1 == "" || n2 == "") return;      // need number, operator, number
    double a = n1.toDouble(), c = n2.toDouble(), r = 0;
    bool ok = true;
    switch (OPS[opIdx]) {
      case '+': r = a + c; break;
      case '-': r = a - c; break;
      case '*': r = a * c; break;
      case '/': if (c == 0) ok = false; else r = a / c; break;
    }
    done = true;
    audioStop();
    if (!ok) { resultStr = "Div by 0"; return; }
    if (fabs(r) >= 1e12) { resultStr = "Too big"; return; }
    resultStr = fmtNum(r);
    // whole equation is queued so every clip plays one after another
    speakNumber(n1);
    aq.push_back(OPSND[opIdx]);
    speakNumber(n2);
    aq.push_back("/Will-be.mp3");
    if (r < 0) { aq.push_back("/Minus.mp3"); r = -r; }
    char buf[24];
    snprintf(buf, sizeof buf, "%llu", (unsigned long long)r);   // decimals are shown, whole part is spoken
    speakNumber(String(buf));
  };

  while (true) {
    scan();
    audioTick();

    if (b[SEL].st && !longFired && !done && millis() - b[SEL].t >= 1000) {   // long press
      longFired = true;
      calculate();
      redraw = true;
    }
    if (released(SEL)) {
      if (longFired) longFired = false;
      else {
        if (done) reset();
        else lockDigit(phase == 0 ? n1 : n2);
        redraw = true;
      }
    }
    if (pressed(UP)) {
      if (done) reset();
      pend = (pend + 1) % 10;
      audioPlay("/" + String(pend) + ".mp3");
      redraw = true;
    }
    if (pressed(DN)) {
      if (done) reset();
      if (phase == 0) {
        lockDigit(n1);
        if (n1 != "") { phase = 1; opIdx = 0; audioPlay(OPSND[opIdx]); }
      } else if (n2 == "" && pend < 0) {
        opIdx = (opIdx + 1) % 4;
        audioPlay(OPSND[opIdx]);
      }
      redraw = true;
    }
    if (pressed(BK)) {
      audioStop();
      if (done || n1 != "" || n2 != "" || pend >= 0 || phase > 0) { reset(); redraw = true; }
      else return;
    }

    if (redraw) {
      cv->fillScreen(C_BG);
      cv->fillRect(0, 0, W, 20, C_HEAD);
      ctext("CALCULATOR", 6, 1, C_TXT);
      auto drawNum = [&](int y, const String &n, bool active) {
        cv->setTextSize(2);
        cv->setTextColor(C_TXT);
        cv->setCursor(6, y);
        cv->print(n);
        if (active) {
          cv->setTextColor(C_HL);
          if (pend >= 0) cv->print(String(pend)); else cv->print("_");
        }
      };
      drawNum(26, n1, !done && phase == 0);
      if (phase >= 1) {
        bool picking = !done && n2 == "" && pend < 0;
        cv->setTextSize(2);
        cv->setTextColor(picking ? C_HL : C_OK);
        cv->setCursor(6, 48);
        cv->print(String(OPS[opIdx]));
        drawNum(70, n2, !done && phase == 1 && !picking);
      }
      cv->drawFastHLine(4, 94, W - 8, C_DIM);
      if (done) {
        String rs = "= " + resultStr;
        int ts = rs.length() * 12 <= 120 ? 2 : 1;
        cv->setTextSize(ts);
        cv->setTextColor(C_OK);
        cv->setCursor(6, 102);
        cv->print(rs);
      }
      cv->setTextSize(1);
      cv->setTextColor(C_DIM);
      cv->setCursor(4, 126); cv->print("UP digit  OK add");
      cv->setCursor(4, 136); cv->print("DN op  hold OK: =");
      cv->setCursor(4, 146); cv->print("BACK clear/exit");
      push();
      redraw = false;
    }
    delay(5);
  }
}

// ---------- game over screen ----------
bool gameOverScreen(const char *key, int score) {
  Preferences p;
  p.begin("sci", false);
  uint32_t hs = p.getUInt(key, 0);
  bool nb = (uint32_t)score > hs;
  if (nb) { p.putUInt(key, score); hs = score; }
  p.end();
  cv->fillRoundRect(8, 50, 112, 62, 6, C_BG);
  cv->drawRoundRect(8, 50, 112, 62, 6, C_HL);
  ctext("GAME OVER", 55, 2, C_RED);
  ctext("Score " + String(score), 75, 1, C_TXT);
  ctext(nb ? String("NEW BEST!") : "Best " + String(hs), 87, 1, nb ? C_OK : C_DIM);
  ctext("OK=again BACK=exit", 99, 1, C_DIM);
  push();
  clearEvents();
  while (true) {
    scan();
    if (pressed(SEL)) return true;
    if (pressed(BK)) return false;
    delay(5);
  }
}

// ======================= TETRIS =======================
// UP = rotate, DOWN = soft drop, SELECT = move right, BACK tap = move left, BACK hold = quit
static const int8_t TSH[7][4][2] = {
  {{0,1},{1,1},{2,1},{3,1}},   // I
  {{1,1},{2,1},{1,2},{2,2}},   // O
  {{0,1},{1,1},{2,1},{1,2}},   // T
  {{1,1},{2,1},{0,2},{1,2}},   // S
  {{0,1},{1,1},{1,2},{2,2}},   // Z
  {{0,1},{0,2},{1,2},{2,2}},   // J
  {{2,1},{0,2},{1,2},{2,2}}    // L
};
const uint16_t TCOL[7] = {RGB(0,230,230), RGB(240,230,0), RGB(190,60,230), RGB(60,220,60),
                          RGB(240,50,50), RGB(60,80,250), RGB(250,150,20)};
static uint8_t tb[20][10];
static int8_t pc[4][2];
static int ptype, ntype, px, py;

bool tCollide(int8_t c[4][2], int x, int y) {
  for (int i = 0; i < 4; i++) {
    int xx = x + c[i][0], yy = y + c[i][1];
    if (xx < 0 || xx >= 10 || yy >= 20) return true;
    if (yy >= 0 && tb[yy][xx]) return true;
  }
  return false;
}
void tSpawn() {
  ptype = ntype;
  ntype = random(7);
  memcpy(pc, TSH[ptype], 8);
  px = 3; py = -1;
}
void tRotate() {
  int8_t r[4][2];
  for (int i = 0; i < 4; i++) { r[i][0] = 3 - pc[i][1]; r[i][1] = pc[i][0]; }
  const int kicks[5] = {0, -1, 1, -2, 2};
  for (int k = 0; k < 5; k++) {
    if (!tCollide(r, px + kicks[k], py)) { memcpy(pc, r, 8); px += kicks[k]; return; }
  }
}
int tLockAndClear() {
  for (int i = 0; i < 4; i++) {
    int x = px + pc[i][0], y = py + pc[i][1];
    if (y >= 0) tb[y][x] = ptype + 1;
  }
  int cleared = 0;
  for (int y = 19; y >= 0; y--) {
    bool full = true;
    for (int x = 0; x < 10; x++) if (!tb[y][x]) { full = false; break; }
    if (full) {
      for (int yy = y; yy > 0; yy--) memcpy(tb[yy], tb[yy - 1], 10);
      memset(tb[0], 0, 10);
      cleared++;
      y++;
    }
  }
  return cleared;
}

void tetrisRun() {
  audioStop();
  const int BX = 3, BY = 17, CS = 7;
  while (true) {
    memset(tb, 0, sizeof(tb));
    int score = 0, lines = 0, level = 1;
    ntype = random(7);
    tSpawn();
    uint32_t lastDrop = millis();
    bool over = false;
    clearEvents();
    while (!over) {
      uint32_t fs = millis();
      scan();
      if (b[BK].st && millis() - b[BK].t >= 600) return;                         // hold BACK = quit
      if (released(BK) && b[BK].hold < 600 && !tCollide(pc, px - 1, py)) px--;   // BACK tap = left
      if (pressed(SEL) && !tCollide(pc, px + 1, py)) px++;                        // SELECT = right
      if (pressed(UP)) tRotate();                                                // UP = rotate
      uint32_t interval = max(90, 650 - (level - 1) * 55);
      if (b[DN].st) interval = 45;                                               // DOWN = soft drop
      if (millis() - lastDrop >= interval) {
        lastDrop = millis();
        if (!tCollide(pc, px, py + 1)) py++;
        else {
          int n = tLockAndClear();
          static const int pts[5] = {0, 100, 300, 500, 800};
          score += pts[n] * level;
          lines += n;
          level = lines / 10 + 1;
          tSpawn();
          if (tCollide(pc, px, py)) over = true;
        }
      }
      // draw
      cv->fillScreen(C_BG);
      ctext("TETRIS", 4, 1, C_HL);
      cv->drawRect(BX - 1, BY - 1, 10 * CS + 2, 20 * CS + 2, C_DIM);
      for (int y = 0; y < 20; y++)
        for (int x = 0; x < 10; x++)
          if (tb[y][x]) cv->fillRect(BX + x * CS, BY + y * CS, CS - 1, CS - 1, TCOL[tb[y][x] - 1]);
      for (int i = 0; i < 4; i++) {
        int x = px + pc[i][0], y = py + pc[i][1];
        if (y >= 0) cv->fillRect(BX + x * CS, BY + y * CS, CS - 1, CS - 1, TCOL[ptype]);
      }
      cv->setTextSize(1);
      cv->setTextColor(C_DIM);  cv->setCursor(80, 20);  cv->print("SCORE");
      cv->setTextColor(C_TXT);  cv->setCursor(80, 30);  cv->print(score);
      cv->setTextColor(C_DIM);  cv->setCursor(80, 46);  cv->print("LEVEL");
      cv->setTextColor(C_TXT);  cv->setCursor(80, 56);  cv->print(level);
      cv->setTextColor(C_DIM);  cv->setCursor(80, 72);  cv->print("NEXT");
      for (int i = 0; i < 4; i++)
        cv->fillRect(86 + TSH[ntype][i][0] * 6, 84 + TSH[ntype][i][1] * 6, 5, 5, TCOL[ntype]);
      cv->setTextColor(C_DIM);
      cv->setCursor(80, 106); cv->print("UP:rot");
      cv->setCursor(80, 115); cv->print("DN:drop");
      cv->setCursor(80, 124); cv->print("OK:right");
      cv->setCursor(80, 133); cv->print("BK:left");
      cv->setCursor(80, 142); cv->print("BK hold");
      cv->setCursor(80, 151); cv->print("=quit");
      push();
      waitFrame(fs);
    }
    if (!gameOverScreen("tetris", score)) return;
  }
}

void gameTetris() {
  repeatOK = true;      // holding SELECT keeps moving right
  tetrisRun();
  repeatOK = false;
}

// ======================= FLAPPY BIRD =======================
// UP or SELECT = flap, BACK = quit (SELECT restarts after game over)
void gameFlappy() {
  audioStop();
  const int BX = 28, BW = 11, BH = 8, PW = 22, GAP = 52, GROUND = 148, SP = 64;
  while (true) {
    float by = 70, vy = 0;
    int pxs[3], gy[3];
    bool sc[3];
    for (int i = 0; i < 3; i++) {
      pxs[i] = 140 + i * SP;
      gy[i] = random(20, GROUND - 20 - GAP + 1);
      sc[i] = false;
    }
    int score = 0, frame = 0;
    bool started = false, over = false;
    clearEvents();
    while (!over) {
      uint32_t fs = millis();
      scan();
      frame++;
      if (pressed(BK)) return;
      if (pressed(UP) || pressed(SEL)) { started = true; vy = -3.7; }
      if (started) {
        vy += 0.38;
        if (vy > 6) vy = 6;
        by += vy;
        for (int i = 0; i < 3; i++) {
          pxs[i] -= 2;
          if (pxs[i] < -PW) {
            int m = max(pxs[0], max(pxs[1], pxs[2]));
            pxs[i] = m + SP;
            gy[i] = random(20, GROUND - 20 - GAP + 1);
            sc[i] = false;
          }
          if (!sc[i] && pxs[i] + PW < BX) { sc[i] = true; score++; }
          if (BX + BW > pxs[i] && BX < pxs[i] + PW && (by < gy[i] || by + BH > gy[i] + GAP)) over = true;
        }
        if (by < 0 || by + BH >= GROUND) over = true;
      } else {
        by = 70 + sin(millis() / 200.0) * 4;
      }
      // draw
      cv->fillScreen(RGB(110, 190, 235));
      for (int i = 0; i < 3; i++) {
        int x = pxs[i];
        cv->fillRect(x, 0, PW, gy[i], RGB(60, 180, 60));
        cv->fillRect(x - 2, gy[i] - 6, PW + 4, 6, RGB(30, 130, 30));
        cv->fillRect(x, gy[i] + GAP, PW, GROUND - gy[i] - GAP, RGB(60, 180, 60));
        cv->fillRect(x - 2, gy[i] + GAP, PW + 4, 6, RGB(30, 130, 30));
      }
      cv->fillRect(0, GROUND, W, H - GROUND, RGB(200, 170, 90));
      for (int x = -(frame * 2 % 12); x < W; x += 12) cv->fillRect(x, GROUND, 6, 3, RGB(90, 200, 70));
      int iy = (int)by;
      cv->fillRoundRect(BX, iy, BW, BH, 3, RGB(255, 220, 0));
      cv->fillRect(BX + 7, iy + 1, 3, 3, RGB(255, 255, 255));
      cv->fillRect(BX + 8, iy + 2, 1, 1, RGB(0, 0, 0));
      cv->fillRect(BX + 9, iy + 5, 4, 2, RGB(240, 90,
      ctext(String(score), 8, 2, RGB(255, 255, 255));
      if (!started) ctext("UP / OK = flap", 100, 1, RGB(255, 255, 255));
      push();
      waitFrame(fs);
    }
    if (!gameOverScreen("flappy", score)) return;
  }
}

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
