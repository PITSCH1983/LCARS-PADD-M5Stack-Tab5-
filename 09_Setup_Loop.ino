// =====================================================
//  Arduino
// =====================================================
// Startprotokoll auf der SD-Karte: Datum, Firmware, Neustartgrund, Speicher-Tiefstand des vorigen Laufs
void bootLog() {
  if (!sdOk || !sdfs) return;
  File f = sdfs->open("/padd_log.txt", FILE_APPEND);
  if (!f) return;
  auto dt = M5.Rtc.getDateTime();
  f.printf("%04d-%02d-%02d %02d:%02d  %s  start=%s  prevMinFree=%uKB\n", dt.date.year, dt.date.month, dt.date.date,
           dt.time.hours, dt.time.minutes, FW_VERSION, resetReasonText(), (unsigned)prevMinHeapKB);
  f.close();
}

// Merkt sich den Speicher-Tiefstand fuer den naechsten Start
void saveMinHeap() {
  static uint32_t lastSaved = 0xFFFFFFFFUL;
  uint32_t m = heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL) / 1024;
  if (m == lastSaved) return;
  lastSaved = m;
  prefs.begin("padd", false);
  prefs.putUInt("minheap", m);
  prefs.end();
}

void setup() {
  // Internes RAM schonen: Anforderungen ab 1 KB landen im PSRAM. Das interne RAM
  // bleibt so fuer WLAN, TLS-Verschluesselung und DMA frei (siehe Absturzbericht "esp-aes ... allocate").
  heap_caps_malloc_extmem_enable(1024);
  sndStartup = allocSnd(6400);
  sndChirp = allocSnd(2400);
  seqBuf[0] = allocSnd(8000);
  seqBuf[1] = allocSnd(8000);

  auto cfg = M5.config();
  M5.begin(cfg);

  landscapeRot = 1;
  M5.Display.setRotation(landscapeRot);
  if (M5.Display.width() < M5.Display.height()) landscapeRot = 3;
  flippedRot = (landscapeRot == 1) ? 3 : 1;
  M5.Display.setRotation(landscapeRot);
  W = M5.Display.width();
  H = M5.Display.height();
  M5.Display.setBrightness(effBright());

  applyTheme();

  CW = W - CONT_X - 20;
  CH = H - CONT_Y - 60;
  cv.setPsram(true);
  cv.setColorDepth(16);
  cv.createSprite(CW, CH);

  M5.Speaker.setVolume(255);

  Serial.begin(115200);
  loadPrefs();
  radioLoad();
  extrasLoad();
  bambuLoad();
  screenFlip = constrain(screenFlip, 0, 1);
  applyRotation();
  spkApply();
  audioReinit();                           // nach Upload-Neustart bleibt der Ton sonst manchmal stumm
  antApply();                              // vor dem WLAN-Start, damit die richtige Antenne gewaehlt ist
  themeIndex = constrain(themeIndex, 0, 2);
  musicVolume = constrain(musicVolume, 0, 255);
  systemVolume = constrain(systemVolume, 0, 255);
  soundProfile = constrain(soundProfile, 0, 3);
  lang = constrain(lang, 0, 2);
  volume = musicVolume;
  applyTheme();
  setWx(tr("WARTE AUF WLAN ..."));
  termAdd("PADD terminal ready - type 'help'");
  sdOk = sdInit();
  if (sdOk) { scanTracks(); loadSoundPack(); }
  RedAlert::begin(sdfs, alertEnded, alertStarted);
  applyAlertTone();                        // gewaehlter Alarmton (auch ohne SD-Karte, z.B. eingebauter Ton)
  bootLog();

  mp3Out = new AudioOutputM5Speaker(&M5.Speaker, 0);
  // Auch der Radio-/Musik-Stapel liegt im PSRAM -> Radio und Drucker-Anzeige gleichzeitig moeglich
  if (xTaskCreatePinnedToCoreWithCaps(audioTask, "audio", 16384, nullptr, 3, nullptr, 0, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) != pdPASS)
    xTaskCreatePinnedToCore(audioTask, "audio", 16384, nullptr, 3, nullptr, 0);

  samplePower();

  // PADD-Sounds erzeugen
  makeSweep(sndStartup, 6400, 500.0f, 2400.0f);
  makeSweep(sndChirp, 2400, 1200.0f, 2300.0f);

#if ENABLE_WIFI
  xTaskCreatePinnedToCore(weatherTask, "weather", 20480, nullptr, 2, nullptr, 0);
  xTaskCreatePinnedToCore(extrasTask, "extras", 12288, nullptr, 1, nullptr, 0);
  // Stapelspeicher dieser Aufgabe in den grossen PSRAM legen (spart internen Speicher fuer die Verschluesselung)
  if (xTaskCreatePinnedToCoreWithCaps(bambuTask, "bambu", 16384, nullptr, 1, nullptr, 0, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) != pdPASS)
    xTaskCreatePinnedToCore(bambuTask, "bambu", 16384, nullptr, 1, nullptr, 0);
#endif

  lastActivity = millis();
  redraw();
  sfxStartup();
}

// ---------- Interne Lautsprecher (Verstaerker-Freigabe am I/O-Baustein PI4IOE5V6408, Adresse 0x43) ----------
// Pin 1 (Ausgang) = Lautsprecher an/aus, Pin 7 (Eingang) = Kopfhoerer erkannt
static const uint8_t SPK_IO_ADDR = 0x43;

bool spkHeadphoneRaw() {
  return ((M5.In_I2C.readRegister8(SPK_IO_ADDR, 0x0F, 400000) >> 7) & 1) != 0;
}
bool spkHeadphone() { return spkHeadphoneRaw() != spkInv; }

void spkApply() {
  bool wantOn = (spkMode == 0) || (spkMode == 2 && !spkHeadphone());
  uint8_t out = M5.In_I2C.readRegister8(SPK_IO_ADDR, 0x05, 400000);
  if (out == 0x00 || out == 0xFF) return;                 // Lesefehler: nichts schreiben (andere Pins nicht stoeren)
  bool isOn = (out & 0x02) != 0;
  if (isOn == wantOn) return;
  out = wantOn ? (uint8_t)(out | 0x02) : (uint8_t)(out & ~0x02);
  M5.In_I2C.writeRegister8(SPK_IO_ADDR, 0x05, out, 400000);
}

// WLAN-Antenne umschalten: Pin P0 desselben I/O-Bausteins (0x43), LOW = intern, HIGH = extern (MMCX-Buchse)
void antApply() {
  uint8_t out = M5.In_I2C.readRegister8(SPK_IO_ADDR, 0x05, 400000);
  if (out == 0x00 || out == 0xFF) return;                 // Lesefehler: nichts schreiben (andere Pins nicht stoeren)
  bool isExt = (out & 0x01) != 0;
  if (isExt == (antExt != 0)) return;
  out = antExt ? (uint8_t)(out | 0x01) : (uint8_t)(out & ~0x01);
  M5.In_I2C.writeRegister8(SPK_IO_ADDR, 0x05, out, 400000);
}

// Audio-Baustein neu starten (Diagnose: "audio fix" half im stummen Zustand)
void audioReinit() {
  M5.Speaker.end();
  delay(100);
  M5.Speaker.begin();
  M5.Speaker.setVolume(255);
}

void spkTick() {
  static uint32_t last = 0;
  static uint8_t reinits = 0;
  uint32_t now = millis();
  if (now - last < 500) return;
  last = now;
  // Zusaetzlich 3 s und 8 s nach dem Start, nur wenn gerade nichts abgespielt wird
  if ((reinits == 0 && now > 3000) || (reinits == 1 && now > 8000)) {
    if (!M5.Speaker.isPlaying(0) && !M5.Speaker.isPlaying(1) && !M5.Speaker.isPlaying(2) && playingIdx < 0) {
      audioReinit();
      reinits++;
    }
  }
  spkApply();
}

// Lagesensor: Bild automatisch drehen (AUTO) und Schoner beim Hochnehmen beenden
void imuTick() {
  static uint32_t last = 0, stableSince = 0;
  static float prevMag = 1.0f;
  static int pendFlip = -1;
  uint32_t now = millis();
  if (now - last < 100) return;
  last = now;
  if (rotMode != 2 && !wakeMotion) return;
  if (!M5.Imu.isEnabled()) return;
  M5.Imu.update();
  auto d = M5.Imu.getImuData();
  float a[3] = {d.accel.x, d.accel.y, d.accel.z};
  float mag = sqrtf(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]);
  bool moved = fabsf(mag - prevMag) > 0.30f;
  prevMag = mag;

  if (wakeMotion && moved) {
    lastActivity = now;
    if (ssActive) { ssWake(); switchPage(ssPrev); return; }
  }

  if (rotMode != 2 || page == PAGE_KEYBOARD || micMode) return;
  if (imuAxis < 0) {
    // Kalibrieren, sobald das PADD aufrecht steht (Schwerkraft liegt in der Bildebene).
    // Die aktuelle Bildlage gilt dabei als die richtige.
    float ax = fabsf(a[0]), ay = fabsf(a[1]), az = fabsf(a[2]);
    if (az < 0.6f && fmaxf(ax, ay) > 0.7f) {
      imuAxis = (ax > ay) ? 0 : 1;
      imuSign = (a[imuAxis] > 0) ? 1 : -1;
      imuFlip0 = screenFlip;
      saveUiPrefs();
    }
    return;
  }
  float v = a[imuAxis] * imuSign;
  int want = screenFlip;
  if (v > 0.65f) want = imuFlip0;
  else if (v < -0.65f) want = imuFlip0 ? 0 : 1;
  if (want != screenFlip) {
    if (pendFlip != want) { pendFlip = want; stableSince = now; }
    else if (now - stableSince > 700) {
      pendFlip = -1;
      screenFlip = want;
      applyRotation();
      redraw();
    }
  } else {
    pendFlip = -1;
  }
}

// Bildschirmschoner: nach einer Weile ohne Bedienung Vollbild-Uhr, abgedunkelt (nachts dunkler)
void ssTick() {
  if (ssMode == 0 || ssActive) return;
  if (page == PAGE_KEYBOARD || micMode || tmRinging || alRadioOn || RedAlert::isActive()) { lastActivity = millis(); return; }
  static const uint32_t lim[4] = {0, 60000UL, 300000UL, 900000UL};
  if (millis() - lastActivity < lim[ssMode]) return;
  ssActive = true;
  ssPrev = page;
  int hour = M5.Rtc.getDateTime().time.hours;
  int lvl = (hour >= 22 || hour < 6) ? 8 : 40;
  M5.Display.setBrightness(min(effBright(), lvl));
  if (page != PAGE_CLOCKFULL) switchPage(PAGE_CLOCKFULL);
}

#if ENABLE_WIFI && ENABLE_OTA
// Fortschrittsanzeige beim Update ueber WLAN
static void otaScreen(const char* msg, int pct) {
  auto& d = M5.Display;
  d.startWrite();
  d.fillScreen(TFT_BLACK);
  uiFont(d, 24, true);
  d.setTextDatum(middle_center);
  d.setTextColor(C_ORANGE);
  d.drawString("FIRMWARE UPDATE", W / 2, H / 2 - 90);
  d.setTextColor(C_PEACH);
  d.drawString(msg, W / 2, H / 2 - 30);
  if (pct >= 0) {
    int bw = W * 2 / 3, bx = (W - bw) / 2, by = H / 2 + 30;
    d.drawRect(bx, by, bw, 36, C_ORANGE);
    d.fillRect(bx + 4, by + 4, (bw - 8) * pct / 100, 28, C_ORANGE);
  }
  d.endWrite();
}

// Startet den WLAN-Update-Dienst, sobald das WLAN verbunden ist
void otaTick() {
  if (!otaStarted && WiFi.status() == WL_CONNECTED) {
    ArduinoOTA.setHostname(OTA_HOSTNAME);
    if (strlen(OTA_PASSWORD) > 0) ArduinoOTA.setPassword(OTA_PASSWORD);
    ArduinoOTA.onStart([]() {
      stopPlayback();
      if (micMode) { micStop(); micMode = false; }
      ssActive = false;
      M5.Display.setBrightness(255);
      otaScreen("UPDATE ...", 0);
    });
    ArduinoOTA.onProgress([](unsigned int p, unsigned int total) {
      static int last = -1;
      int pct = total ? (int)((uint64_t)p * 100 / total) : 0;
      if (pct != last) { last = pct; otaScreen("UPLOAD", pct); }
    });
    ArduinoOTA.onEnd([]() { otaScreen("FERTIG - NEUSTART", 100); });
    ArduinoOTA.onError([](ota_error_t e) {
      char b[32];
      snprintf(b, sizeof(b), "FEHLER %d", (int)e);
      otaScreen(b, -1);
      delay(3000);
      M5.Display.setBrightness(effBright());
      redraw();
    });
    ArduinoOTA.begin();
    otaStarted = true;
  }
  if (otaStarted) ArduinoOTA.handle();
}
#endif

// =====================================================
//  Meldungen vom Smartphone
// =====================================================
void notifPush(const String& app, const String& title, const String& text) {
  for (int k = NOTIF_N - 1; k > 0; k--) notif[k] = notif[k - 1];
  memset(&notif[0], 0, sizeof(NotifSt));
  strlcpy(notif[0].app,   cutUtf8(foldText(app.c_str()),   (int)sizeof(notif[0].app) - 1).c_str(),   sizeof(notif[0].app));
  strlcpy(notif[0].title, cutUtf8(foldText(title.c_str()), (int)sizeof(notif[0].title) - 1).c_str(), sizeof(notif[0].title));
  strlcpy(notif[0].text,  cutUtf8(foldText(text.c_str()),  (int)sizeof(notif[0].text) - 1).c_str(),  sizeof(notif[0].text));
  time_t now = time(nullptr);
  if (now > 1700000000) {
    tm lt; localtime_r(&now, &lt);
    snprintf(notif[0].tm, sizeof(notif[0].tm), "%02d:%02d", lt.tm_hour, lt.tm_min);
  } else {
    strlcpy(notif[0].tm, "--:--", sizeof(notif[0].tm));
  }
  if (notifCount < NOTIF_N) notifCount++;
  notifUnread++;
  notifNew = true;
}

// nimmt aus 'rest' so viel Text, wie in maxW Pixel passt
static String notifFit(String& rest, int maxW) {
  String line = rest;
  while (line.length() > 1 && M5.Display.textWidth(line) > maxW) line = cutUtf8(line, (int)line.length() - 1);
  rest = rest.substring(line.length());
  rest.trim();
  return line;
}

void drawNotifBanner(const NotifSt& n) {
  const int w = W - 80, h = 150, x = 40, y = H - h - 24;
  M5.Display.fillRoundRect(x - 8, y - 8, w + 16, h + 16, 34, C_BG);
  lcFill(M5.Display, x, y, w, h, 30, C_ORANGE);
  M5.Display.fillRoundRect(x + 230, y + 10, w - 240, h - 20, 22, C_BG);
  M5.Display.setTextDatum(middle_left);
  uiFont(M5.Display, 12, true);
  M5.Display.setTextColor(nightActive ? C_ORANGE : C_BG);
  M5.Display.drawString(tr("MELDUNG"), x + 28, y + 34);
  M5.Display.drawString(n.tm, x + 28, y + 112);
  uiFont(M5.Display, 18, true);
  String ap = String(n.app);
  while (ap.length() > 1 && M5.Display.textWidth(ap) > 180) ap = cutUtf8(ap, (int)ap.length() - 1);
  M5.Display.drawString(ap, x + 28, y + 72);
  const int tx = x + 262, mw = w - 240 - 56;
  uiFont(M5.Display, 18, true);
  M5.Display.setTextColor(C_PEACH);
  String ti = String(n.title);
  while (ti.length() > 1 && M5.Display.textWidth(ti) > mw) ti = cutUtf8(ti, (int)ti.length() - 1);
  M5.Display.drawString(ti, tx, y + 36);
  uiFont(M5.Display, 18, false);
  M5.Display.setTextColor(C_TEXT);
  String rest = String(n.text);
  String l1 = notifFit(rest, mw);
  String l2 = notifFit(rest, mw);
  if (rest.length()) l2 = cutUtf8(l2, (int)l2.length() - 2) + "..";
  M5.Display.drawString(l1, tx, y + 78);
  M5.Display.drawString(l2, tx, y + 114);
}

void notifDismiss() {
  notifShown = false;
  redraw();
}

// Neue Meldung: Popup mit Ton, schliesst nach 9 s oder per Tipp
void notifTick() {
  uint32_t now = millis();
  if (notifShown && now - notifShownMs > 9000UL) notifDismiss();
  if (!notifNew) return;
  notifNew = false;
  if (page == PAGE_KEYBOARD || micMode || RedAlert::isActive() || tmRinging) return;   // nur in der Liste merken
  if (ssActive) { ssWake(); switchPage(ssPrev); }
  lastActivity = now;
  {
    String a = String(notif[0].app);
    a.toLowerCase();
    if (a.startsWith("tuerklingel") || a.startsWith("t\xc3\xbcrklingel") || a.startsWith("doorbell")) sfxDoorbell();
    else sfxNotify();
  }
  drawNotifBanner(notif[0]);
  notifShown = true;
  notifShownMs = now;
}

void drawNotifyList() {
  drawFrame(tr("MELDUNGEN"));
  drawHeaderStatus();
  notifUnread = 0;
  M5.Display.setTextDatum(middle_left);
  if (notifCount == 0) {
    uiFont(M5.Display, 18, false);
    M5.Display.setTextColor(C_TEXT);
    M5.Display.drawString(tr("KEINE MELDUNGEN"), CONT_X + 10, CONT_Y + 40);
  }
  for (int i = 0; i < notifCount; i++) {
    int y = CONT_Y - 6 + i * 56;
    const NotifSt& n = notif[i];
    lcFill(M5.Display, CONT_X, y, 975, 50, 25, C_DIM);
    uiFont(M5.Display, 12, false);
    M5.Display.setTextDatum(middle_left);
    M5.Display.setTextColor(C_ORANGE);
    String left = String(n.tm) + "  " + n.app;
    while (left.length() > 1 && M5.Display.textWidth(left) > 190) left = cutUtf8(left, (int)left.length() - 1);
    M5.Display.drawString(left, CONT_X + 24, y + 26);
    uiFont(M5.Display, 18, false);
    M5.Display.setTextColor(C_PEACH);
    String main = String(n.title);
    if (main.length() && n.text[0]) main += " - ";
    main += n.text;
    while (main.length() > 1 && M5.Display.textWidth(main) > 720) main = cutUtf8(main, (int)main.length() - 1);
    M5.Display.drawString(main, CONT_X + 230, y + 26);
    buttons.push_back({CONT_X, y, 975, 50, "", C_DIM, ID_NT0 + i});
  }
  addBtn(CONT_X, 618, 300, 48, tr("ALLE LOESCHEN"), C_RED, ID_NTCLEAR);
  addBtn(CONT_X + 330, 618, 300, 48, tr("ZURUECK"), C_BLUE, ID_TOOLS);
}

#if ENABLE_WIFI
// ---------- Webseite zum Bearbeiten der Radio-Favoriten (Browser: http://tab5-padd.local oder IP) ----------
static WebServer* webSrv = nullptr;

static String htmlEsc(const char* s) {
  String o;
  for (; *s; s++) {
    switch (*s) {
      case '&': o += "&amp;"; break;
      case '<': o += "&lt;"; break;
      case '>': o += "&gt;"; break;
      case '"': o += "&quot;"; break;
      default:  o += *s;
    }
  }
  return o;
}

static bool webAuth() {
  if (webSrv->authenticate("padd", WEB_PASSWORD)) return true;
  webSrv->requestAuthentication();
  return false;
}

static void webRedirect() {
  webSrv->sendHeader("Location", "/");
  webSrv->send(303, "text/plain", "");
}

static void webRoot() {
  if (!webAuth()) return;
  String p;
  p.reserve(16000);
  p += F("<!doctype html><html lang=de><head><meta charset=utf-8>"
         "<meta name=viewport content='width=device-width,initial-scale=1'><title>PADD Radio</title><style>"
         "body{background:#000;color:#f90;font-family:Arial,sans-serif;margin:12px}"
         "h1{font-size:22px;background:#f90;color:#000;border-radius:0 24px 24px 0;padding:8px 18px;margin:0 0 12px}"
         "table{width:100%;border-collapse:collapse}td{padding:3px}"
         "input{width:100%;box-sizing:border-box;background:#111;color:#fc9;border:1px solid #96c;border-radius:8px;padding:8px;font-size:15px}"
         "td:first-child{width:28px;color:#c9c}td:last-child{width:44px;text-align:center}"
         "a.b,button{display:inline-block;background:#f90;color:#000;border:0;border-radius:18px;padding:9px 18px;font-size:15px;text-decoration:none;margin:4px 6px 4px 0}"
         "a.s{background:#c33;color:#fff}p{color:#fc9}small{color:#96c}</style></head><body>"
         "<h1>PADD &ndash; INTERNET-RADIO</h1>");
  if (webSrv->hasArg("ok")) p += F("<p><b>Gespeichert.</b></p>");
  if (radioState == 2 && radioIdx >= 0) {
    p += "<p>Spielt: " + htmlEsc(radio[radioIdx].name) + " &ndash; " + htmlEsc(radioTitle) + "</p>";
  }
  p += F("<form method=post action=/save><table>");
  for (int i = 0; i < RADIO_N; i++) {
    p += "<tr><td>" + String(i + 1) + "</td><td><input name=n" + String(i) + " maxlength=27 placeholder='Name' value=\"" + htmlEsc(radio[i].name) +
         "\"></td><td><input name=u" + String(i) + " maxlength=167 placeholder='http://...' value=\"" + htmlEsc(radio[i].url) +
         "\"></td><td><a class=b href='/play?n=" + String(i) + "'>&#9654;</a></td></tr>";
  }
  p += F("</table><button type=submit>SPEICHERN</button><a class='b s' href=/stop>STOP</a></form>"
         "<p><small>Nur <b>http://</b>-Adressen mit <b>MP3</b>-Stream. Leere Adresse = Platz l&ouml;schen.</small></p></body></html>");
  webSrv->send(200, "text/html; charset=utf-8", p);
}

static void webSave() {
  if (!webAuth()) return;
  for (int i = 0; i < RADIO_N; i++) {
    String n = webSrv->arg(String("n") + i); n.trim();
    String u = webSrv->arg(String("u") + i); u.trim();
    if (!u.length()) { radio[i].name[0] = 0; radio[i].url[0] = 0; continue; }
    if (!n.length()) n = String("RADIO ") + String(i + 1);
    strlcpy(radio[i].name, n.c_str(), sizeof(radio[i].name));
    strlcpy(radio[i].url, u.c_str(), sizeof(radio[i].url));
  }
  radioSaveAll();
  if (page == PAGE_RADIO) redraw();
  webSrv->sendHeader("Location", "/?ok=1");
  webSrv->send(303, "text/plain", "");
}

static void webPlay() {
  if (!webAuth()) return;
  int n = webSrv->arg("n").toInt();
  if (n >= 0 && n < RADIO_N && radio[n].url[0]) { startRadio(n); if (page == PAGE_RADIO) redraw(); }
  webRedirect();
}

// Meldung vom Handy: /notify?key=...&app=...&title=...&text=...  (GET oder POST)
static void webNotify() {
  if (webSrv->arg("key") != NOTIFY_KEY) { webSrv->send(403, "text/plain", "forbidden"); return; }
  String app = webSrv->arg("app"), title = webSrv->arg("title"), text = webSrv->arg("text");
  if (!app.length() && !title.length() && !text.length()) { webSrv->send(400, "text/plain", "empty"); return; }
  notifPush(app, title, text);
  webSrv->send(200, "text/plain", "OK");
}

static void webStop() {
  if (!webAuth()) return;
  stopPlayback();
  if (page == PAGE_RADIO) redraw();
  webRedirect();
}

// Startet die Webseite, sobald das WLAN verbunden ist
void webTick() {
  if (!webSrv && WiFi.status() == WL_CONNECTED) {
    webSrv = new WebServer(80);
    webSrv->on("/", HTTP_GET, webRoot);
    webSrv->on("/save", HTTP_POST, webSave);
    webSrv->on("/play", HTTP_GET, webPlay);
    webSrv->on("/stop", HTTP_GET, webStop);
    webSrv->on("/notify", HTTP_ANY, webNotify);
    webSrv->begin();
  }
  if (webSrv) webSrv->handleClient();
}
#endif

// Ist das WLAN weg (z. B. Wechsel von daheim zum Hotspot), wird nach einer Weile ein bekanntes Netz gesucht
void wifiWatch() {
#if ENABLE_WIFI
  static uint32_t downSince = 0, lastTry = 0;
  uint32_t now = millis();
  if (WiFi.status() == WL_CONNECTED) { downSince = 0; return; }
  if (!downSince) { downSince = now; return; }
  if (wcount == 0 || wifiRequest || wxRequest) return;
  if (now - downSince < 30000UL || now - lastTry < 60000UL) return;
  lastTry = now;
  wifiRequest = true;
#endif
}

void loop() {
  M5.update();
  if (RedAlert::loop()) { delay(5); return; }   // Alarm aktiv: alles andere pausieren
  alarmTick();
  readPcSerial();
  uint32_t now = millis();

  auto t = M5.Touch.getDetail();
  if (t.isPressed()) lastActivity = now;
  if (notifShown) {
    if (t.wasPressed()) notifDismiss();       // Meldung wegtippen (Tipp wird nicht weitergegeben)
  } else if (page == PAGE_SYSTEM && !ssActive) {
    // SYSTEM-Reiter: Wischen scrollt, kurzes Tippen loest die Taste beim Loslassen aus
    static bool sTouch = false, sDrag = false;
    static int sX0 = 0, sY0 = 0, sScroll0 = 0;
    static uint32_t sLastDraw = 0;
    if (t.wasPressed()) { sTouch = true; sDrag = false; sX0 = t.x; sY0 = t.y; sScroll0 = sysScroll; }
    if (sTouch && (t.isPressed() || t.wasReleased())) {
      int dy = t.y - sY0;
      if (!sDrag && abs(dy) > 14) sDrag = true;
      if (sDrag) {
        int ns = constrain(sScroll0 - dy, 0, sysMax);
        if (ns != sysScroll && (t.wasReleased() || now - sLastDraw > 50)) {
          sysScroll = ns; sLastDraw = now; drawSystemBody();
        }
      }
    }
    if (sTouch && t.wasReleased()) {
      if (!sDrag) handleTouch(sX0, sY0);
      sTouch = false;
    }
  } else if (t.wasPressed()) {
    handleTouch(t.x, t.y);
  }
  imuTick();
  spkTick();
  notifTick();
  toneTick();
  extrasTick();
  wifiWatch();
  ssTick();
#if ENABLE_WIFI
  #if ENABLE_OTA
  otaTick();
  #endif
  webTick();          // Radio-Webseite und /notify (unabhaengig vom Update ueber WLAN)
#endif
  static uint32_t lastHeapSave = 0;
  if (now - lastHeapSave > 300000UL) { lastHeapSave = now; saveMinHeap(); }

  // MP3: nächster Titel
  if (trackEnded) {
    trackEnded = false;
    int next = playingIdx + 1;
    if (next < (int)tracks.size()) {
      startPlayback(next);
      if (selTrack >= listOffset + ROWS) listOffset = selTrack - ROWS + 1;
    } else {
      playingIdx = -1;
    }
    if (page == PAGE_MEDIA) { refreshMediaUI(); }
  }

  // Live-Seiten (solange eine Meldung angezeigt wird, nichts darueberzeichnen)
  if (notifShown) {
    if (page == PAGE_AUDIO && micMode) micUpdate();
  } else if (page == PAGE_AUDIO) {
    if (micMode) {
      micUpdate();
      if (newMic && now - lastDyn > 40) { newMic = false; lastDyn = now; drawAudio(); }
    } else if (now - lastDyn > 40) {
      lastDyn = now; musicAnalyze(); drawAudio();
    }
  } else if (page == PAGE_TRICORDER && now - lastDyn > 60) {
    lastDyn = now; drawTricorder();
  } else if (page == PAGE_POWER && now - lastDyn > 1000) {
    lastDyn = now; drawPower();
  } else if (page == PAGE_WIFI && now - lastDyn > 1000) {
    lastDyn = now; drawWifiStatus();
  } else if (page == PAGE_PC && now - lastDyn > 1000) {
    lastDyn = now; drawPcStatus();
  } else if ((page == PAGE_CLOCK || page == PAGE_CLOCKFULL) && now - lastDyn > 200) {
    lastDyn = now; drawClock();
  } else if (page == PAGE_RADIO && now - lastDyn > 500) {
    lastDyn = now; drawRadioStatus();
  } else if (page == PAGE_SONAR) {
    sonarTick();
  } else if (page == PAGE_ALARM && (tmRunning || tmRinging || sleepActive()) && now - lastDyn > 500) {
    lastDyn = now; drawAlarmBody();
  }

  if (geoChanged) { geoChanged = false; if (page == PAGE_LOCATION) drawLocation(); }

  // Wetter-Ergebnis vom Hintergrund-Task
  if (wxChanged) {
    wxChanged = false;
    if (wxFail) termPrintf("!weather: %s", wxStatus); else termPrintf("weather updated (%s)", wx.updated);
    if (wxManual) {
      wxManual = false;
      if (wxFail) sfxError(); else sfxChirp();
    }
    if (page == PAGE_WEATHER) drawWeather();
  }

  // Uhr per NTP stellen
  if (ntpReady) {
    ntpReady = false;
    m5::rtc_datetime_t dt;
    dt.date.year  = ntpTm.tm_year + 1900;
    dt.date.month = ntpTm.tm_mon + 1;
    dt.date.date  = ntpTm.tm_mday;
    dt.time.hours   = ntpTm.tm_hour;
    dt.time.minutes = ntpTm.tm_min;
    dt.time.seconds = ntpTm.tm_sec;
    M5.Rtc.setDateTime(dt);
    drawHeaderStatus();
    if (page == PAGE_CLOCK || page == PAGE_CLOCKFULL) clkLastSec = -1;
  }

  // Ergebnis des Zeitabgleichs (Knopf auf der UHR-Seite)
  if (timeChanged) {
    timeChanged = false;
    if (timeState == 2) sfxChirp(); else if (timeState == 3) sfxError();
    if (page == PAGE_CLOCK) { clkLastSec = -1; drawClock(); }
  }

  // Energie-Verlauf sammeln (1x pro Sekunde)
  if (now - lastPow > 1000) { lastPow = now; samplePower(); }

  // Kopfzeile
  if (now - lastTick > 1000) { lastTick = now; drawHeaderStatus(); }
  delay(5);
}

// Stack der Hauptschleife (loopTask): Standard sind nur 8 KB ("Stack protection fault in loopTask"). 16 KB geben Reserve.
SET_LOOP_TASK_STACK_SIZE(16 * 1024);

