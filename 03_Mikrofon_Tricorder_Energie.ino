// =====================================================
//  Mikrofon
// =====================================================
void micStart() {
  stopPlayback();
  delay(80);
  M5.Speaker.end();
  M5.Mic.begin();
  micOn = M5.Mic.isEnabled();
  micIdx = 0;
  for (int i = 0; i < NB; i++) { bandVal[i] = 0; bandPeak[i] = 0; }
}

void micStop() {
  if (M5.Mic.isEnabled()) M5.Mic.end();
  micOn = false;
  M5.Speaker.begin();
  M5.Speaker.setVolume(255);
  spkApply();
}

void analyzeSamples(const int16_t* d, int n, float fs) {
  static float x[1024];
  if (n > 1024) n = 1024;
  float mean = 0;
  for (int i = 0; i < n; i++) mean += d[i];
  mean /= n;
  float sq = 0;
  for (int i = 0; i < n; i++) { x[i] = d[i] - mean; sq += x[i] * x[i]; }
  float rms = sqrtf(sq / n);
  float db = 20.0f * log10f(rms + 1.0f);
  micLevel = constrain((db - 30.0f) / 60.0f, 0.0f, 1.0f);

  for (int k = 0; k < NB; k++) {
    float f = 100.0f * powf(75.0f, (float)k / (NB - 1));
    float coeff = 2.0f * cosf(2.0f * (float)M_PI * f / fs);
    float q1 = 0, q2 = 0;
    for (int i = 0; i < n; i++) {
      float q0 = coeff * q1 - q2 + x[i];
      q2 = q1; q1 = q0;
    }
    float mag = sqrtf(fmaxf(q1 * q1 + q2 * q2 - coeff * q1 * q2, 0.0f)) / (n / 2.0f);
    float h = constrain((20.0f * log10f(mag + 1.0f) - 25.0f) / 55.0f, 0.0f, 1.0f);
    bandVal[k] = fmaxf(h, bandVal[k] * 0.80f);
    bandPeak[k] = fmaxf(bandVal[k], bandPeak[k] - 0.012f);
  }
}

// Musik-Modus: Spektrum aus den gerade abgespielten MP3-Samples
void musicAnalyze() {
  if ((playingIdx < 0 && radioState != 2) || !mp3Out) {
    for (int k = 0; k < NB; k++) {
      bandVal[k] *= 0.85f;
      bandPeak[k] = fmaxf(bandVal[k], bandPeak[k] - 0.012f);
    }
    micLevel *= 0.85f;
    return;
  }
  const int N = 1024;
  static int16_t tmp[N];
  uint32_t pos = mp3Out->vpos;
  for (int i = 0; i < N; i++) tmp[i] = mp3Out->vis[(pos - N + i) & 4095];
  int r = mp3Out->rate();
  analyzeSamples(tmp, N, r > 0 ? (float)r : 44100.0f);
}

static void cvPill(int x, int y, int w, int h, uint16_t col, const char* label) {
  lcFill(cv, x, y, w, h, h / 2, col);
  uiFont(cv, 18, true);
  cv.setTextColor(nightActive ? (col == C_DIM ? C_TEXT : col) : C_WHITE);
  cv.setTextDatum(middle_center);
  cv.drawString(label, x + w / 2, y + h / 2);
}

void micUpdate() {
  if (!micOn) return;
  if (M5.Mic.record(micBuf[micIdx], MIC_N, MIC_SR)) {
    micIdx = (micIdx + 1) % 3;
    analyzeSamples(micBuf[(micIdx + 1) % 3], MIC_N, (float)MIC_SR);
    newMic = true;
  }
}

void drawAudio() {
  cv.fillSprite(C_BG);
  uiFont(cv, 18, false);

  // Pegel
  cv.setTextColor(C_ORANGE);
  cv.setTextDatum(middle_left);
  cv.drawString(micMode ? tr("MIKRO") : tr("MUSIK"), 10, 30);
  cv.fillRoundRect(150, 14, CW - 340, 32, 16, C_DIM);
  cv.fillRoundRect(150, 14, (int)((CW - 340) * micLevel) + 1, 32, 16,
                   micLevel > 0.85f ? C_RED : C_ORANGE);
  // Titel / Status
  uiFont(cv, 12, false);
  cv.setTextColor(C_PEACH);
  cv.setTextDatum(middle_left);
  if (micMode) {
    cv.drawString(micOn ? tr("Mikrofon aktiv - Lautsprecher aus") : tr("MIKROFON NICHT VERFUEGBAR"), 10, 72);
  } else if (playingIdx >= 0 && playingIdx < (int)tracks.size()) {
    std::string nm = baseName(tracks[playingIdx]);
    if (nm.size() > 70) nm = nm.substr(0, 67) + "...";
    cv.drawString(nm.c_str(), 10, 72);
  } else {
    cv.drawString(tr("Kein Titel aktiv - PLAY startet die Musik"), 10, 72);
  }

  {
    // Spektrum
    int top = 95, hMax = CH - 235, bw = CW / NB;
    for (int k = 0; k < NB; k++) {
      int h  = (int)(bandVal[k] * hMax);
      int ph = (int)(bandPeak[k] * hMax);
      uint16_t col = (k < NB / 3) ? C_PURPLE : (k < 2 * NB / 3 ? C_BLUE : C_ORANGE);
      int x = k * bw + 4;
      cv.fillRoundRect(x, top + hMax - h, bw - 8, h + 1, 6, col);
      cv.fillRect(x, top + hMax - ph - 4, bw - 8, 4, C_PEACH);
    }
    cv.setTextColor(C_TEXT);
    cv.setTextDatum(top_left);
    cv.drawString("100 Hz", 4, top + hMax + 8);
    cv.setTextDatum(top_right);
    cv.drawString("7,5 kHz", CW - 4, top + hMax + 8);

  }

  // Lautstärke-Balken
  cv.fillRoundRect(0, CH - 104, CW, 8, 4, C_DIM);
  cv.fillRoundRect(0, CH - 104, CW * volume / 255, 8, 4, C_BLUE);

  // Bedienung
  const char* lab[6] = {"PREV", playingIdx >= 0 ? "STOP" : "PLAY", "NEXT", "VOL-", "VOL+", micMode ? tr("MUSIK") : tr("MIKRO")};
  uint16_t col[6] = {micMode ? C_DIM : C_BLUE, micMode ? C_DIM : C_ORANGE, micMode ? C_DIM : C_BLUE,
                     C_PEACH, C_PEACH, C_PURPLE};
  for (int i = 0; i < 6; i++) cvPill(i * 166, CH - 92, 150, 80, col[i], lab[i]);
  pushCv();
}

void drawAudioPage() {
  drawFrame(tr("AKUSTIK-SENSOREN"));
  drawHeaderStatus();
  const int ids[6] = {ID_PREV, ID_PLAY, ID_NEXT, ID_VOLDN, ID_VOLUP, ID_AMODE};
  for (int i = 0; i < 6; i++)
    buttons.push_back({CONT_X + i * 166, CONT_Y + CH - 92, 150, 80, "", C_DIM, ids[i]});
  drawAudio();
}

// =====================================================
//  Tricorder (IMU)
// =====================================================
void drawTricorder() {
  cv.fillSprite(C_BG);
  uiFont(cv, 18, false);
  if (!M5.Imu.isEnabled()) {
    cv.setTextColor(C_RED);
    cv.setTextDatum(middle_left);
    cv.drawString(tr("LAGESENSOR NICHT VERFUEGBAR"), 10, 40);
    pushCv();
    return;
  }
  M5.Imu.update();
  auto d = M5.Imu.getImuData();
  float v[3] = {d.accel.x, d.accel.y, d.accel.z};
  const char* nm[3] = {"X", "Y", "Z"};
  uint16_t col[3] = {C_ORANGE, C_BLUE, C_PURPLE};

  for (int i = 0; i < 3; i++) {
    int y = 10 + i * 90;
    char b[32];
    snprintf(b, sizeof(b), "ACC %s  %+.2f g", nm[i], v[i]);
    cv.setTextColor(C_TEXT);
    cv.setTextDatum(top_left);
    cv.drawString(b, 10, y);
    cv.fillRoundRect(10, y + 42, 480, 24, 12, C_DIM);
    float c = constrain(v[i] / 2.0f, -1.0f, 1.0f);
    int w = (int)(fabsf(c) * 240);
    if (c >= 0) cv.fillRect(250, y + 42, w, 24, col[i]);
    else        cv.fillRect(250 - w, y + 42, w, 24, col[i]);
    cv.drawFastVLine(250, y + 36, 36, C_PEACH);
  }

  float pitch = atan2f(v[0], sqrtf(v[1] * v[1] + v[2] * v[2])) * 57.2958f;
  float roll  = atan2f(v[1], v[2]) * 57.2958f;
  float g     = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
  char b[64];
  cv.setTextColor(C_ORANGE);
  snprintf(b, sizeof(b), tr("NICKEN  %+.1f GRAD"), pitch);  cv.drawString(b, 10, 290);
  snprintf(b, sizeof(b), tr("ROLLEN  %+.1f GRAD"), roll);   cv.drawString(b, 10, 335);
  snprintf(b, sizeof(b), tr("GESAMT  %.2f g"), g);          cv.drawString(b, 10, 380);
  cv.setTextColor(C_TEXT);
  snprintf(b, sizeof(b), "GYRO %+.0f %+.0f %+.0f", d.gyro.x, d.gyro.y, d.gyro.z);
  cv.drawString(b, 10, 440);

  // Wasserwaage
  int cx = 760, cy = 250, R = 200;
  cv.drawCircle(cx, cy, R, C_PURPLE);
  cv.drawCircle(cx, cy, R - 1, C_PURPLE);
  cv.drawCircle(cx, cy, R / 2, C_BLUE);
  cv.drawFastHLine(cx - R, cy, 2 * R, C_DIM);
  cv.drawFastVLine(cx, cy - R, 2 * R, C_DIM);
  float dx = v[0] * R, dy = -v[1] * R;
  float len = sqrtf(dx * dx + dy * dy), lim = R - 30;
  if (len > lim) { dx *= lim / len; dy *= lim / len; }
  cv.fillCircle(cx + (int)dx, cy + (int)dy, 24, C_ORANGE);
  cv.drawCircle(cx, cy, 6, C_PEACH);
  pushCv();
}

// =====================================================
//  Energie
// =====================================================
void samplePower() {
  int mv = M5.Power.getBatteryVoltage();
  if (histCount < HIST_N) voltHist[histCount++] = mv;
  else { memmove(voltHist, voltHist + 1, sizeof(int) * (HIST_N - 1)); voltHist[HIST_N - 1] = mv; }
}

void drawPower() {
  cv.fillSprite(C_BG);
  int lvl = constrain((int)M5.Power.getBatteryLevel(), 0, 100);
  int mv  = M5.Power.getBatteryVoltage();
  int ma  = M5.Power.getBatteryCurrent();
  int vbus = M5.Power.getVBUSVoltage();
  bool chg = (M5.Power.isCharging() == m5::Power_Class::is_charging);

  // Warpkern-Anzeige: 20 Segmente
  int segs = 20, sw = (CW - 20) / segs;
  uint16_t sc = lvl < 20 ? C_RED : (lvl < 50 ? C_ORANGE : C_BLUE);
  for (int i = 0; i < segs; i++) {
    bool on = (i * 100 / segs) < lvl;
    lcFill(cv, 10 + i * sw, 10, sw - 6, 60, 12, on ? sc : C_DIM);
  }

  uiFont(cv, 18, false);
  cv.setTextDatum(top_left);
  char b[64];
  int y = 100;
  cv.setTextColor(C_ORANGE);
  snprintf(b, sizeof(b), tr("LADUNG    %d %%"), lvl);                   cv.drawString(b, 10, y); y += 55;
  cv.setTextColor(C_TEXT);
  snprintf(b, sizeof(b), tr("SPANNUNG  %.2f V"), mv / 1000.0f);         cv.drawString(b, 10, y); y += 55;
  snprintf(b, sizeof(b), tr("STROM     %d mA"), ma);                    cv.drawString(b, 10, y); y += 55;
  snprintf(b, sizeof(b), tr("LEISTUNG  %.1f W"), fabsf(mv / 1000.0f * ma / 1000.0f));
  cv.drawString(b, 10, y); y += 55;
  snprintf(b, sizeof(b), "USB       %.2f V", vbus / 1000.0f);       cv.drawString(b, 10, y); y += 65;
  cv.setTextColor(chg ? C_BLUE : C_PEACH);
  cv.drawString(chg ? tr("STATUS: LADEN") : tr("STATUS: BATTERIEBETRIEB"), 10, y);

  // Spannungsverlauf
  int gx = 500, gy = 120, gw = CW - gx - 10, gh = 300;
  cv.setTextColor(C_PURPLE);
  uiFont(cv, 12, false);
  cv.setTextDatum(top_left);
  cv.drawString(tr("SPANNUNGSVERLAUF (2 min)"), gx, gy - 36);
  cv.drawRoundRect(gx, gy, gw, gh, 12, C_PURPLE);
  if (histCount > 2) {
    int mn = voltHist[0], mx = voltHist[0];
    for (int i = 0; i < histCount; i++) { mn = min(mn, voltHist[i]); mx = max(mx, voltHist[i]); }
    if (mx - mn < 100) { int m = (mx + mn) / 2; mn = m - 50; mx = m + 50; }
    for (int i = 1; i < histCount; i++) {
      int x1 = gx + 10 + (i - 1) * (gw - 20) / (HIST_N - 1);
      int x2 = gx + 10 + i * (gw - 20) / (HIST_N - 1);
      int y1 = gy + gh - 10 - (voltHist[i - 1] - mn) * (gh - 20) / (mx - mn);
      int y2 = gy + gh - 10 - (voltHist[i] - mn) * (gh - 20) / (mx - mn);
      cv.drawLine(x1, y1, x2, y2, C_ORANGE);
      cv.drawLine(x1, y1 + 1, x2, y2 + 1, C_ORANGE);
    }
    char r[32];
    cv.setTextColor(C_TEXT);
    snprintf(r, sizeof(r), "%.2f V", mx / 1000.0f); cv.drawString(r, gx + 16, gy + 6);
    snprintf(r, sizeof(r), "%.2f V", mn / 1000.0f); cv.drawString(r, gx + 16, gy + gh - 34);
  }
  pushCv();
}

// =====================================================
//  WLAN
// =====================================================



