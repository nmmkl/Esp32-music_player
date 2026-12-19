#pragma once
// ======================= DINO RUN =======================
// UP or SELECT = jump, DOWN = duck (in the air = fall faster), BACK = quit
void gameDino() {
  audioStop();
  const int GROUND = 128, DX = 16;
  const uint16_t SKY = RGB(245, 245, 240), INK = RGB(70, 70, 70), CLOUD = RGB(215, 220, 225);
  struct Obs { int x, y, w, h; int8_t type; bool on; };   // type 0 small cactus, 1 big cactus, 2 bird, 3 double cactus

  while (true) {
    Obs ob[3];
    for (auto &o : ob) o.on = false;
    float dy = 0, vy = 0;                    // dino height above the ground (px)
    float speed = 3.0f, dist = 0;
    int score = 0, frame = 0, nextGap = 90, cloudX = 100, cloud2 = 40;
    bool started = false, over = false, duck = false;
    clearEvents();

    while (!over) {
      uint32_t fs = millis();
      scan();
      frame++;
      if (pressed(BK)) return;
      bool air = dy > 0;
      if (pressed(UP) || pressed(SEL)) {
        started = true;
        if (!air) vy = 6.4f;
      }
      duck = b[DN].st && !air;
      if (b[DN].st && air) vy -= 1.3f;       // fast fall

      if (started) {
        // physics
        if (air || vy > 0) {
          dy += vy;
          vy -= 0.6f;
          if (dy <= 0) { dy = 0; vy = 0; }
        }
        dist += speed;
        score = (int)(dist / 10);
        speed = min(6.6f, 3.0f + score / 180.0f);

        // spawn
        int rightmost = -100;
        for (auto &o : ob) if (o.on && o.x + o.w > rightmost) rightmost = o.x + o.w;
        if (rightmost < W + 10 - nextGap) {
          for (auto &o : ob) if (!o.on) {
            int t = random(4);
            if (t == 2 && score < 100) t = random(2);
            o.type = t; o.on = true; o.x = W + 10;
            if (t == 0)      { o.w = 8;  o.h = 14; o.y = GROUND - 14; }
            else if (t == 1) { o.w = 12; o.h = 24; o.y = GROUND - 24; }
            else if (t == 3) { o.w = 22; o.h = 14; o.y = GROUND - 14; }
            else             { o.w = 14; o.h = 7;  o.y = GROUND - 19; }   // bird: duck under it
            nextGap = (int)(speed * 24) + random(24, 70);
            break;
          }
        }
        // move + collide
        int dw = duck ? 16 : 12, dh = duck ? 9 : 16;
        int dtop = GROUND - (int)dy - dh;
        for (auto &o : ob) {
          if (!o.on) continue;
          o.x -= (int)(speed + 0.5f);
          if (o.x + o.w < 0) { o.on = false; continue; }
          int ax = DX + 2, aw = dw - 4, ay = dtop + 2, ah = dh - 3;
          if (ax < o.x + o.w - 1 && ax + aw > o.x + 1 && ay < o.y + o.h && ay + ah > o.y) over = true;
        }
      }

      // draw
      cv->fillScreen(SKY);
      cloudX -= (started ? 1 : 0); if (cloudX < -24) cloudX = W + random(30);
      cloud2 -= (started ? 1 : 0); if (cloud2 < -24) cloud2 = W + random(30);
      cv->fillRoundRect(cloudX, 40, 22, 6, 3, CLOUD);
      cv->fillRoundRect(cloud2, 62, 18, 5, 2, CLOUD);
      cv->drawFastHLine(0, GROUND, W, INK);
      for (int x = -((int)dist % 24); x < W; x += 24) cv->drawFastHLine(x + 5, GROUND + 4, 6, INK);
      for (int x = -((int)(dist * 1.3f) % 37); x < W; x += 37) cv->drawFastHLine(x + 9, GROUND + 9, 3, INK);

      for (auto &o : ob) {
        if (!o.on) continue;
        if (o.type == 2) {                                    // bird
          bool up = (frame / 6) % 2;
          cv->fillRect(o.x + 2, o.y + 2, 10, 4, INK);
          cv->fillRect(o.x, o.y + 3, 3, 2, INK);
          if (up) cv->fillRect(o.x + 5, o.y - 3, 4, 5, INK); else cv->fillRect(o.x + 5, o.y + 5, 4, 4, INK);
        } else {
          int cw = (o.type == 1) ? 12 : 8;
          int n = (o.type == 3) ? 2 : 1;
          for (int k = 0; k < n; k++) {
            int cxp = o.x + k * 14;
            cv->fillRect(cxp + cw / 2 - 1, o.y, 3, o.h, INK);            // trunk
            cv->fillRect(cxp, o.y + o.h / 3, cw / 2, 2, INK);             // arms
            cv->fillRect(cxp, o.y + o.h / 3 - 4, 2, 5, INK);
            cv->fillRect(cxp + cw / 2 + 1, o.y + o.h / 2, cw / 2, 2, INK);
            cv->fillRect(cxp + cw - 2, o.y + o.h / 2 - 4, 2, 5, INK);
          }
        }
      }
      // dino
      int gy = GROUND - (int)dy;
      if (duck) {
        cv->fillRect(DX, gy - 8, 12, 7, INK);          // long body
        cv->fillRect(DX + 10, gy - 9, 7, 6, INK);      // head
        cv->fillRect(DX + 14, gy - 8, 1, 1, SKY);      // eye
        cv->fillRect(DX - 3, gy - 7, 4, 2, INK);       // tail
      } else {
        cv->fillRect(DX, gy - 11, 9, 8, INK);          // body
        cv->fillRect(DX + 5, gy - 16, 8, 7, INK);      // head
        cv->fillRect(DX + 10, gy - 14, 1, 2, SKY);     // eye
        cv->fillRect(DX - 3, gy - 10, 4, 2, INK);      // tail
        cv->fillRect(DX + 9, gy - 8, 2, 2, INK);       // arm
      }
      bool step = (frame / 4) % 2 && started && !air;
      cv->fillRect(DX + 1, gy - 3, 2, step ? 3 : 1, INK);   // legs
      cv->fillRect(DX + 6, gy - 3, 2, step ? 1 : 3, INK);

      cv->setTextSize(1);
      cv->setTextColor(INK);
      cv->setCursor(4, 6);   cv->print("DINO RUN");
      String sc = String(score);
      cv->setCursor(W - 6 * sc.length() - 4, 6); cv->print(sc);
      if (!started) {
        cv->setCursor(14, 90);  cv->print("UP/OK = jump");
        cv->setCursor(14, 100); cv->print("DOWN = duck");
      }
      push();
      waitFrame(fs);
    }
    if (!gameOverScreen("dino", score)) return;
  }
}
