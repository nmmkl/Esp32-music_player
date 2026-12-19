#pragma once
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
      cv->fillRect(BX + 9, iy + 5, 4, 2, RGB(240, 90, 30));
      ctext(String(score), 8, 2, RGB(255, 255, 255));
      if (!started) ctext("UP / OK = flap", 100, 1, RGB(255, 255, 255));
      push();
      waitFrame(fs);
    }
    if (!gameOverScreen("flappy", score)) return;
  }
}

