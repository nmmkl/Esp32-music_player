#pragma once
// ======================= BREAKOUT =======================
// UP (hold) = paddle left, DOWN (hold) = paddle right
// SELECT = launch the ball, BACK = quit
void gameBreakout() {
  audioStop();
  const int COLS = 8, ROWS = 6, BWID = 15, BHT = 6, BTOP = 26;     // bricks (16px pitch)
  const int PY = 146, PH = 4, PW = 26, R = 2;                      // paddle + ball radius
  const uint16_t ROWC[ROWS] = {RGB(230, 60, 60), RGB(250, 150, 20), RGB(240, 230, 0),
                               RGB(60, 220, 60), RGB(60, 180, 240), RGB(190, 60, 230)};
  static bool brick[ROWS][COLS];

  int score = 0, lives = 3, level = 1;
  bool fresh = true;                       // first level of this run, keep score afterwards

  while (true) {
    int left = ROWS * COLS;
    for (int r = 0; r < ROWS; r++) for (int c = 0; c < COLS; c++) brick[r][c] = true;
    float px = (W - PW) / 2.0f;
    float bx = px + PW / 2.0f, by = PY - R - 1, vx = 0, vy = 0;
    float spd = min(4.6f, 2.5f + 0.3f * (level - 1));
    bool launched = false, over = false;
    clearEvents();
    fresh = false;

    while (!over && left > 0) {
      uint32_t fs = millis();
      scan();
      if (pressed(BK)) return;
      if (b[UP].st) px -= 4;
      if (b[DN].st) px += 4;
      if (px < 0) px = 0;
      if (px > W - PW) px = W - PW;
      if (!launched) {
        bx = px + PW / 2.0f; by = PY - R - 1;
        if (pressed(SEL)) {
          launched = true;
          float a = (random(-30, 31)) * 0.01745f;        // small random angle
          vx = spd * sin(a); vy = -spd * cos(a);
        }
      } else {
        // move x, then y, so a brick hit knows which side was struck
        float ox = bx;
        bx += vx;
        if (bx - R < 0) { bx = R; vx = fabs(vx); }
        if (bx + R > W) { bx = W - R; vx = -fabs(vx); }
        int cx = (int)(bx + (vx > 0 ? R : -R)), cy = (int)by;
        int rr = (cy - BTOP) / (BHT + 1), cc = cx / (BWID + 1);
        if (cy >= BTOP && rr < ROWS && cc >= 0 && cc < COLS && brick[rr][cc]) {
          brick[rr][cc] = false; left--; score += 10 * (ROWS - rr);
          bx = ox; vx = -vx;
        }
        float oy = by;
        by += vy;
        if (by - R < 16) { by = 16 + R; vy = fabs(vy); }
        cx = (int)bx; cy = (int)(by + (vy > 0 ? R : -R));
        rr = (cy - BTOP) / (BHT + 1); cc = cx / (BWID + 1);
        if (cy >= BTOP && rr < ROWS && cc >= 0 && cc < COLS && brick[rr][cc]) {
          brick[rr][cc] = false; left--; score += 10 * (ROWS - rr);
          by = oy; vy = -vy;
        }
        // paddle
        if (vy > 0 && by + R >= PY && by + R <= PY + PH + 3 && bx >= px - R && bx <= px + PW + R) {
          float rel = (bx - (px + PW / 2.0f)) / (PW / 2.0f + R);
          if (rel < -1) rel = -1;
          if (rel > 1) rel = 1;
          float a = rel * 1.05f;                         // up to ~60 degrees
          vx = spd * sin(a); vy = -spd * cos(a);
          by = PY - R - 1;
        }
        // missed
        if (by - R > H) {
          lives--;
          if (lives <= 0) over = true;
          else { launched = false; vx = vy = 0; }
        }
      }

      // draw
      cv->fillScreen(C_BG);
      cv->setTextSize(1);
      cv->setTextColor(C_TXT);
      cv->setCursor(3, 4);  cv->print("S " + String(score));
      cv->setCursor(60, 4); cv->print("LV " + String(level));
      for (int i = 0; i < lives; i++) cv->fillCircle(W - 8 - i * 9, 7, 3, C_RED);
      cv->drawFastHLine(0, 15, W, C_DIM);
      for (int r = 0; r < ROWS; r++)
        for (int c = 0; c < COLS; c++)
          if (brick[r][c]) cv->fillRect(c * (BWID + 1), BTOP + r * (BHT + 1), BWID, BHT, ROWC[r]);
      cv->fillRoundRect((int)px, PY, PW, PH, 2, C_TXT);
      cv->fillCircle((int)bx, (int)by, R, C_HL);
      if (!launched) ctext("OK = launch", 108, 1, C_TXT);
      push();
      waitFrame(fs);
    }
    if (over) {
      if (!gameOverScreen("breakout", score)) return;
      score = 0; lives = 3; level = 1;
    } else {
      level++;                                           // cleared the wall, faster ball next
      if (lives < 5) lives++;
    }
  }
}
