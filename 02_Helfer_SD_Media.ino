// =====================================================
//  Zeichen-Helfer
// =====================================================
// Helligkeit, die gerade gelten soll
int effBright() { return nightActive ? min(brightness, nightBright) : brightness; }

// Flaeche fuer Knoepfe und Balken: am Tag gefuellt, nachts nur farbige Umrandung
void lcFill(lgfx::LGFXBase& g, int x, int y, int w, int h, int r, uint16_t col) {
  if (!nightActive) { g.fillRoundRect(x, y, w, h, r, col); return; }
  g.fillRoundRect(x, y, w, h, r, C_BG);
  for (int i = 0; i < 3; i++) g.drawRoundRect(x + i, y + i, w - 2 * i, h - 2 * i, r > i ? r - i : 0, col);
}

void drawPill(int x, int y, int w, int h, uint16_t col, const char* label, uint16_t textCol = 0) {
  lcFill(M5.Display, x, y, w, h, h / 2, col);
  if (label) {
    bool na = hasNonAscii(label);
    M5.Display.setTextColor(nightActive ? (col == C_DIM ? C_TEXT : col) : (textCol ? textCol : C_WHITE));
    M5.Display.setTextDatum(middle_center);
    uiFont(M5.Display, 18, true, na);
    if (M5.Display.textWidth(label) > w - 28) uiFont(M5.Display, 12, true, na);   // lange Texte verkleinern
    M5.Display.drawString(label, x + w / 2, y + h / 2);
  }
}

void addBtn(int x, int y, int w, int h, const char* label, uint16_t col, int id) {
  buttons.push_back({x, y, w, h, label, col, id});
  drawPill(x, y, w, h, col, label);
}

void eraseBtns(int lo, int hi) {
  buttons.erase(std::remove_if(buttons.begin(), buttons.end(),
                [&](const Btn& b) { return b.id >= lo && b.id <= hi; }), buttons.end());
}

void drawFrame(const char* title) {
  M5.Display.fillScreen(C_BG);

  M5.Display.fillRoundRect(0, 0, SIDE_W, 110, 55, C_ORANGE);
  M5.Display.fillRect(100, 0, SIDE_W - 100, 110, C_ORANGE);
  M5.Display.fillRect(0, 60, SIDE_W, 50, C_ORANGE);
  if (nightActive) {   // gleiche Form wie am Tag, nur als Umrandung: Inneres wieder leeren
    M5.Display.fillRoundRect(3, 3, SIDE_W - 6, 104, 52, C_BG);
    M5.Display.fillRect(100, 3, SIDE_W - 103, 104, C_BG);
    M5.Display.fillRect(3, 60, SIDE_W - 6, 47, C_BG);
  }
  M5.Display.setTextColor(nightActive ? C_ORANGE : C_WHITE);
  M5.Display.setTextDatum(middle_center);
  M5.Display.setFont(&fonts::FreeSansBold24pt7b);
  M5.Display.drawString("PADD", SIDE_W / 2, 55);

  lcFill(M5.Display, SIDE_W + 8, 0, 20, 48, 0, C_PEACH);
  lcFill(M5.Display, SIDE_W + 36, 0, W - SIDE_W - 56, 48, 24, C_PURPLE);
  M5.Display.setTextColor(nightActive ? C_PURPLE : C_WHITE);
  M5.Display.setTextDatum(middle_left);
  uiFont(M5.Display, 18, true);
  M5.Display.drawString(title, SIDE_W + 70, 24);

  lcFill(M5.Display, 0, H - 40, SIDE_W, 40, 20, C_PURPLE);
  lcFill(M5.Display, SIDE_W + 8, H - 40, W - SIDE_W - 28, 14, 7, C_ORANGE);

  // Navigation (11 Seiten)
  buttons.clear();
  const char* labels[] = {tr("HOME"), tr("UHR"), tr("MEDIA"), tr("RADIO"), tr("WETTER"), tr("TRICORDER"), tr("ENERGIE"), tr("AUDIO"), tr("WLAN"), tr("WERKZEUGE"), tr("SYSTEM")};
  Page        pgs[]    = {PAGE_HOME, PAGE_CLOCK, PAGE_MEDIA, PAGE_RADIO, PAGE_WEATHER, PAGE_TRICORDER, PAGE_POWER, PAGE_AUDIO, PAGE_WIFI, PAGE_TOOLS, PAGE_SYSTEM};
  int         ids[]    = {ID_HOME, ID_CLOCK, ID_MEDIA, ID_RADIONAV, ID_WX, ID_TRI, ID_POWER, ID_AUDIO, ID_WIFI, ID_TOOLS, ID_SYSTEM};
  uint16_t    cols[]   = {C_ORANGE, C_BLUE, C_PURPLE, C_ORANGE, C_BLUE, C_PURPLE, C_ORANGE, C_BLUE, C_PURPLE, C_ORANGE, C_BLUE};
  bool inTools = (page == PAGE_FILES || page == PAGE_TERMINAL || page == PAGE_FILEVIEW || page == PAGE_NOTIFY || page == PAGE_NETCHK || page == PAGE_REMIND || page == PAGE_REMEDIT || page == PAGE_BAMBU || page == PAGE_NIGHT);
  for (int i = 0; i < 11; i++) {
    bool act = (pgs[i] == page) || (pgs[i] == PAGE_TOOLS && inTools) || (pgs[i] == PAGE_WIFI && page == PAGE_SONAR) || (pgs[i] == PAGE_SYSTEM && page == PAGE_SOUNDS);
    addBtn(0, 125 + i * 49, SIDE_W - 20, 44, labels[i], act ? C_PEACH : cols[i], ids[i]);
    if (act) {   // aktiven Reiter hervorheben: breiter, hell, weisser Rahmen
      int y = 125 + i * 49;
      drawPill(0, y - 3, SIDE_W, 50, C_PEACH, labels[i], 0x0001);
      M5.Display.drawRoundRect(0, y - 3, SIDE_W, 50, 25, C_WHITE);
      M5.Display.drawRoundRect(1, y - 2, SIDE_W - 2, 48, 24, C_WHITE);
      M5.Display.drawRoundRect(2, y - 1, SIDE_W - 4, 46, 23, C_WHITE);
    }
  }
}

void drawHeaderStatus() {
  if (page == PAGE_CLOCKFULL) return;
  auto dt = M5.Rtc.getDateTime();
  int year = dt.date.year;
  struct tm t = {};
  t.tm_year = year - 1900; t.tm_mon = dt.date.month - 1; t.tm_mday = dt.date.date;
  mktime(&t);
  float stardate = (year - 2000) * 1000.0f + (t.tm_yday / 365.0f) * 1000.0f;

  char buf[64];
  snprintf(buf, sizeof(buf), "SD %.1f   %02d:%02d:%02d   BAT %d%%",
           stardate, dt.time.hours, dt.time.minutes, dt.time.seconds,
           (int)M5.Power.getBatteryLevel());

  int bx = W - 480, bw = 420;
  if (nightActive) M5.Display.fillRect(bx, 4, bw, 40, C_BG);
  else M5.Display.fillRoundRect(bx, 4, bw, 40, 20, C_PURPLE);
  M5.Display.setTextColor(C_WHITE);
  M5.Display.setTextDatum(middle_center);
  uiFont(M5.Display, 12, true);
  M5.Display.drawString(buf, bx + bw / 2, 24);
}

void pushCv() { cv.pushSprite(CONT_X, CONT_Y); }

// =====================================================
//  SD / Media (MP3)
// =====================================================
std::string baseName(const std::string& p) {
  size_t i = p.find_last_of('/');
  return (i == std::string::npos) ? p : p.substr(i + 1);
}

void scanDir(const char* dirPath) {
  if (!sdfs) return;
  File dir = sdfs->open(dirPath);
  if (!dir || !dir.isDirectory()) return;
  File f = dir.openNextFile();
  while (f) {
    if (!f.isDirectory()) {
      std::string n = baseName(f.name());
      std::string low = n;
      for (auto& c : low) c = tolower(c);
      if (low.size() > 4 && low.substr(low.size() - 4) == ".mp3" && n[0] != '.') {
        std::string full = dirPath;
        if (full.back() != '/') full += '/';
        tracks.push_back(full + n);
      }
    }
    f.close();
    f = dir.openNextFile();
  }
  dir.close();
}

void scanTracks() {
  tracks.clear();
  if (!sdfs) return;
  scanDir("/music");
  if (tracks.empty()) scanDir("/");      // Notlösung: MP3s im Hauptordner
  std::sort(tracks.begin(), tracks.end());
}

// SD-Karte: erst SPI (3 Geschwindigkeiten), dann SDMMC (4-bit, 1-bit)
bool sdInit() {
  sdfs = nullptr;
  sdInfo[0] = 0;
  SPI.begin(SD_SPI_SCK_PIN, SD_SPI_MISO_PIN, SD_SPI_MOSI_PIN, SD_SPI_CS_PIN);
  const uint32_t freqs[3] = {25000000, 10000000, 4000000};
  for (int i = 0; i < 3; i++) {
    SD.end();
    if (SD.begin(SD_SPI_CS_PIN, SPI, freqs[i]) && SD.cardType() != CARD_NONE) {
      sdfs = &SD;
      snprintf(sdInfo, sizeof(sdInfo), "SPI %lu MHz, %lu MB", (unsigned long)(freqs[i] / 1000000UL),
               (unsigned long)(SD.cardSize() / (1024ULL * 1024ULL)));
      // Serial-Ausgabe deaktiviert: USB-Serial ist fuer PC-Telemetrie reserviert.
      return true;
    }
  }
  SD.end();
  SPI.end();
#if ENABLE_SDMMC
  SD_MMC.setPins(43, 44, 39, 40, 41, 42);          // CLK, CMD, D0..D3
  if (SD_MMC.begin("/sdcard", false) && SD_MMC.cardType() != CARD_NONE) {
    sdfs = &SD_MMC;
    snprintf(sdInfo, sizeof(sdInfo), "SDMMC 4-bit, %lu MB", (unsigned long)(SD_MMC.cardSize() / (1024ULL * 1024ULL)));
      // Serial-Ausgabe deaktiviert: USB-Serial ist fuer PC-Telemetrie reserviert.
    return true;
  }
  SD_MMC.end();
  SD_MMC.setPins(43, 44, 39);
  if (SD_MMC.begin("/sdcard", true) && SD_MMC.cardType() != CARD_NONE) {
    sdfs = &SD_MMC;
    snprintf(sdInfo, sizeof(sdInfo), "SDMMC 1-bit, %lu MB", (unsigned long)(SD_MMC.cardSize() / (1024ULL * 1024ULL)));
      // Serial-Ausgabe deaktiviert: USB-Serial ist fuer PC-Telemetrie reserviert.
    return true;
  }
  SD_MMC.end();
#endif
  strlcpy(sdInfo, "Weder SPI noch SDMMC lieferte eine Karte", sizeof(sdInfo));
      // Serial-Ausgabe deaktiviert: USB-Serial ist fuer PC-Telemetrie reserviert.
  return false;
}

void audioStopInternal() {
  if (mp3) { if (mp3->isRunning()) mp3->stop(); delete mp3; mp3 = nullptr; }
  if (mp3File) { delete mp3File; mp3File = nullptr; }
  if (radioBuf) { delete radioBuf; radioBuf = nullptr; }
  if (radioSrc) { delete radioSrc; radioSrc = nullptr; }
  playing = false;
}

#if ENABLE_WIFI
// Stream-Titel aus den ICY-Metadaten
static void radioMeta(void*, const char* type, bool, const char* str) {
  if (type && !strcmp(type, "StreamTitle")) strlcpy(radioTitle, str ? str : "", sizeof(radioTitle));
}

// Weiterleitungen (301/302 ...) selbst aufloesen; nur http:// wird unterstuetzt
static bool radioResolve(const char* in, char* out, size_t n) {
  strlcpy(out, in, n);
  for (int hop = 0; hop < 5; hop++) {
    if (strncmp(out, "http://", 7) != 0) return false;
    WiFiClient cl;
    HTTPClient http;
    http.setConnectTimeout(6000);
    http.setTimeout(6000);
    http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
    const char* hk[] = {"Location"};
    http.collectHeaders(hk, 1);
    if (!http.begin(cl, out)) return false;
    int code = http.GET();
    if (code == 301 || code == 302 || code == 303 || code == 307 || code == 308) {
      String loc = http.header("Location");
      http.end();
      if (!loc.length()) return false;
      strlcpy(out, loc.c_str(), n);
      continue;
    }
    http.end();
    return true;
  }
  return false;
}

static void radioFail(const char* msg) {
  strlcpy(radioMsg, msg, sizeof(radioMsg));
  radioState = 3;
}

// Startet den Radiosender radioIdx (laeuft im Audio-Task)
static void radioBegin() {
  int sl = radioIdx;
  if (sl < 0 || sl >= RADIO_N || !radio[sl].url[0]) { radioState = 0; return; }
  if (WiFi.status() != WL_CONNECTED) { radioFail("KEIN WLAN"); return; }
  radioState = 1;
  radioMsg[0] = 0;
  radioTitle[0] = 0;
  static char url[200];
  if (!radioResolve(radio[sl].url, url, sizeof(url))) { radioFail("NUR HTTP:// MOEGLICH"); return; }
  AudioFileSourceICYStream* icy = new AudioFileSourceICYStream(url);
  radioSrc = icy;
  if (!icy->isOpen()) { audioStopInternal(); radioFail("VERBINDUNG FEHLGESCHLAGEN"); return; }
  icy->RegisterMetadataCB(radioMeta, nullptr);
  radioBuf = new AudioFileSourceBuffer(icy, RADIO_BUF);
  mp3 = new AudioGeneratorMP3();
  if (mp3->begin(radioBuf, mp3Out)) { playing = true; radioState = 2; }
  else { audioStopInternal(); radioFail("KEIN MP3-STREAM"); }
}
#else
static void radioBegin() { radioState = 3; strlcpy(radioMsg, "WLAN DEAKTIVIERT", sizeof(radioMsg)); }
#endif

void audioTask(void*) {
  for (;;) {
    int cmd = audioCmd;
    if (cmd != -2) {
      audioCmd = -2;
      audioStopInternal();
      if (cmd >= 0 && cmd < (int)tracks.size() && sdfs) {
        mp3File = new AudioFileSourceFS(*sdfs, tracks[cmd].c_str());
        mp3 = new AudioGeneratorMP3();
        if (mp3->begin(mp3File, mp3Out)) { playingIdx = cmd; playing = true; }
        else { audioStopInternal(); playingIdx = -1; }
      } else if (cmd == -3) {
        playingIdx = -1;
        radioBegin();
        if (radioState == 3) radioRetryAt = 0;
      } else {
        playingIdx = -1;
      }
    }
    if (playing && mp3) {
      if (!mp3->loop()) {
        bool wasRadio = (radioSrc != nullptr);
        audioStopInternal();
        if (wasRadio) {                      // Stream abgerissen: bis zu 3 Mal neu verbinden
          if (radioIdx >= 0 && radioRetry < 3) { radioRetry++; radioState = 1; radioRetryAt = millis() + 2500; }
          else { radioFail("STREAM UNTERBROCHEN"); }
        } else {
          trackEnded = true;
        }
      }
      vTaskDelay(1);
    } else {
      if (radioState == 1 && radioIdx >= 0 && radioRetryAt && millis() >= radioRetryAt) {
        radioRetryAt = 0;
        audioCmd = -3;
      }
      vTaskDelay(pdMS_TO_TICKS(10));
    }
  }
}

void stopPlayback() { audioCmd = -1; playingIdx = -1; radioIdx = -1; radioState = 0; radioRetryAt = 0; }

bool startPlayback(int idx) {
  if (idx < 0 || idx >= (int)tracks.size()) return false;
  M5.Speaker.setVolume(255);
  radioIdx = -1; radioState = 0; radioRetryAt = 0;
  audioCmd = idx;
  playingIdx = idx;
  selTrack = idx;
  return true;
}

void drawMediaList() {
  int lx = CONT_X, lw = W - CONT_X - 190;
  M5.Display.fillRect(lx - 4, CONT_Y - 4, lw + 8, ROWS * ROW_H + 8, C_BG);
  uiFont(M5.Display, 18, false);
  M5.Display.setTextDatum(middle_left);

  eraseBtns(ID_SDRETRY, ID_SDRETRY);
  if (!sdOk) {
    M5.Display.setTextColor(C_RED);
    M5.Display.drawString(tr("SD-KARTE NICHT ERKANNT"), lx + 10, CONT_Y + 40);
    uiFont(M5.Display, 12, false);
    M5.Display.setTextColor(C_TEXT);
    M5.Display.drawString(sdInfo, lx + 10, CONT_Y + 90);
    addBtn(lx, CONT_Y + 130, 380, 70, tr("SD NEU LADEN"), C_ORANGE, ID_SDRETRY);
    return;
  }
  if (tracks.empty()) {
    M5.Display.setTextColor(C_RED);
    M5.Display.drawString(tr("SD OK - KEINE MP3 GEFUNDEN"), lx + 10, CONT_Y + 40);
    return;
  }
  for (int i = 0; i < ROWS; i++) {
    int idx = listOffset + i;
    if (idx >= (int)tracks.size()) break;
    int y = CONT_Y + i * ROW_H;
    bool sel = (idx == selTrack);
    if (sel) lcFill(M5.Display, lx, y, lw, ROW_H - 6, 20, C_PEACH);
    M5.Display.setTextColor(sel ? C_WHITE : (idx == playingIdx ? C_ORANGE : C_TEXT));
    std::string name = baseName(tracks[idx]);
    if (name.size() > 44) name = name.substr(0, 41) + "...";
    String line = String(idx + 1) + "  " + name.c_str();
    M5.Display.drawString(line, lx + 20, y + (ROW_H - 6) / 2);
  }
}

void drawNowPlaying() {
  int y = CONT_Y + ROWS * ROW_H + 10;
  M5.Display.fillRect(CONT_X, y, W - CONT_X - 20, 60, C_BG);
  uiFont(M5.Display, 18, false);
  M5.Display.setTextDatum(middle_left);
  M5.Display.setTextColor(C_ORANGE);
  String s = (playingIdx >= 0 && playingIdx < (int)tracks.size())
               ? tr("WIEDERGABE: ") + String(baseName(tracks[playingIdx]).c_str())
               : String(tr("BEREIT"));
  M5.Display.drawString(s, CONT_X + 10, y + 20);
  int bw = 300, bx = W - 20 - bw;
  M5.Display.fillRoundRect(bx, y + 40, bw, 12, 6, C_DIM);
  M5.Display.fillRoundRect(bx, y + 40, bw * volume / 255, 12, 6, C_BLUE);
}

void drawMedia() {
  drawFrame(tr("MEDIA PLAYER"));
  drawHeaderStatus();
  addBtn(W - 170, CONT_Y, 150, 80, "UP", C_PURPLE, ID_LISTUP);
  addBtn(W - 170, CONT_Y + 100, 150, 80, "DN", C_PURPLE, ID_LISTDN);
  drawMediaList();
  drawNowPlaying();
  int by = H - 125, bh = 80, bw = 180, gap = 16;
  int bx = CONT_X;
  addBtn(bx, by, bw, bh, "PREV", C_BLUE, ID_PREV);         bx += bw + gap;
  addBtn(bx, by, bw, bh, tr("PLAY/STOP"), C_ORANGE, ID_PLAY);  bx += bw + gap;
  addBtn(bx, by, bw, bh, "NEXT", C_BLUE, ID_NEXT);         bx += bw + gap;
  addBtn(bx, by, bw, bh, "VOL -", C_PEACH, ID_VOLDN);      bx += bw + gap;
  addBtn(bx, by, bw, bh, "VOL +", C_PEACH, ID_VOLUP);
  addBtn(W - 170, CONT_Y + 200, 150, 80, "RADIO", C_ORANGE, ID_RADIOPAGE);
}

// =====================================================
//  Internet-Radio (20 Favoriten)
// =====================================================
void startRadio(int slot) {
  if (slot < 0 || slot >= RADIO_N || !radio[slot].url[0]) return;
  M5.Speaker.setVolume(255);
  playingIdx = -1;
  radioIdx = slot;
  radioState = 1;
  radioRetry = 0;
  radioRetryAt = 0;
  radioMsg[0] = 0;
  radioTitle[0] = 0;
  audioCmd = -3;
}

void drawRadioStatus() {
  char b[220];
  uint16_t col = C_TEXT;
  if (radioEdit) {
    snprintf(b, sizeof(b), "%s", radioEdit ? "BEARBEITEN: PLATZ ANTIPPEN" : "");
    col = C_ORANGE;
  } else if (radioState == 1) {
    snprintf(b, sizeof(b), "VERBINDE ... %s", radioIdx >= 0 ? radio[radioIdx].name : "");
    col = C_ORANGE;
  } else if (radioState == 2) {
    snprintf(b, sizeof(b), "%s  -  %s", radioIdx >= 0 ? radio[radioIdx].name : "", radioTitle);
    col = C_PEACH;
  } else if (radioState == 3) {
    snprintf(b, sizeof(b), "FEHLER: %s", radioMsg);
    col = C_RED;
  } else {
    snprintf(b, sizeof(b), "RADIO BEREIT - PLATZ ANTIPPEN");
  }
  if (!strcmp(b, radioLast)) return;
  strlcpy(radioLast, b, sizeof(radioLast));
  M5.Display.fillRect(CONT_X, 572, 975, 40, C_BG);
  uiFont(M5.Display, 12, false);
  M5.Display.setTextColor(col);
  M5.Display.setTextDatum(middle_left);
  String t = cutUtf8(foldText(b), 96);
  M5.Display.drawString(t.c_str(), CONT_X + 6, 592);
}

// Sammelseite WERKZEUGE: Zugang zu Dateimanager und Terminal
void drawTools() {
  drawFrame(tr("WERKZEUGE"));
  drawHeaderStatus();
  const int bw = 225, bh = 140, by = CONT_Y + 30, gap = 26;
  const int by2 = by + bh + 60;
  static char nl[40];
  snprintf(nl, sizeof(nl), "%s%s", tr("MELDUNGEN"), notifUnread ? (String(" (") + String(notifUnread) + ")").c_str() : "");
  // Reihe 1
  addBtn(CONT_X, by, bw, bh, tr("DATEIEN"), C_PURPLE, ID_FILES);
  addBtn(CONT_X + (bw + gap), by, bw, bh, tr("TERMINAL"), C_ORANGE, ID_TERM);
  addBtn(CONT_X + 2 * (bw + gap), by, bw, bh, nl, notifUnread ? C_PEACH : C_BLUE, ID_NOTIF);
  addBtn(CONT_X + 3 * (bw + gap), by, bw, bh, tr("NETZWERK"), C_BLUE, ID_NETPAGE);
  // Reihe 2
  addBtn(CONT_X, by2, bw, bh, tr("ERINNERUNGEN"), C_PEACH, ID_REMPAGE);
  addBtn(CONT_X + (bw + gap), by2, bw, bh, tr("DRUCKER"), C_ORANGE, ID_BBPAGE);
  addBtn(CONT_X + 2 * (bw + gap), by2, bw, bh, tr("NACHTMODUS"), C_BLUE, ID_NIGHTPAGE);
  uiFont(M5.Display, 12, false);
  M5.Display.setTextColor(C_TEXT);
  M5.Display.setTextDatum(top_left);
  M5.Display.drawString(tr("SD-KARTE"), CONT_X + 10, by + bh + 16);
  M5.Display.drawString(tr("BEFEHLE"), CONT_X + (bw + gap) + 10, by + bh + 16);
  M5.Display.drawString(tr("VOM HANDY"), CONT_X + 2 * (bw + gap) + 10, by + bh + 16);
  M5.Display.drawString(tr("WLAN-CHECK"), CONT_X + 3 * (bw + gap) + 10, by + bh + 16);
  M5.Display.drawString(tr("TERMINE"), CONT_X + 10, by2 + bh + 16);
  M5.Display.drawString(bbLabel[0] ? bbLabel : "3D-DRUCKER", CONT_X + (bw + gap) + 10, by2 + bh + 16);
  M5.Display.drawString(tr(nightMode == 0 ? "AUS" : nightMode == 1 ? "AN" : "ZEITPLAN"), CONT_X + 2 * (bw + gap) + 10, by2 + bh + 16);
}

void drawRadio() {
  drawFrame(tr("INTERNET-RADIO"));
  drawHeaderStatus();
  static char rl[RADIO_N][40];
  const int BW = 478, BH = 40, GAP = 4, RY = CONT_Y - 6;
  for (int i = 0; i < RADIO_N; i++) {
    int col = i / 10, row = i % 10;
    int x = CONT_X + col * (BW + 12), y = RY + row * (BH + GAP);
    String nm = radio[i].url[0] ? foldText(radio[i].name) : String("-- LEER --");
    snprintf(rl[i], sizeof(rl[i]), "%02d  %s", i + 1, cutUtf8(nm, 28).c_str());
    uint16_t c = radio[i].url[0] ? (col ? C_PURPLE : C_BLUE) : C_DIM;
    if (i == radioIdx && radioState >= 1 && radioState != 3) c = C_ORANGE;
    addBtn(x, y, BW, BH, rl[i], c, ID_RADIO0 + i);
  }
  int by = 618, bh = 48, bw = 180, gap = 16, bx = CONT_X;
  addBtn(bx, by, bw, bh, "STOP", C_RED, ID_RSTOP);                          bx += bw + gap;
  addBtn(bx, by, bw, bh, "VOL -", C_PEACH, ID_VOLDN);                       bx += bw + gap;
  addBtn(bx, by, bw, bh, "VOL +", C_PEACH, ID_VOLUP);                       bx += bw + gap;
  addBtn(bx, by, bw, bh, radioEdit ? tr("FERTIG") : tr("BEARBEITEN"), radioEdit ? C_ORANGE : C_PURPLE, ID_REDIT); bx += bw + gap;
  addBtn(bx, by, bw, bh, tr("MUSIK"), C_BLUE, ID_MEDIA);
  radioLast[0] = 0;
  drawRadioStatus();
}

