// =====================================================
//  Media-Anzeige aktualisieren (Media- oder Audio-Seite)
// =====================================================
void refreshMediaUI() {
  if (page == PAGE_MEDIA) { drawMediaList(); drawNowPlaying(); }
  else if (page == PAGE_AUDIO) drawAudio();
}

// =====================================================
//  WLAN-Seite (Netz antippen -> Passwort -> verbinden)
// =====================================================
void drawWifiStatus() {
  int x = CONT_X + 430;
  M5.Display.fillRect(x, CONT_Y, W - x - 260, 78, C_BG);
  uiFont(M5.Display, 12, false);
  M5.Display.setTextDatum(middle_left);
#if ENABLE_WIFI
  char b[96];
  if (WiFi.status() == WL_CONNECTED) {
    M5.Display.setTextColor(C_BLUE);
    snprintf(b, sizeof(b), tr("VERBUNDEN: %s"), WiFi.SSID().c_str());
    String bs = b;
    while (bs.length() > 4 && M5.Display.textWidth(bs) > W - x - 270) bs = cutUtf8(bs, (int)bs.length() - 1);
    M5.Display.drawString(bs, x, CONT_Y + 22);
    M5.Display.setTextColor(C_TEXT);
    snprintf(b, sizeof(b), "IP %s   %d dBm", WiFi.localIP().toString().c_str(), (int)WiFi.RSSI());
    M5.Display.drawString(b, x, CONT_Y + 54);
  } else {
    M5.Display.setTextColor(C_ORANGE);
    M5.Display.drawString(tr("NICHT VERBUNDEN"), x, CONT_Y + 22);
    M5.Display.setTextColor(C_TEXT);
    M5.Display.drawString(wxStatus, x, CONT_Y + 54);
  }
#else
  M5.Display.setTextColor(C_RED);
  M5.Display.drawString(tr("WLAN DEAKTIVIERT (ENABLE_WIFI)"), x, CONT_Y + 30);
#endif
}

void drawWifiList() {
  eraseBtns(ID_AP0, ID_AP0 + 7);
  eraseBtns(ID_WS0, ID_WD0 + WIFI_MAXN - 1);
  M5.Display.fillRect(CONT_X - 4, CONT_Y + 90, W - CONT_X - 10, H - CONT_Y - 150, C_BG);
  M5.Display.setTextDatum(middle_left);
#if ENABLE_WIFI
  uiFont(M5.Display, 18, false);
  if (wifiSavedView) {                    // gespeicherte Netze: antippen = verbinden, LOESCHEN = vergessen
    if (wcount == 0) {
      M5.Display.setTextColor(C_RED);
      M5.Display.drawString(tr("KEINE GESPEICHERTEN NETZE"), CONT_X + 10, CONT_Y + 120);
      return;
    }
    int rw = W - CONT_X - 20;
    for (int i = 0; i < wcount; i++) {
      int y = CONT_Y + 100 + i * 52;
      bool cur = (WiFi.status() == WL_CONNECTED && WiFi.SSID() == String(wcred[i].ssid));
      lcFill(M5.Display, CONT_X, y - 4, rw - 180, 48, 24, C_DIM);
      uiFont(M5.Display, 18, false);
      M5.Display.setTextDatum(middle_left);
      M5.Display.setTextColor(cur ? C_BLUE : C_PEACH);
      String ssid = foldText(wcred[i].ssid);
      if (ssid.length() > 28) ssid = cutUtf8(ssid, 26) + "..";
      M5.Display.drawString(ssid, CONT_X + 24, y + 20);
      if (cur) {
        uiFont(M5.Display, 12, false);
        M5.Display.setTextDatum(middle_right);
        M5.Display.setTextColor(C_BLUE);
        M5.Display.drawString(tr("VERBUNDEN"), CONT_X + rw - 180 - 24, y + 20);
      }
      buttons.push_back({CONT_X, y - 4, rw - 180, 48, "", C_DIM, ID_WS0 + i});
      addBtn(CONT_X + rw - 170, y - 4, 170, 48, tr("LOESCHEN"), C_RED, ID_WD0 + i);
    }
    return;
  }
  if (!wifiScanned) {
    M5.Display.setTextColor(C_TEXT);
    M5.Display.drawString(tr("SCAN antippen, dann ein Netz auswaehlen."), CONT_X + 10, CONT_Y + 120);
    return;
  }
  if (aps.empty()) {
    M5.Display.setTextColor(C_RED);
    M5.Display.drawString(tr("KEINE NETZWERKE GEFUNDEN"), CONT_X + 10, CONT_Y + 120);
    return;
  }
  for (int i = 0; i < (int)aps.size() && i < 8; i++) {
    int y = CONT_Y + 100 + i * 52;
    int rw = W - CONT_X - 20;
    lcFill(M5.Display, CONT_X, y - 4, rw, 48, 24, C_DIM);
    uiFont(M5.Display, 18, false);
    M5.Display.setTextDatum(middle_left);
    M5.Display.setTextColor(aps[i].sec ? C_PEACH : C_ORANGE);
    String ssid = aps[i].ssid.length() ? foldText(aps[i].ssid.c_str()) : String(tr("(versteckt)"));
    if (ssid.length() > 24) ssid = cutUtf8(ssid, 22) + "..";
    M5.Display.drawString(ssid, CONT_X + 24, y + 20);
    char b[40];
    snprintf(b, sizeof(b), "%s%d dBm  CH%d  %s", wifiFind(aps[i].ssid.c_str()) >= 0 ? "* " : "", aps[i].rssi, aps[i].ch, aps[i].sec ? "SEC" : "OPEN");
    uiFont(M5.Display, 12, false);
    M5.Display.setTextDatum(middle_right);
    M5.Display.setTextColor(C_BLUE);
    M5.Display.drawString(b, CONT_X + rw - 24, y + 20);
    buttons.push_back({CONT_X, y - 4, rw, 48, "", C_DIM, ID_AP0 + i});
  }
#else
  uiFont(M5.Display, 18, false);
  M5.Display.setTextColor(C_RED);
  M5.Display.drawString(tr("WLAN-MODUL DEAKTIVIERT"), CONT_X + 10, CONT_Y + 120);
#endif
}

void doWifiScan() {
  wifiSavedView = false;
#if ENABLE_WIFI
  M5.Display.fillRect(CONT_X - 4, CONT_Y + 90, W - CONT_X - 10, 60, C_BG);
  uiFont(M5.Display, 18, false);
  M5.Display.setTextDatum(top_left);
  M5.Display.setTextColor(C_ORANGE);
  M5.Display.drawString(tr("SCANNE ..."), CONT_X + 10, CONT_Y + 110);
  WiFi.mode(WIFI_STA);
  int n = WiFi.scanNetworks();
  aps.clear();
  for (int i = 0; i < n; i++)
    aps.push_back({WiFi.SSID(i), (int)WiFi.RSSI(i), (int)WiFi.channel(i),
                   WiFi.encryptionType(i) != WIFI_AUTH_OPEN});
  WiFi.scanDelete();
  wifiScanned = true;
#endif
  drawWifiList();
}

void drawWifi() {
  drawFrame(tr("WLAN-SENSOREN"));
  drawHeaderStatus();
  addBtn(CONT_X, CONT_Y, 200, 70, tr("SCAN"), C_ORANGE, ID_WIFISCAN);
  addBtn(CONT_X + 215, CONT_Y, 200, 70, tr("SONAR"), C_BLUE, ID_SONAR);
  addBtn(W - 250, CONT_Y, 230, 70, wifiSavedView ? tr("SCAN-ERGEBNIS") : tr("GESPEICHERT"), wifiSavedView ? C_ORANGE : C_PURPLE, ID_WSAVED);
  drawWifiStatus();
  drawWifiList();
}

// =====================================================
//  WLAN-Sonar (drehender Strahl, Netze als Punkte)
// =====================================================
M5Canvas sonarCv(&M5.Display);
bool     sonarCvOk = false, sonarScanning = false;
uint32_t sonarT0 = 0, sonarScanStart = 0, sonarNextScan = 0, sonarLastFrame = 0;
float    sonarPhase = 0;
const int SONAR_D = 520;                  // Durchmesser der Radar-Flaeche

// Mischt zwei RGB565-Farben, t = 0..255 ist der Anteil von a
uint16_t blend565(uint16_t a, uint16_t b, int t) {
  int ar = (a >> 11) & 31, ag = (a >> 5) & 63, ab = a & 31;
  int br = (b >> 11) & 31, bg = (b >> 5) & 63, bb = b & 31;
  int r = (ar * t + br * (255 - t)) / 255;
  int g = (ag * t + bg * (255 - t)) / 255;
  int bl = (ab * t + bb * (255 - t)) / 255;
  return (uint16_t)((r << 11) | (g << 5) | bl);
}

// Jedes Netz hat einen festen Winkel (aus Name und Kanal), der Abstand zur Mitte kommt von der Signalstaerke
float sonarAngleOf(const String& ssid, int ch) {
  uint32_t h = 2166136261u;
  for (size_t i = 0; i < ssid.length(); i++) { h ^= (uint8_t)ssid[i]; h *= 16777619u; }
  h ^= (uint32_t)ch * 2654435761u;
  h ^= h >> 15; h *= 2246822519u; h ^= h >> 13;
  return (float)(h % 3600) * 0.1f * (float)M_PI / 180.0f;
}

void drawSonarPanel() {
  int px = CONT_X + 540, pw = W - 20 - px;
  M5.Display.fillRect(px, CONT_Y, pw, 450, C_BG);
  M5.Display.setTextDatum(top_left);
  uiFont(M5.Display, 18, true);
  M5.Display.setTextColor(C_ORANGE);
  M5.Display.drawString(tr("WLAN-SONAR"), px, CONT_Y + 4);
  uiFont(M5.Display, 12, false);
  M5.Display.setTextColor(C_TEXT);
  char b[96];
  snprintf(b, sizeof(b), "%s: %d    2,4 GHZ    %s", tr("NETZE"), (int)aps.size(), antExt ? tr("ANT EXTERN") : tr("ANT INTERN"));
  M5.Display.drawString(b, px, CONT_Y + 42);
  if (aps.empty()) {
    M5.Display.setTextColor(C_PEACH);
    M5.Display.drawString(sonarScanning ? tr("SCANNE ...") : tr("KEINE NETZE"), px, CONT_Y + 90);
    return;
  }
  for (int i = 0; i < (int)aps.size() && i < 8; i++) {
    int y = CONT_Y + 80 + i * 44;
    lcFill(M5.Display, px, y, pw, 38, 19, C_DIM);
    uiFont(M5.Display, 12, false);
    M5.Display.setTextDatum(middle_left);
    M5.Display.setTextColor(aps[i].sec ? C_PEACH : C_ORANGE);
    String s = aps[i].ssid.length() ? foldText(aps[i].ssid.c_str()) : String(tr("(versteckt)"));
    while (s.length() > 2 && M5.Display.textWidth(s) > pw - 190) s = cutUtf8(s, (int)s.length() - 1);
    M5.Display.drawString(s, px + 16, y + 19);
    char r[32];
    snprintf(r, sizeof(r), "%d dBm  CH%d", aps[i].rssi, aps[i].ch);
    M5.Display.setTextDatum(middle_right);
    M5.Display.setTextColor(C_BLUE);
    M5.Display.drawString(r, px + pw - 16, y + 19);
  }
}

// Zeichnet ein Bild des Radars (Strahl mit Nachleuchten, Ringe, Netze)
void sonarFrame() {
  uint32_t now = millis();
  if (!sonarCvOk) {
    sonarCv.setPsram(true);
    sonarCv.setColorDepth(16);
    sonarCvOk = (sonarCv.createSprite(SONAR_D, SONAR_D) != nullptr);
    if (!sonarCvOk) return;
    sonarT0 = now;
    sonarPhase = 0;
  }
  const int cx = SONAR_D / 2, cy = SONAR_D / 2, R = SONAR_D / 2 - 14;
  const float TWO_PI_F = 2.0f * (float)M_PI;
  float phase = fmodf((float)(now - sonarT0) / 4000.0f, 1.0f);      // eine Umdrehung = 4 s
  float ang = phase * TWO_PI_F;                                      // 0 = oben, im Uhrzeigersinn
  if (phase < sonarPhase && sonarPing) sfxPing();
  sonarPhase = phase;

  sonarCv.fillScreen(C_BG);

  // Nachleuchten des Strahls (aelteste Keile zuerst)
  const int SL = 28;
  const float STEP = 0.045f;
  for (int k = SL - 1; k >= 0; k--) {
    float a1 = ang - k * STEP, a0 = a1 - STEP - 0.004f;
    int t = 14 + 120 * (SL - k) / SL;
    sonarCv.fillTriangle(cx, cy, cx + (int)(R * sinf(a0)), cy - (int)(R * cosf(a0)),
                         cx + (int)(R * sinf(a1)), cy - (int)(R * cosf(a1)), blend565(C_BLUE, C_BG, t));
  }

  // Ringe und Kreuz
  uint16_t ringCol = blend565(C_PURPLE, C_BG, 150);
  for (int i = 1; i <= 4; i++) sonarCv.drawCircle(cx, cy, R * i / 4, i == 4 ? C_PURPLE : ringCol);
  sonarCv.drawLine(cx - R, cy, cx + R, cy, ringCol);
  sonarCv.drawLine(cx, cy - R, cx, cy + R, ringCol);

  // Vorderkante des Strahls
  int tx = cx + (int)(R * sinf(ang)), ty = cy - (int)(R * cosf(ang));
  sonarCv.drawLine(cx, cy, tx, ty, C_PEACH);
  sonarCv.drawLine(cx + 1, cy, tx + 1, ty, C_PEACH);

  // Netze: kurz nach dem Strahl hell, dann langsam schwaecher
  uiFont(sonarCv, 12, false);
  int n = (int)aps.size();
  if (n > 24) n = 24;
  for (int i = 0; i < n; i++) {
    float a = sonarAngleOf(aps[i].ssid, aps[i].ch);
    float q = constrain((aps[i].rssi + 95) / 65.0f, 0.0f, 1.0f);   // 0 = schwach, 1 = stark
    float r = R * (0.94f - 0.80f * q);
    int x = cx + (int)(r * sinf(a)), y = cy - (int)(r * cosf(a));
    float d = ang - a;
    while (d < 0) d += TWO_PI_F;                                    // Winkel seit der Strahl vorbeiging
    float f = 1.0f - d / TWO_PI_F;
    int t = (int)(255.0f * (0.2f + 0.8f * f * f));
    uint16_t col = blend565(aps[i].sec ? C_PEACH : C_ORANGE, C_BG, t);
    int rad = 4 + (int)(6 * q);
    sonarCv.fillCircle(x, y, rad, col);
    if (d < 0.9f) sonarCv.drawCircle(x, y, rad + 4 + (int)(d * 10), blend565(col, C_BG, 160));
    if (f > 0.55f) {
      String s = aps[i].ssid.length() ? foldText(aps[i].ssid.c_str()) : String("?");
      if (s.length() > 16) s = cutUtf8(s, 15) + "..";
      sonarCv.setTextColor(blend565(C_TEXT, C_BG, t));
      if (x > cx) { sonarCv.setTextDatum(middle_left);  sonarCv.drawString(s, x + rad + 6, y); }
      else        { sonarCv.setTextDatum(middle_right); sonarCv.drawString(s, x - rad - 6, y); }
    }
  }
  sonarCv.fillCircle(cx, cy, 5, C_ORANGE);
  sonarCv.pushSprite(CONT_X, CONT_Y);
}

void drawSonarPage() {
  drawFrame(tr("SONAR"));
  drawHeaderStatus();
  int px = CONT_X + 540;
  addBtn(px, 590, 120, 56, sonarRun ? "STOP" : "START", sonarRun ? C_ORANGE : C_BLUE, ID_SONARRUN);
  addBtn(px + 130, 590, 130, 56, sonarPing ? tr("PING AN") : tr("PING AUS"), sonarPing ? C_BLUE : C_DIM, ID_SONARPING);
  addBtn(px + 270, 590, 170, 56, antExt ? tr("ANT: EXTERN") : tr("ANT: INTERN"), antExt ? C_RED : C_PURPLE, ID_ANT);
  drawSonarPanel();
  sonarFrame();
}

// Wird in loop() aufgerufen, solange die Sonar-Seite offen ist
void sonarTick() {
  uint32_t now = millis();
  if (now - sonarLastFrame < 90) return;
  sonarLastFrame = now;
#if ENABLE_WIFI
  if (sonarRun) {
    if (!sonarScanning) {
      if (now >= sonarNextScan) {
        int r = WiFi.scanNetworks(true, true);                    // im Hintergrund suchen, der Strahl dreht weiter
        if (r == WIFI_SCAN_FAILED) sonarNextScan = now + 3000;
        else { sonarScanning = true; sonarScanStart = now; }
      }
    } else {
      int n = WiFi.scanComplete();
      if (n >= 0) {
        aps.clear();
        for (int i = 0; i < n; i++)
          aps.push_back({WiFi.SSID(i), (int)WiFi.RSSI(i), (int)WiFi.channel(i), WiFi.encryptionType(i) != WIFI_AUTH_OPEN});
        WiFi.scanDelete();
        std::sort(aps.begin(), aps.end(), [](const ApInfo& a, const ApInfo& b) { return a.rssi > b.rssi; });
        wifiScanned = true;
        sonarScanning = false;
        sonarNextScan = now + 2500;                               // kurze Pause, damit die Verbindung nicht leidet
        drawSonarPanel();
      } else if (n == WIFI_SCAN_FAILED || now - sonarScanStart > 15000) {
        WiFi.scanDelete();
        sonarScanning = false;
        sonarNextScan = now + 3000;
      }
    }
  }
#endif
  sonarFrame();
}

// Seite verlassen: Bildspeicher freigeben
void sonarLeave() {
  sonarScanning = false;
  if (sonarCvOk) { sonarCv.deleteSprite(); sonarCvOk = false; }
}

void connectWifi(const String& ssid, const String& pass) {
  strlcpy(cfgSsid, ssid.c_str(), sizeof(cfgSsid));
  strlcpy(cfgPass, pass.c_str(), sizeof(cfgPass));
  saveWifiPrefs();                       // gemerkt wird das Netz erst nach erfolgreicher Verbindung
#if ENABLE_WIFI
  WiFi.disconnect();
#endif
  setWx(tr("VERBINDE ..."));
  wxManual = false;
  wxRequest = true;
}

// =====================================================
//  Bildschirmtastatur
// =====================================================
String kbText, kbPrompt, kbTargetSsid;
bool   kbPassword = false, kbShow = false;
int    kbLayer = 0, kbMode = KB_MODE_WIFI;
Page   kbReturn = PAGE_HOME;

static const char* KROWS[3][4] = {
  {"1234567890", "qwertzuiop",  "asdfghjkl", "yxcvbnm"},
  {"1234567890", "QWERTZUIOP",  "ASDFGHJKL", "YXCVBNM"},
  {"!\"#$%&/()=", "?+-_*:;,.'", "@[]{}<>\\|", "~`^!?'\""}
};

void drawKbField() {
  lcFill(M5.Display, 20, 60, W - 40, 84, 42, C_DIM);
  uiFont(M5.Display, 18, false);
  M5.Display.setTextDatum(middle_left);
  M5.Display.setTextColor(C_PEACH);
  String shown;
  if (kbPassword && !kbShow) { for (unsigned i = 0; i < kbText.length(); i++) shown += '*'; }
  else shown = kbText;
  shown += "_";
  while (shown.length() > 1 && M5.Display.textWidth(shown) > W - 140) shown.remove(0, 1);
  M5.Display.drawString(shown, 56, 102);
}

void drawKeyboard() {
  M5.Display.fillScreen(C_BG);
  buttons.clear();

  lcFill(M5.Display, 20, 4, W - 600, 44, 22, C_ORANGE);
  uiFont(M5.Display, 12, true);
  M5.Display.setTextColor(C_WHITE);
  M5.Display.setTextDatum(middle_left);
  String pr = kbPrompt;
  if (pr.length() > 40) pr = pr.substring(0, 40);
  M5.Display.drawString(pr, 44, 26);
  drawHeaderStatus();
  drawKbField();

  static char klab[48][2];
  int kn = 0;
  const int KH = 96, P = 125, KW = 115;
  int y = 164;

  for (int r = 0; r < 3; r++) {
    const char* keys = KROWS[kbLayer][r];
    int n = strlen(keys);
    int x0 = (r == 2) ? 82 : 20;
    for (int i = 0; i < n; i++) {
      klab[kn][0] = keys[i]; klab[kn][1] = 0;
      addBtn(x0 + i * P, y, KW, KH, klab[kn], C_PEACH, KB_CHAR0 + (uint8_t)keys[i]);
      kn++;
    }
    y += 108;
  }

  addBtn(20, y, 177, KH, "SHIFT", kbLayer == 1 ? C_ORANGE : C_PURPLE, KB_SHIFT);
  const char* k3 = KROWS[kbLayer][3];
  int n3 = strlen(k3);
  for (int i = 0; i < n3; i++) {
    klab[kn][0] = k3[i]; klab[kn][1] = 0;
    addBtn(207 + i * P, y, KW, KH, klab[kn], C_PEACH, KB_CHAR0 + (uint8_t)k3[i]);
    kn++;
  }
  addBtn(207 + n3 * P, y, W - 20 - (207 + n3 * P), KH, "DEL", C_ORANGE, KB_BACK);
  y += 108;

  addBtn(20, y, 177, KH, kbLayer == 2 ? "ABC" : "?123", C_PURPLE, KB_SYM);
  addBtn(207, y, 177, KH, tr("ABBR"), C_RED, KB_CANCEL);
  addBtn(394, y, 490, KH, tr("LEERTASTE"), C_PEACH, KB_CHAR0 + ' ');
  if (kbPassword) {
    addBtn(894, y, 177, KH, kbShow ? tr("VERBERG") : tr("ZEIGEN"), C_BLUE, KB_EYE);
  } else {
    klab[kn][0] = '.'; klab[kn][1] = 0;
    addBtn(894, y, 177, KH, klab[kn], C_PEACH, KB_CHAR0 + '.');
    kn++;
  }
  addBtn(1081, y, W - 20 - 1081, KH, "OK", C_BLUE, KB_OK);
}

void kbOpen(int mode, const String& prompt, const String& pre, bool pw, Page ret) {
  kbMode = mode; kbPrompt = prompt; kbText = pre; kbPassword = pw;
  kbShow = false; kbLayer = 0; kbReturn = ret;
  page = PAGE_KEYBOARD;
  drawKeyboard();
}

void startGeoSearch(const String& q) {
  if (q.length() == 0) { page = PAGE_WEATHER; redraw(); return; }
  strlcpy(geoQuery, q.c_str(), sizeof(geoQuery));
  geoMsg[0] = 0;
  geoCount = 0;
#if ENABLE_WIFI
  geoState = 1;
  geoRequest = true;
#else
  geoState = 3;
  setGeoMsg(tr("WLAN IM SKETCH DEAKTIVIERT"));
#endif
  page = PAGE_LOCATION;
  redraw();
}

void kbFinish(bool ok) {
  if (!ok) { page = kbReturn; redraw(); return; }
  if (kbMode == KB_MODE_WIFI) {
    connectWifi(kbTargetSsid, kbText);
    page = PAGE_WIFI;
    redraw();
  } else if (kbMode == KB_MODE_FMNEW) {
    page = PAGE_FILES;
    fmDoMkdir(kbText);
    redraw();
  } else if (kbMode == KB_MODE_FMREN) {
    page = PAGE_FILES;
    fmDoRename(kbText);
    redraw();
  } else if (kbMode == KB_MODE_TERM) {
    page = PAGE_TERMINAL;
    termExec(kbText);
    redraw();
  } else if (kbMode == KB_MODE_RNAME) {
    strlcpy(radioEditName, kbText.c_str(), sizeof(radioEditName));
    kbOpen(KB_MODE_RURL, String("URL (HTTP://) PLATZ ") + String(radioEditSlot + 1), String(radio[radioEditSlot].url), false, PAGE_RADIO);
  } else if (kbMode == KB_MODE_RURL) {
    RadioSt& r = radio[radioEditSlot];
    String u = kbText; u.trim();
    if (!u.length()) { r.name[0] = 0; r.url[0] = 0; }
    else {
      strlcpy(r.url, u.c_str(), sizeof(r.url));
      if (radioEditName[0]) strlcpy(r.name, radioEditName, sizeof(r.name));
      else snprintf(r.name, sizeof(r.name), "RADIO %d", radioEditSlot + 1);
    }
    radioSaveSlot(radioEditSlot);
    page = PAGE_RADIO;
    redraw();
  } else if (kbMode == KB_MODE_NETT) {
    netEditDone(kbText);
  } else if (kbMode == KB_MODE_REMTXT) {
    remTextDone(kbText);
  } else if (kbMode == KB_MODE_BBIP || kbMode == KB_MODE_BBSN || kbMode == KB_MODE_BBCODE || kbMode == KB_MODE_BBNAME) {
    bambuEditDone(kbMode, kbText);
  } else {
    startGeoSearch(kbText);
  }
}

void kbAddChar(char c) {
  if ((int)kbText.length() < (kbMode == KB_MODE_RURL ? 160 : 63)) kbText += c;
  if (kbLayer == 1) { kbLayer = 0; drawKeyboard(); }
  else drawKbField();
}

void kbSpecial(int id) {
  switch (id) {
    case KB_BACK:   if (kbText.length()) kbText.remove(kbText.length() - 1); drawKbField(); break;
    case KB_SHIFT:  kbLayer = (kbLayer == 1) ? 0 : 1; drawKeyboard(); break;
    case KB_SYM:    kbLayer = (kbLayer == 2) ? 0 : 2; drawKeyboard(); break;
    case KB_EYE:    kbShow = !kbShow; drawKeyboard(); break;
    case KB_OK:     kbFinish(true);  break;
    case KB_CANCEL: kbFinish(false); break;
  }
}

void apTap(int i) {
  if (i < 0 || i >= (int)aps.size()) return;
  String ssid = aps[i].ssid;
  if (ssid.length() == 0) return;
  int known = wifiFind(ssid.c_str());
  if (known >= 0) {                       // schon gespeichert: ohne Passwort verbinden
    connectWifi(ssid, String(wcred[known].pass));
    drawWifiStatus();
    return;
  }
  if (aps[i].sec) {
    kbTargetSsid = ssid;
    kbOpen(KB_MODE_WIFI, tr("PASSWORT: ") + foldText(ssid.c_str()), "", true, PAGE_WIFI);
  } else {
    connectWifi(ssid, "");
    drawWifiStatus();
  }
}

void radioSlotTap(int i) {
  if (i < 0 || i >= RADIO_N) return;
  if (radioEdit) {
    radioEditSlot = i;
    kbOpen(KB_MODE_RNAME, String("NAME PLATZ ") + String(i + 1), String(radio[i].name), false, PAGE_RADIO);
  } else if (radio[i].url[0]) {
    startRadio(i);
    redraw();
  } else {
    pendingError = true;
  }
}

// =====================================================
//  Ortssuche
// =====================================================
void drawLocation() {
  drawFrame(tr("ORT SUCHEN"));
  drawHeaderStatus();
  uiFont(M5.Display, 18, false);
  M5.Display.setTextDatum(middle_left);

  static char glab[5][96];
  if (geoState == 1) {
    M5.Display.setTextColor(C_ORANGE);
    M5.Display.drawString(tr("SUCHE ..."), CONT_X + 10, CONT_Y + 40);
  } else if (geoState == 3) {
    M5.Display.setTextColor(C_RED);
    M5.Display.drawString(geoMsg, CONT_X + 10, CONT_Y + 40);
  } else if (geoState == 2) {
    for (int i = 0; i < geoCount && i < 5; i++) {
      String l = String(geoRes[i].name);
      if (geoRes[i].admin[0])   l += ", " + String(geoRes[i].admin);
      if (geoRes[i].country[0]) l += " (" + String(geoRes[i].country) + ")";
      l.toUpperCase();
      if (l.length() > 40) l = cutUtf8(l, 38) + "..";
      strlcpy(glab[i], l.c_str(), sizeof(glab[i]));
      addBtn(CONT_X, CONT_Y + i * 90, W - CONT_X - 20, 76, glab[i], C_PEACH, ID_GEO0 + i);
    }
  }
  addBtn(CONT_X, H - 120, 300, 70, tr("NEUE SUCHE"), C_ORANGE, ID_LOCNEW);
  addBtn(CONT_X + 320, H - 120, 300, 70, tr("ZURUECK"), C_BLUE, ID_LOCBACK);
}

void geoPick(int i) {
  if (i < 0 || i >= geoCount) return;
  String n = String(geoRes[i].name);
  n.toUpperCase();
  n = cutUtf8(n, 22);
  strlcpy(locName, n.c_str(), sizeof(locName));
  snprintf(locLat, sizeof(locLat), "%.4f", geoRes[i].lat);
  snprintf(locLon, sizeof(locLon), "%.4f", geoRes[i].lon);
  saveLocPrefs();
  wx.valid = false;
  setWx(tr("AKTUALISIERE ..."));
  wxManual = false;
  wxRequest = true;
  page = PAGE_WEATHER;
  redraw();
}

