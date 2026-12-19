#pragma once
// ======================= SNAKE =======================
// UP = turn left, DOWN = turn right (relative to the way the snake is going)
// SELECT = pause, BACK = quit
void gameSnake() {
  audioStop();
  const int CW = 20, CH = 22, CS = 6, X0 = 4, Y0 = 24;
  static uint8_t sx[CW * CH + 2], sy[CW * CH + 2];
  static uint8_t grid[CH][CW];
  static const int8_t DX[4] = {0, 1, 0, -1}, DY[4] = {-1, 0, 1, 0};
  const uint16_t C_SKY = RGB(18, 40, 24);

  while (true) {
    memset(grid, 0, sizeof(grid));
    int len = 4, dir = 1, score = 0;
    for (int i = 0; i < len; i++) { sx[i] = 8 - i; sy[i] = 11; grid[11][8 - i] = 1; }
    int fx = 14, fy = 11;
    int8_t turnQ[2]; int qn = 0;
    bool over = false, paused = false;
    uint32_t lastStep = millis();
    clearEvents();

    while (!over) {
      uint32_t fs = millis();
      scan();
      if (pressed(BK)) return;
      if (pressed(SEL)) { paused = !paused; lastStep = millis(); }
      if (!paused) {
        if (pressed(UP) && qn < 2) turnQ[qn++] = 3;    // left  = dir + 3
        if (pressed(DN) && qn < 2) turnQ[qn++] = 1;    // right = dir + 1
      } else { clearEvents(); }

      uint32_t interval = max(70, 170 - (score / 10) * 4);
      if (!paused && millis() - lastStep >= interval) {
        lastStep = millis();
        if (qn > 0) { dir = (dir + turnQ[0]) % 4; turnQ[0] = turnQ[1]; qn--; }
        int nx = sx[0] + DX[dir], ny = sy[0] + DY[dir];
        bool eat = (nx == fx && ny == fy);
        if (!eat) grid[sy[len - 1]][sx[len - 1]] = 0;           // tail moves away
        if (nx < 0 || nx >= CW || ny < 0 || ny >= CH || grid[ny][nx]) {
          over = true;
        } else {
          if (eat) len++;
          for (int i = len - 1; i > 0; i--) { sx[i] = sx[i - 1]; sy[i] = sy[i - 1]; }
          sx[0] = nx; sy[0] = ny;
          grid[ny][nx] = 1;
          if (eat) {
            score += 10;
            if (len >= CW * CH) over = true;                      // board full = you win
            else {
              do { fx = random(CW); fy = random(CH); } while (grid[fy][fx]);
            }
          }
        }
      }

      // draw
      cv->fillScreen(C_BG);
      ctext("SNAKE", 4, 1, C_HL);
      cv->setTextSize(1);
      cv->setTextColor(C_TXT);
      cv->setCursor(4, 14);  cv->print("Score " + String(score));
      cv->fillRect(X0 - 2, Y0 - 2, CW * CS + 4, CH * CS + 4, C_DIM);
      cv->fillRect(X0, Y0, CW * CS, CH * CS, C_SKY);
      cv->fillRoundRect(X0 + fx * CS, Y0 + fy * CS, CS - 1, CS - 1, 2, C_RED);
      for (int i = len - 1; i >= 0; i--)
        cv->fillRect(X0 + sx[i] * CS, Y0 + sy[i] * CS, CS - 1, CS - 1, i == 0 ? C_HL : C_OK);
      if (paused) ctext("PAUSED", 78, 2, C_TXT);
      ctext("UP:left DN:right OK:pause", H - 8, 1, C_DIM);
      push();
      waitFrame(fs);
    }
    if (!gameOverScreen("snake", score)) return;
  }
}
