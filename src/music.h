#pragma once
// ======================= MUSIC (MP3 files on the SD card) =======================
// Put your songs in a folder called /music on the SD card (or in the root).
// List  : UP/DOWN = move, OK = play, BACK = exit
// Player: UP/DOWN = volume, OK = pause/resume, OK hold = next song, BACK = back to list
#include <algorithm>
#include "AudioFileSourceBuffer.h"

std::vector<String> songs;
bool sdReady = false;
String musicDir = "/music";

bool sdMount() {
  if (sdReady) return true;
  digitalWrite(TFT_CS, HIGH);
  sdReady = SD.begin(SD_CS, SPI, 16000000);        // fast: songs start sooner
  if (!sdReady) { SD.end(); sdReady = SD.begin(SD_CS, SPI, 4000000); }   // slow fallback for long wires
  return sdReady;
}

void scanSongs() {
  songs.clear();
  musicDir = "/music";
  File dir = SD.open(musicDir);
  if (!dir || !dir.isDirectory()) { musicDir = ""; dir = SD.open("/"); }   // no folder: look in the root
  if (!dir) return;
  File f;
  while ((f = dir.openNextFile()) && songs.size() < 120) {
    if (!f.isDirectory()) {
      String n = f.name();
      int sl = n.lastIndexOf('/');
      if (sl >= 0) n = n.substring(sl + 1);
      String low = n; low.toLowerCase();
      if (!n.startsWith(".") && !n.startsWith("_") && low.endsWith(".mp3")) songs.push_back(n);
    }
    f.close();
  }
  dir.close();
  std::sort(songs.begin(), songs.end(), [](const String &a, const String &b) { return a < b; });
}

String shortName(const String &n, int maxc) {
  String s = n;
  if (s.length() > 4) s.remove(s.length() - 4);          // drop ".mp3"
  if ((int)s.length() > maxc) s = s.substring(0, maxc - 1) + "~";
  return s;
}

// redraw only a horizontal strip of the screen: fast enough not to glitch the music
void pushBand(int y0, int h) { tft.drawRGBBitmap(0, y0, cv->getBuffer() + y0 * W, W, h); }

AudioFileSourceBuffer *mbuf = nullptr;

void musicStop() {
  if (mp3 && mp3->isRunning()) mp3->stop();
  if (mbuf) { delete mbuf; mbuf = nullptr; }
  if (src)  { delete src;  src = nullptr; }
}

// startPos lets us resume after a pause
bool musicStart(int idx, uint32_t startPos = 0) {
  uint32_t tStart = millis();
  musicStop();
  String path = musicDir + "/" + songs[idx];
  Serial.printf("MUSIC: opening %s  (free heap %u, largest block %u)\n", path.c_str(),
                (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMaxAllocHeap());
  if (!SD.exists(path)) { Serial.println("MUSIC: file not found"); return false; }
  src = new AudioFileSourceFS(SD, path.c_str());
  if (startPos) {
    src->seek(startPos, SEEK_SET);
  } else {
    // jump straight over the ID3 tag (cover art can be megabytes), instead of reading through it
    uint8_t h[10] = {0};
    src->read(h, 10);
    uint32_t off = 0;
    if (h[0] == 'I' && h[1] == 'D' && h[2] == '3') {
      off = 10 + (((uint32_t)(h[6] & 0x7F) << 21) | ((uint32_t)(h[7] & 0x7F) << 14) |
                  ((uint32_t)(h[8] & 0x7F) << 7) | (h[9] & 0x7F));
      if (h[5] & 0x10) off += 10;                 // footer present
    }
    src->seek(off, SEEK_SET);
  }
  // read straight from the SD card, no extra buffer (a 128 kbps song needs only 16 KB/s)
  bool okBegin = mp3->begin(src, aout);
  if (!okBegin) { Serial.println("MUSIC: decoder begin() failed"); musicStop(); return false; }
  Serial.printf("MUSIC: decoder ready after %u ms, file size %u bytes\n", (unsigned)(millis() - tStart), (unsigned)src->getSize());
  return true;
}

String mmss(uint32_t ms) {
  uint32_t s = ms / 1000;
  char buf[12];
  snprintf(buf, sizeof buf, "%u:%02u", (unsigned)(s / 60), (unsigned)(s % 60));
  return String(buf);
}

void musicPlayer(int idx) {
  const int N = songs.size();
  bool paused = false, redraw = true, longDone = false;
  uint32_t t0 = millis(), pauseAt = 0, pausePos = 0, lastSec = 0;
  bool ok = musicStart(idx);
  clearEvents();
  // OK is still held down from picking the song: ignore its release, or the song pauses at once
  bool skipRelease = b[SEL].st;

  auto nextSong = [&]() {
    idx = (idx + 1) % N;
    ok = musicStart(idx);
    paused = false; t0 = millis(); redraw = true;
  };
  auto drawVol = [&]() {
    cv->fillRect(0, 96, W, 14, C_BG);
    cv->setTextSize(1); cv->setTextColor(C_DIM);
    cv->setCursor(6, 100); cv->print("VOL");
    cv->drawRect(30, 99, 90, 9, C_DIM);
    cv->fillRect(31, 100, (int)(88 * gVol / 2.0f), 7, C_OK);
  };
  auto drawClock = [&](uint32_t el) {
    cv->fillRect(0, 82, W, 11, C_BG);
    cv->setTextSize(1); cv->setTextColor(C_TXT);
    cv->setCursor(48, 84); cv->print(mmss(el));
  };

  while (true) {
    scan();
    if (pressed(BK)) break;                                          // BACK is checked first, always works
    if (!paused && ok) {
      if (!mp3->isRunning() || !mp3->loop()) {
        if (millis() - t0 < 1500) {                                  // died right away = bad file, do not skip in a loop
          Serial.println("MUSIC: decoder stopped early (file not supported?)");
          musicStop();
          ok = false; redraw = true;
        } else nextSong();                                           // song ended -> next one
      }
    }
    if (pressed(UP)) {
      setVol(gVol + 0.1f);
      drawVol(); pushBand(96, 14);
    }
    if (pressed(DN)) {
      setVol(gVol - 0.1f);
      drawVol(); pushBand(96, 14);
    }
    pressed(SEL);                                                    // discard press event, we use hold/release
    if (b[SEL].st && !skipRelease && !longDone && millis() - b[SEL].t >= 700) {     // hold = next song
      longDone = true;
      nextSong();
    }
    if (released(SEL)) {
      if (skipRelease) skipRelease = false;
      else if (longDone) longDone = false;
      else if (ok) {                                                 // tap = pause / resume
        paused = !paused;
        if (paused) {
          pausePos = mbuf ? mbuf->getPos() : 0;
          pauseAt = millis();
          mp3->stop();                                               // real pause: close, remember position
          if (mbuf) { delete mbuf; mbuf = nullptr; }
          if (src)  { delete src;  src = nullptr; }
        } else {
          t0 += millis() - pauseAt;
          ok = musicStart(idx, pausePos);
        }
        redraw = true;
      }
    }
    if (pressed(BK)) break;

    if (redraw) {
      uint32_t el = paused ? pauseAt - t0 : millis() - t0;
      cv->fillScreen(C_BG);
      cv->fillRect(0, 0, W, 20, C_HEAD);
      ctext("NOW PLAYING", 6, 1, C_TXT);
      std::vector<String> nl;
      String nm = songs[idx];
      if (nm.length() > 4) nm.remove(nm.length() - 4);
      wrapText(nm, nl);
      for (int i = 0; i < (int)nl.size() && i < 3; i++) ctext(nl[i], 28 + i * 11, 1, C_HL);
      ctext(String(idx + 1) + " / " + String(N), 66, 1, C_DIM);
      drawClock(el);
      drawVol();
      if (!ok) ctext("cannot play file", 114, 1, C_RED);
      else ctext(paused ? "PAUSED" : "playing", 114, 1, paused ? C_RED : C_OK);
      ctext("UP/DN vol  OK pause", 130, 1, C_DIM);
      ctext("hold OK next  BK exit", 141, 1, C_DIM);
      push();
      redraw = false;
      lastSec = el / 1000;
    } else if (!paused) {
      uint32_t el = millis() - t0;
      if (el / 1000 != lastSec) {                                    // clock: one small strip per second
        lastSec = el / 1000;
        drawClock(el);
        pushBand(82, 11);
      }
    } else {
      delay(5);
    }
  }
  musicStop();
}

void musicMessage(const char *l1, const char *l2, const char *l3, const char *l4) {
  cv->fillScreen(C_BG);
  ctext(l1, 40, 2, C_RED);
  ctext(l2, 72, 1, C_TXT);
  ctext(l3, 84, 1, C_TXT);
  ctext(l4, 96, 1, C_TXT);
  ctext("BACK = exit", 135, 1, C_DIM);
  push();
  clearEvents();
  while (!pressed(BK)) { scan(); delay(5); }
}

void screenMusic() {
  audioStop();
  cv->fillScreen(C_BG);
  ctext("MUSIC", 60, 2, C_HL);
  ctext("reading SD card...", 90, 1, C_DIM);
  push();
  if (!sdMount()) { musicMessage("NO SD", "SD card not found.", "Check wiring (CS=4),", "power and FAT32."); return; }
  scanSongs();
  if (songs.empty()) { musicMessage("EMPTY", "No .mp3 files found.", "Copy songs into the", "/music folder."); return; }

  int sel = 0, top = 0;
  const int N = songs.size(), ROWH = 12, VIS = 10;
  bool redraw = true;
  clearEvents();
  while (true) {
    scan();
    if (pressed(UP)) { sel = (sel + N - 1) % N; redraw = true; }
    if (pressed(DN)) { sel = (sel + 1) % N; redraw = true; }
    if (pressed(SEL)) { musicPlayer(sel); redraw = true; clearEvents(); }
    if (pressed(BK)) return;
    if (sel < top) top = sel;
    if (sel >= top + VIS) top = sel - VIS + 1;
    if (redraw) {
      cv->fillScreen(C_BG);
      cv->fillRect(0, 0, W, 20, C_HEAD);
      ctext("MUSIC (" + String(N) + ")", 6, 1, C_TXT);
      cv->setTextSize(1);
      for (int i = 0; i < VIS && top + i < N; i++) {
        int y = 23 + i * ROWH;
        bool s = (top + i == sel);
        if (s) cv->fillRoundRect(2, y - 1, W - 4, ROWH - 1, 3, C_HL);
        cv->setTextColor(s ? C_BG : C_TXT);
        cv->setCursor(5, y + 1);
        cv->print(shortName(songs[top + i], 19));
      }
      if (N > VIS) {
        int bh = 120 * VIS / N;
        int by = 23 + (120 - bh) * top / (N - VIS);
        cv->fillRect(W - 2, by, 2, bh, C_DIM);
      }
      ctext("OK play  BACK exit", H - 10, 1, C_DIM);
      push();
      redraw = false;
    }
    delay(5);
  }
}
