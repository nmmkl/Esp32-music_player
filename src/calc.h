#pragma once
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

