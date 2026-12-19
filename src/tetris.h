#pragma once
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

