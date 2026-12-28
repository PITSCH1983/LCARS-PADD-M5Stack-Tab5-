// =====================================================
//  3D-Drucker-Status (Bambu Lab A1, lokal per MQTT im WLAN)
//  Der Drucker sendet seinen Status selbst an das Netz: TLS auf Port 8883,
//  Benutzer "bblp", Passwort = Zugangscode (am Drucker unter WLAN/Netzwerk zu finden).
//  Es wird nur mitgelesen, es gibt keine Steuerung des Druckers.
// =====================================================

// ---------- Daten (vom Hintergrund-Task geschrieben, vom Bildschirm gelesen) ----------
char bbIp[20]    = "";
char bbSn[24]    = "";
char bbCode[16]  = "";
char bbState[14] = "";        // IDLE, PREPARE, RUNNING, PAUSE, FINISH, FAILED
char bbName[48]  = "";
char bbErr[96]   = "";
int  bbPct = -1, bbRemain = -1, bbLayer = -1, bbLayerMax = -1, bbPrintErr = 0;
float bbNozzle = 0, bbNozzleT = 0, bbBed = 0, bbBedT = 0;
bool bbValid = false;         // mindestens eine Statusmeldung erhalten
volatile uint8_t bbConn = 0;  // 0 nicht eingerichtet, 1 verbindet, 2 verbunden, 3 Fehler
volatile uint32_t bbLastMsg = 0;
volatile bool bbReconnect = false;
volatile bool bbChanged = false;

bool bbConfigured() { return bbSn[0] && bbCode[0] && bbIp[0]; }

// Waehrend Radio oder MP3 laeuft, wird die Drucker-Verbindung getrennt: sie belegt viel Arbeitsspeicher,
// den die Wiedergabe braucht. Nach dem Stoppen verbindet sich das PADD von selbst wieder.
// 1 = Drucker laeuft auch waehrend Radio/Musik; 0 = Drucker pausiert dann (wie Version 44-46)
#define BB_WITH_AUDIO 1
bool bbAudioBusy() {
#if BB_WITH_AUDIO
  return false;
#else
  return radioState == 1 || radioState == 2 || playingIdx >= 0;
#endif
}

void bambuSave() {
  prefs.begin("padd", false);
  prefs.putString("bbip", bbIp);
  prefs.putString("bbsn", bbSn);
  prefs.putString("bbcode", bbCode);
  prefs.end();
}

void bambuLoad() {
  prefs.begin("padd", true);
  String a = prefs.getString("bbip", "");
  String b = prefs.getString("bbsn", "");
  String c = prefs.getString("bbcode", "");
  prefs.end();
  strlcpy(bbIp, a.c_str(), sizeof(bbIp));
  strlcpy(bbSn, b.c_str(), sizeof(bbSn));
  strlcpy(bbCode, c.c_str(), sizeof(bbCode));
  bbConn = bbConfigured() ? 1 : 0;
}

#if ENABLE_WIFI
// ---------- ein ganz kleiner MQTT-Client (nur das, was hier gebraucht wird) ----------
static int bbVarLen(uint8_t* o, uint32_t len) {
  int n = 0;
  do { uint8_t b = len % 128; len /= 128; if (len) b |= 128; o[n++] = b; } while (len);
  return n;
}

static bool bbRead(WiFiClientSecure& c, uint8_t* dst, size_t n, uint32_t to) {
  uint32_t t0 = millis();
  size_t got = 0;
  while (got < n) {
    int a = c.available();
    if (a > 0) {
      int r = c.read(dst + got, (size_t)a < n - got ? (size_t)a : n - got);
      if (r > 0) { got += (size_t)r; t0 = millis(); }
    } else {
      if (!c.connected()) return false;
      if (millis() - t0 > to) return false;
      vTaskDelay(pdMS_TO_TICKS(5));
    }
  }
  return true;
}

static void bbSendPublish(WiFiClientSecure& c, const char* topic, const char* payload) {
  uint8_t pk[320];
  int tl = strlen(topic), pl = strlen(payload);
  int p = 1;
  pk[0] = 0x30;
  p += bbVarLen(pk + 1, 2 + tl + pl);
  pk[p++] = tl >> 8; pk[p++] = tl & 255;
  memcpy(pk + p, topic, tl); p += tl;
  memcpy(pk + p, payload, pl); p += pl;
  c.write(pk, p);
}

static void bbAskAll(WiFiClientSecure& c) {
  char t[56];
  snprintf(t, sizeof(t), "device/%s/request", bbSn);
  bbSendPublish(c, t, "{\"pushing\":{\"sequence_id\":\"1\",\"command\":\"pushall\"}}");
}

static void bbParse(const uint8_t* data, size_t len) {
  JsonDocument filter;
  JsonObject f = filter["print"].to<JsonObject>();
  f["gcode_state"] = true; f["mc_percent"] = true; f["mc_remaining_time"] = true;
  f["nozzle_temper"] = true; f["nozzle_target_temper"] = true;
  f["bed_temper"] = true; f["bed_target_temper"] = true;
  f["subtask_name"] = true; f["gcode_file"] = true;
  f["layer_num"] = true; f["total_layer_num"] = true; f["print_error"] = true;
  JsonDocument doc;
  if (deserializeJson(doc, (const char*)data, len, DeserializationOption::Filter(filter))) return;
  JsonObject p = doc["print"].as<JsonObject>();
  if (p.isNull()) return;
  JsonVariant v;
  v = p["gcode_state"];        if (!v.isNull()) strlcpy(bbState, v.as<const char*>() ? v.as<const char*>() : "", sizeof(bbState));
  v = p["mc_percent"];         if (!v.isNull()) bbPct = v.as<int>();
  v = p["mc_remaining_time"];  if (!v.isNull()) bbRemain = v.as<int>();
  v = p["nozzle_temper"];      if (!v.isNull()) bbNozzle = v.as<float>();
  v = p["nozzle_target_temper"]; if (!v.isNull()) bbNozzleT = v.as<float>();
  v = p["bed_temper"];         if (!v.isNull()) bbBed = v.as<float>();
  v = p["bed_target_temper"];  if (!v.isNull()) bbBedT = v.as<float>();
  v = p["layer_num"];          if (!v.isNull()) bbLayer = v.as<int>();
  v = p["total_layer_num"];    if (!v.isNull()) bbLayerMax = v.as<int>();
  v = p["print_error"];        if (!v.isNull()) bbPrintErr = v.as<int>();
  v = p["subtask_name"];
  if (!v.isNull() && v.as<const char*>() && v.as<const char*>()[0]) strlcpy(bbName, v.as<const char*>(), sizeof(bbName));
  else {
    v = p["gcode_file"];
    if (!v.isNull() && v.as<const char*>() && v.as<const char*>()[0] && !bbName[0]) strlcpy(bbName, v.as<const char*>(), sizeof(bbName));
  }
  bbValid = true;
  bbLastMsg = millis();
  bbChanged = true;
}

// Eine Verbindung: aufbauen, mitlesen, bis sie abbricht oder die Einstellungen geaendert werden
static void bbSession() {
  static uint8_t* buf = nullptr;
  const size_t BUFSZ = 65536;
  if (!buf) {
    buf = (uint8_t*)heap_caps_malloc(BUFSZ, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!buf) buf = (uint8_t*)malloc(BUFSZ);
    if (!buf) { strlcpy(bbErr, "KEIN SPEICHER", sizeof(bbErr)); bbConn = 3; return; }
  }
  WiFiClientSecure c;
  c.setInsecure();   // der Drucker hat ein eigenes Zertifikat
  c.setHandshakeTimeout(30);
  c.setTimeout(10);
  bbConn = 1;
  bbErr[0] = 0;
  bbSessionOpen = true;
  if (!c.connect(bbIp, 8883)) {
    char em[48] = "";
    size_t blkI = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL);
    size_t blkD = heap_caps_get_largest_free_block(MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    int ec = c.lastError(em, sizeof(em));
    snprintf(bbErr, sizeof(bbErr), "TLS-FEHLER %d  FREI %dK  BLOCK %dK  DMA %dK  MIN %dK", ec, (int)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024), (int)(blkI / 1024), (int)(blkD / 1024), (int)(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL) / 1024));
    Serial.printf("[Bambu] %s\n", bbErr);
    bbConn = 3; bbChanged = true; bbSessionOpen = false; return;
  }

  // CONNECT
  uint8_t pk[200];
  char cid[16];
  snprintf(cid, sizeof(cid), "padd%04x", (unsigned)(esp_random() & 0xFFFF));
  int cl = strlen(cid), ul = 4, pl = strlen(bbCode);
  int remain = 10 + 2 + cl + 2 + ul + 2 + pl;
  int p = 1;
  pk[0] = 0x10;
  p += bbVarLen(pk + 1, remain);
  const uint8_t head[10] = {0, 4, 'M', 'Q', 'T', 'T', 4, 0xC2, 0, 60};
  memcpy(pk + p, head, 10); p += 10;
  pk[p++] = 0; pk[p++] = cl; memcpy(pk + p, cid, cl); p += cl;
  pk[p++] = 0; pk[p++] = ul; memcpy(pk + p, "bblp", ul); p += ul;
  pk[p++] = 0; pk[p++] = pl; memcpy(pk + p, bbCode, pl); p += pl;
  c.write(pk, p);
  uint8_t ack[4];
  if (!bbRead(c, ack, 4, 6000) || ack[0] != 0x20) { strlcpy(bbErr, "KEINE ANTWORT VOM DRUCKER", sizeof(bbErr)); bbConn = 3; bbChanged = true; c.stop(); bbSessionOpen = false; return; }
  if (ack[3] != 0) { strlcpy(bbErr, "ZUGANGSCODE FALSCH", sizeof(bbErr)); bbConn = 3; bbChanged = true; c.stop(); bbSessionOpen = false; return; }

  // SUBSCRIBE
  char topic[56];
  snprintf(topic, sizeof(topic), "device/%s/report", bbSn);
  int tl = strlen(topic);
  p = 1;
  pk[0] = 0x82;
  p += bbVarLen(pk + 1, 2 + 2 + tl + 1);
  pk[p++] = 0; pk[p++] = 1;
  pk[p++] = tl >> 8; pk[p++] = tl & 255;
  memcpy(pk + p, topic, tl); p += tl;
  pk[p++] = 0;
  c.write(pk, p);
  bbAskAll(c);
  bbConn = 2;
  bbChanged = true;

  uint32_t lastPing = millis(), lastAsk = millis();
  while (c.connected() && !bbReconnect) {
    if (WiFi.status() != WL_CONNECTED) break;
    if (bbAudioBusy() || bbYield > 0) break;
    if (c.available() <= 0) {
      uint32_t now = millis();
      if (now - lastPing > 30000) { const uint8_t pg[2] = {0xC0, 0}; c.write(pg, 2); lastPing = now; }
      if (now - lastAsk > 60000)  { bbAskAll(c); lastAsk = now; }
      vTaskDelay(pdMS_TO_TICKS(30));
      continue;
    }
    uint8_t h;
    if (!bbRead(c, &h, 1, 3000)) break;
    uint32_t len = 0, mul = 1;
    uint8_t b;
    int guard = 0;
    do {
      if (!bbRead(c, &b, 1, 3000)) { len = 0xFFFFFFFF; break; }
      len += (b & 127) * mul; mul *= 128;
    } while ((b & 128) && ++guard < 4);
    if (len == 0xFFFFFFFF) break;
    if (len > BUFSZ) {   // zu gross: lesen und verwerfen
      uint8_t junk[256];
      uint32_t left = len;
      bool ok = true;
      while (left && ok) { uint32_t n = left > sizeof(junk) ? sizeof(junk) : left; ok = bbRead(c, junk, n, 3000); left -= n; }
      if (!ok) break;
      continue;
    }
    if (len && !bbRead(c, buf, len, 5000)) break;
    if ((h >> 4) == 3 && len > 2) {
      uint32_t tlen = ((uint32_t)buf[0] << 8) | buf[1];
      if (2 + tlen < len) bbParse(buf + 2 + tlen, len - 2 - tlen);
    }
  }
  c.stop();
  bbSessionOpen = false;
  if (bbAudioBusy() || bbYield > 0) { bbConn = 1; bbChanged = true; return; }
  if (bbConn == 2) { strlcpy(bbErr, "VERBINDUNG ABGEBROCHEN", sizeof(bbErr)); bbConn = 3; bbChanged = true; }
}

void bambuTask(void*) {
  vTaskDelay(pdMS_TO_TICKS(30000));   // erst nach dem Start Ruhe lassen (Wetter etc.)
  for (;;) {
    if (!bbConfigured()) { bbConn = 0; bbReconnect = false; vTaskDelay(pdMS_TO_TICKS(1000)); continue; }
    if (bbAudioBusy() || bbYield > 0) { vTaskDelay(pdMS_TO_TICKS(500)); continue; }
    if (WiFi.status() != WL_CONNECTED) { vTaskDelay(pdMS_TO_TICKS(2000)); continue; }
    bbReconnect = false;
    bbSession();
    for (int i = 0; i < 100 && !bbReconnect && !bbAudioBusy(); i++) vTaskDelay(pdMS_TO_TICKS(100));   // 10 s Pause vor dem naechsten Versuch
  }
}
#endif

// ---------- Anzeige ----------
static const char* bbStateText(uint16_t& col) {
  if (!bbConfigured()) { col = C_DIM; return tr("NICHT EINGERICHTET"); }
#if !ENABLE_WIFI
  col = C_DIM; return tr("WLAN DEAKTIVIERT");
#endif
  if (bbAudioBusy()) { col = C_DIM; return tr("PAUSIERT (MUSIK)"); }
  if (bbConn == 3) { col = C_RED; if (!strncmp(bbErr, "TLS-FEHLER", 10)) return "TLS-FEHLER"; return bbErr[0] ? bbErr : tr("KEINE VERBINDUNG"); }
  if (!bbValid) { col = C_ORANGE; return tr("VERBINDE ..."); }
  if (millis() - bbLastMsg > 90000UL) { col = C_RED; return tr("KEINE DATEN"); }
  if (!strcmp(bbState, "RUNNING")) { col = C_ORANGE; return tr("DRUCKT"); }
  if (!strcmp(bbState, "PREPARE")) { col = C_ORANGE; return tr("VORBEREITUNG"); }
  if (!strcmp(bbState, "PAUSE"))   { col = C_PEACH;  return tr("PAUSE"); }
  if (!strcmp(bbState, "FINISH"))  { col = C_BLUE;   return tr("FERTIG"); }
  if (!strcmp(bbState, "FAILED"))  { col = C_RED;    return tr("FEHLER"); }
  col = C_BLUE; return tr("BEREIT");
}

static void bbBox(int x, int y, int w, const char* label, const char* value) {
  lcFill(cv, x, y, w, 110, 22, C_DIM);
  uiFont(cv, 12, false);
  cv.setTextDatum(top_left);
  cv.setTextColor(C_PEACH);
  cv.drawString(label, x + 20, y + 14);
  uiFont(cv, 18, true);
  cv.setTextDatum(middle_left);
  cv.setTextColor(C_TEXT);
  cv.drawString(value, x + 20, y + 68);
}

void drawBambuBody() {
  cv.fillScreen(C_BG);
  uiFont(cv, 24, true);
  cv.setTextDatum(top_left);
  cv.setTextColor(C_ORANGE);
  cv.drawString(bbLabel[0] ? bbLabel : "3D-DRUCKER", 0, 0);

  uint16_t col;
  const char* st = bbStateText(col);
  bool live = bbConfigured() && bbValid && bbConn != 3 && !bbAudioBusy();
  cvPill(0, 44, 360, 64, col, st);
  if (live && bbName[0]) {
    uiFont(cv, 18, false);
    cv.setTextDatum(middle_left);
    cv.setTextColor(C_TEXT);
    cv.drawString(cutUtf8(foldText(bbName), 40), 390, 76);
  } else if (!bbConfigured()) {
    uiFont(cv, 18, false);
    cv.setTextDatum(middle_left);
    cv.setTextColor(C_PEACH);
    cv.drawString(tr("SERIENNUMMER UND ZUGANGSCODE EINTRAGEN"), 390, 76);
  }

  // Fortschrittsbalken
  int pct = (live && bbPct >= 0) ? (bbPct > 100 ? 100 : bbPct) : 0;
  lcFill(cv, 0, 140, 980, 56, 28, C_DIM);
  if (pct > 0) cv.fillRoundRect(0, 140, 14 + (980 - 14) * pct / 100, 56, 28, C_ORANGE);
  char b[40];
  if (live && bbPct >= 0) snprintf(b, sizeof(b), "%d %%", pct); else snprintf(b, sizeof(b), "-- %%");
  uiFont(cv, 24, true);
  cv.setTextDatum(middle_center);
  cv.setTextColor(C_WHITE);
  cv.drawString(b, 490, 168);

  // Werte
  char v1[24], v2[24], v3[24], v4[24];
  if (live && bbRemain >= 0) {
    if (bbRemain >= 60) snprintf(v1, sizeof(v1), "%d H %02d MIN", bbRemain / 60, bbRemain % 60);
    else snprintf(v1, sizeof(v1), "%d MIN", bbRemain);
  } else snprintf(v1, sizeof(v1), "--");
  if (live && bbLayerMax > 0) snprintf(v2, sizeof(v2), "%d / %d", bbLayer < 0 ? 0 : bbLayer, bbLayerMax); else snprintf(v2, sizeof(v2), "--");
  if (live) snprintf(v3, sizeof(v3), "%d / %d C", (int)(bbNozzle + 0.5f), (int)(bbNozzleT + 0.5f)); else snprintf(v3, sizeof(v3), "--");
  if (live) snprintf(v4, sizeof(v4), "%d / %d C", (int)(bbBed + 0.5f), (int)(bbBedT + 0.5f)); else snprintf(v4, sizeof(v4), "--");
  bbBox(0,   230, 230, tr("RESTZEIT"), v1);
  bbBox(250, 230, 230, tr("SCHICHT"), v2);
  bbBox(500, 230, 230, tr("DUESE"), v3);
  bbBox(750, 230, 230, tr("BETT"), v4);

  // Voraussichtliche Fertig-Zeit (Uhrzeit des PADD + Restzeit)
  {
    char ft[28] = "--";
    const char* fl = tr("FERTIG UM");
    bool active = live && bbRemain >= 0 && (!strcmp(bbState, "RUNNING") || !strcmp(bbState, "PREPARE") || !strcmp(bbState, "PAUSE"));
    if (active) {
      auto dt = M5.Rtc.getDateTime();
      int tot = dt.time.hours * 60 + dt.time.minutes + bbRemain;
      int hh = (tot % 1440) / 60, mm = tot % 60;
      if (tot >= 1440) snprintf(ft, sizeof(ft), "%02d:%02d  (%s)", hh, mm, tr("MORGEN"));
      else snprintf(ft, sizeof(ft), "%02d:%02d", hh, mm);
    }
    lcFill(cv, 0, 356, 480, 86, 22, C_DIM);
    uiFont(cv, 12, false);
    cv.setTextDatum(top_left);
    cv.setTextColor(C_PEACH);
    cv.drawString(fl, 20, 366);
    uiFont(cv, 24, true);
    cv.setTextDatum(middle_left);
    cv.setTextColor(active ? C_ORANGE : C_TEXT);
    cv.drawString(ft, 20, 414);
  }

  // Fusszeile
  uiFont(cv, 12, false);
  cv.setTextDatum(top_left);
  cv.setTextColor(C_PEACH);
  if (live && bbPrintErr) { snprintf(b, sizeof(b), "%s %08X", tr("DRUCKERFEHLER"), (unsigned)bbPrintErr); cv.setTextColor(C_RED); cv.drawString(b, 520, 370); }
  snprintf(b, sizeof(b), "IP %s", bbIp);
  cv.drawString(b, 0, 460);
  if (bbConfigured() && bbConn == 3 && bbErr[0]) { cv.setTextColor(C_RED); cv.drawString(bbErr, 0, 490); cv.setTextColor(C_PEACH); }
  if (live) {
    snprintf(b, sizeof(b), "%s %d S", tr("LETZTE MELDUNG VOR"), (int)((millis() - bbLastMsg) / 1000));
    cv.drawString(b, 300, 460);
  }
  pushCv();

  // untere Tasten (liegen im Bereich des Sprites, darum nach dem Zeichnen)
  const int bw = 180, gp = 20;
  drawPill(CONT_X, 618, bw, 48, C_BLUE, tr("IP-ADRESSE"));
  drawPill(CONT_X + (bw + gp), 618, bw, 48, C_PURPLE, tr("SERIEN-NR."));
  drawPill(CONT_X + 2 * (bw + gp), 618, bw, 48, C_ORANGE, tr("CODE"));
  drawPill(CONT_X + 3 * (bw + gp), 618, bw, 48, C_BLUE, tr("NAME"));
  drawPill(CONT_X + 4 * (bw + gp), 618, bw, 48, C_PURPLE, tr("ZURUECK"));
}

void drawBambu() {
  drawFrame(tr("3D-DRUCKER"));
  drawHeaderStatus();
  const int bw = 180, gp = 20;
  buttons.push_back({CONT_X, 618, bw, 48, "", C_DIM, ID_BB_IP});
  buttons.push_back({CONT_X + (bw + gp), 618, bw, 48, "", C_DIM, ID_BB_SN});
  buttons.push_back({CONT_X + 2 * (bw + gp), 618, bw, 48, "", C_DIM, ID_BB_CODE});
  buttons.push_back({CONT_X + 3 * (bw + gp), 618, bw, 48, "", C_DIM, ID_BB_NAME});
  buttons.push_back({CONT_X + 4 * (bw + gp), 618, bw, 48, "", C_DIM, ID_TOOLS});
  drawBambuBody();
}

void bambuButton(int id) {
  if (id == ID_BB_NAME) { kbOpen(KB_MODE_BBNAME, tr("DRUCKER: BEZEICHNUNG"), String(bbLabel), false, PAGE_BAMBU); return; }
  if (id == ID_BBPAGE) { switchPage(PAGE_BAMBU); return; }
  if (id == ID_BB_IP)   kbOpen(KB_MODE_BBIP, tr("DRUCKER: IP-ADRESSE"), String(bbIp), false, PAGE_BAMBU);
  if (id == ID_BB_SN)   kbOpen(KB_MODE_BBSN, tr("DRUCKER: SERIENNUMMER"), String(bbSn), false, PAGE_BAMBU);
  if (id == ID_BB_CODE) kbOpen(KB_MODE_BBCODE, tr("DRUCKER: ZUGANGSCODE"), String(bbCode), true, PAGE_BAMBU);
}

// Tastatur fertig: neuen Wert speichern und neu verbinden
void bambuEditDone(int mode, const String& txt) {
  String t = txt;
  t.trim();
  if (mode == KB_MODE_BBNAME) {   // nur die Beschriftung, Verbindung bleibt
    t.toUpperCase();
    strlcpy(bbLabel, cutUtf8(t, 18).c_str(), sizeof(bbLabel));
    prefs.begin("padd", false); prefs.putString("bblab", bbLabel); prefs.end();
    page = PAGE_BAMBU; redraw(); return;
  }
  if (mode == KB_MODE_BBIP) { int c = t.indexOf(':'); if (c >= 0) t = t.substring(0, c); t.trim(); strlcpy(bbIp, t.c_str(), sizeof(bbIp)); }   // Port wird nicht gebraucht
  if (mode == KB_MODE_BBSN) { t.toUpperCase(); strlcpy(bbSn, t.c_str(), sizeof(bbSn)); }
  if (mode == KB_MODE_BBCODE) strlcpy(bbCode, t.c_str(), sizeof(bbCode));
  bambuSave();
  bbValid = false;
  bbState[0] = 0;
  bbName[0] = 0;
  bbErr[0] = 0;
  bbPct = bbRemain = bbLayer = bbLayerMax = -1;
  bbConn = bbConfigured() ? 1 : 0;
  bbReconnect = true;
  page = PAGE_BAMBU;
  redraw();
}

// Von extrasTick() aufgerufen: Meldungen bei Statuswechsel und Bildschirm auffrischen
void bambuTick() {
  static char prev[14] = "";
  static bool prevValid = false;
  static uint32_t lastDraw = 0;
  uint32_t now = millis();
  if (bbValid && bbState[0] && strcmp(prev, bbState) != 0) {
    if (prevValid) {   // erster Status nach dem Verbinden loest keine Meldung aus
      bool wasActive = !strcmp(prev, "RUNNING") || !strcmp(prev, "PREPARE") || !strcmp(prev, "PAUSE");
      if (!strcmp(bbState, "FINISH") && wasActive) notifPush(String("DRUCKER"), String("DRUCK FERTIG"), String(bbName));
      else if (!strcmp(bbState, "FAILED")) notifPush(String("DRUCKER"), String("DRUCK FEHLER"), String(bbName));
      else if (!strcmp(bbState, "PAUSE") && !strcmp(prev, "RUNNING")) notifPush(String("DRUCKER"), String("DRUCK PAUSIERT"), String(bbName));
    }
    strlcpy(prev, bbState, sizeof(prev));
    prevValid = true;
  }
  if (!bbValid) prevValid = false;
  if (page == PAGE_BAMBU && now - lastDraw > 1000) {
    lastDraw = now;
    bbChanged = false;
    drawBambuBody();
  }
}
