// =====================================================
//  Extras: Einschlaf-Timer, Netzwerk-Check, Erinnerungen
//  (Einschlaf-Timer: Seite WECKER/TIMER; die drei anderen: Reiter WERKZEUGE)
// =====================================================

// =====================================================
//  Einschlaf-Timer
// =====================================================
uint32_t sleepEnd = 0;   // 0 = aus
int sleepSel = 0;        // gewaehlte Minuten (nur zur Anzeige)

void sleepSet(int minutes) {
  sleepSel = minutes;
  if (minutes > 0) {
    sleepEnd = millis() + (uint32_t)minutes * 60000UL;
    if (sleepEnd == 0) sleepEnd = 1;
  } else {
    sleepEnd = 0;
  }
}

bool sleepActive() { return sleepEnd != 0; }

void sleepButton(int id) {
  if (id == ID_SL_15) sleepSet(15);
  else if (id == ID_SL_30) sleepSet(30);
  else if (id == ID_SL_60) sleepSet(60);
  else sleepSet(0);
  drawAlarmBody();
}

void sleepTick() {
  if (!sleepEnd) return;
  if ((int32_t)(millis() - sleepEnd) < 0) return;
  sleepEnd = 0;
  sleepSel = 0;
  stopPlayback();                       // Musik und Radio aus
  if (page == PAGE_ALARM) drawAlarmBody();
  else if (page == PAGE_RADIO || page == PAGE_MEDIA || page == PAGE_AUDIO || page == PAGE_HOME) redraw();
}

// Zeichnet den Einschlaf-Timer in den Inhaltsbereich der Seite WECKER/TIMER (cv)
void drawSleepPart() {
  bool ja = (lang == LANG_JA);
  uiFont(cv, 24, true, ja);
  cv.setTextDatum(top_left);
  cv.setTextColor(C_PURPLE);
  cv.drawString(tr("EINSCHLAFEN"), 510, 345);
  uiFont(cv, 24, true, ja);
  cvPill(510, 395, 110, 56, sleepSel == 15 ? C_ORANGE : C_PURPLE, "15");
  cvPill(630, 395, 110, 56, sleepSel == 30 ? C_ORANGE : C_PURPLE, "30");
  cvPill(750, 395, 110, 56, sleepSel == 60 ? C_ORANGE : C_PURPLE, "60");
  cvPill(870, 395, 110, 56, sleepEnd ? C_RED : C_DIM, tr("AUS"));
  uiFont(cv, 12, false, ja);
  cv.setTextDatum(middle_left);
  cv.setTextColor(C_PEACH);
  char b[48];
  if (sleepEnd) {
    int32_t d = (int32_t)(sleepEnd - millis());
    int rem = d > 0 ? (int)((d + 999) / 1000) : 0;
    snprintf(b, sizeof(b), "%s %02d:%02d", tr("MUSIK AUS IN"), rem / 60, rem % 60);
  } else {
    snprintf(b, sizeof(b), "%s", tr("MINUTEN, DANN MUSIK AUS"));
  }
  cv.drawString(b, 510, 470);
}

// =====================================================
//  Netzwerk-Check
// =====================================================
struct NetRes { uint8_t state; int ms; char info[48]; };   // state: 0 offen/leer, 1 laeuft, 2 ok, 3 Fehler
const int NET_ROWS = 8;      // WLAN, Router, DNS, Internet + 4 eigene Ziele
const int NET_TARGETS = 4;
NetRes netRes[NET_ROWS];
char netTarget[NET_TARGETS][40];
volatile bool netRequest = false, netChanged = false;
int netEditSlot = 0;

void netSaveTargets() {
  char k[8];
  prefs.begin("padd", false);
  for (int i = 0; i < NET_TARGETS; i++) { snprintf(k, sizeof(k), "nt%d", i); prefs.putString(k, netTarget[i]); }
  prefs.end();
}

// Setzt alle Zeilen zurueck und startet die Pruefung im Hintergrund
void netStart() {
  for (int i = 0; i < NET_ROWS; i++) {
    netRes[i].ms = 0;
    netRes[i].info[0] = 0;
    bool empty = (i >= 4 && !netTarget[i - 4][0]);
#if ENABLE_WIFI
    netRes[i].state = empty ? 0 : 1;
#else
    netRes[i].state = empty ? 0 : 3;
    if (!empty) strlcpy(netRes[i].info, "WLAN IM SKETCH DEAKTIVIERT", sizeof(netRes[i].info));
#endif
  }
#if ENABLE_WIFI
  netRequest = true;
#endif
}

#if ENABLE_WIFI
// 0 = verbunden, 1 = Verbindung abgelehnt (das Geraet antwortet also), -1 = keine Antwort, -2 = Name unbekannt
static int netProbe(const String& host, uint16_t port, uint32_t timeoutMs, int& ms) {
  IPAddress ip;
  ms = 0;
  if (!WiFi.hostByName(host.c_str(), ip)) return -2;
  WiFiClient c;
  uint32_t t0 = millis();
  bool ok = c.connect(ip, port, (int32_t)timeoutMs);
  ms = (int)(millis() - t0);
  c.stop();
  if (ok) return 0;
  return ms < 250 ? 1 : -1;
}

static void netDoStep(int i) {
  NetRes& r = netRes[i];
  r.state = 1; r.ms = 0; r.info[0] = 0;
  bool up = (WiFi.status() == WL_CONNECTED);
  if (i == 0) {
    if (up) { snprintf(r.info, sizeof(r.info), "%s  %d dBm", WiFi.SSID().c_str(), (int)WiFi.RSSI()); r.state = 2; }
    else { strlcpy(r.info, "NICHT VERBUNDEN", sizeof(r.info)); r.state = 3; }
  } else if (!up) {
    strlcpy(r.info, "KEIN WLAN", sizeof(r.info)); r.state = 3;
  } else if (i == 1) {
    String gw = WiFi.gatewayIP().toString();
    static const uint16_t ports[3] = {80, 443, 53};
    int ms = 0, res = -1;
    for (int p = 0; p < 3 && res < 0; p++) res = netProbe(gw, ports[p], 700, ms);
    if (res >= 0) { r.state = 2; r.ms = ms; snprintf(r.info, sizeof(r.info), "%s  %d ms", gw.c_str(), ms); }
    else { r.state = 3; snprintf(r.info, sizeof(r.info), "%s  KEINE ANTWORT", gw.c_str()); }
  } else if (i == 2) {
    IPAddress ip;
    uint32_t t0 = millis();
    bool ok = WiFi.hostByName("example.com", ip);
    int ms = (int)(millis() - t0);
    if (ok) { r.state = 2; r.ms = ms; snprintf(r.info, sizeof(r.info), "example.com  %d ms", ms); }
    else { r.state = 3; strlcpy(r.info, "NAMENSAUFLOESUNG FEHLT", sizeof(r.info)); }
  } else if (i == 3) {
    int ms = 0;
    int res = netProbe(String("1.1.1.1"), 443, 1500, ms);
    if (res < 0) res = netProbe(String("8.8.8.8"), 443, 1500, ms);
    if (res >= 0) { r.state = 2; r.ms = ms; snprintf(r.info, sizeof(r.info), "%d ms", ms); }
    else { r.state = 3; strlcpy(r.info, "KEINE VERBINDUNG INS INTERNET", sizeof(r.info)); }
  } else {
    String t = String(netTarget[i - 4]);
    if (!t.length()) { r.state = 0; return; }
    uint16_t port = 80;
    String host = t;
    int c = t.lastIndexOf(':');
    if (c > 0 && c < (int)t.length() - 1) { port = (uint16_t)t.substring(c + 1).toInt(); host = t.substring(0, c); }
    int ms = 0;
    int res = netProbe(host, port, 1000, ms);
    if (res == 0) { r.state = 2; r.ms = ms; snprintf(r.info, sizeof(r.info), "%s:%d  %d ms", host.c_str(), (int)port, ms); }
    else if (res == 1) { r.state = 2; r.ms = ms; snprintf(r.info, sizeof(r.info), "%s  ANTWORTET (PORT %d ZU)", host.c_str(), (int)port); }
    else if (res == -2) { r.state = 3; snprintf(r.info, sizeof(r.info), "%s  NAME UNBEKANNT", host.c_str()); }
    else { r.state = 3; snprintf(r.info, sizeof(r.info), "%s:%d  KEINE ANTWORT", host.c_str(), (int)port); }
  }
}
#endif

void drawNet() {
  drawFrame(tr("NETZWERK-CHECK"));
  drawHeaderStatus();
  static const char* const names[4] = {"WLAN", "ROUTER", "DNS", "INTERNET"};
  static char lab[NET_ROWS][28];
  const int RY = CONT_Y - 6, RH = 52, RG = 6;
  for (int i = 0; i < NET_ROWS; i++) {
    int y = RY + i * (RH + RG);
    if (i < 4) snprintf(lab[i], sizeof(lab[i]), "%s", tr(names[i]));
    else       snprintf(lab[i], sizeof(lab[i]), "%s %d", tr("ZIEL"), i - 3);
    uint8_t st = netRes[i].state;
    uint16_t c = (st == 2) ? C_BLUE : (st == 3 ? C_RED : (st == 1 ? C_ORANGE : C_DIM));
    if (i < 4) {
      drawPill(CONT_X, y, 230, RH, c, lab[i]);
    } else {
      addBtn(CONT_X, y, 230, RH, lab[i], c, ID_NET_T0 + (i - 4));
      buttons.push_back({CONT_X + 240, y, 700, RH, "", C_DIM, ID_NET_T0 + (i - 4)});
    }
    uiFont(M5.Display, 18, false);
    M5.Display.setTextDatum(middle_left);
    if (i >= 4 && !netTarget[i - 4][0]) {
      M5.Display.setTextColor(C_PEACH);
      M5.Display.drawString(tr("ANTIPPEN: IP ODER NAME EINTRAGEN"), CONT_X + 250, y + RH / 2);
    } else {
      M5.Display.setTextColor(st == 3 ? C_RED : C_TEXT);
      if (st == 1) M5.Display.drawString(tr("PRUEFE ..."), CONT_X + 250, y + RH / 2);
      else         M5.Display.drawString(netRes[i].info, CONT_X + 250, y + RH / 2);
    }
  }
  addBtn(CONT_X, 618, 300, 48, tr("NEU PRUEFEN"), C_ORANGE, ID_NET_RUN);
  addBtn(CONT_X + 330, 618, 300, 48, tr("ZURUECK"), C_PURPLE, ID_TOOLS);
}

void netButton(int id) {
  if (id == ID_NET_RUN) { netStart(); drawNet(); return; }
  if (id >= ID_NET_T0 && id < ID_NET_T0 + NET_TARGETS) {
    netEditSlot = id - ID_NET_T0;
    kbOpen(KB_MODE_NETT, tr("ZIEL: IP ODER NAME[:PORT]"), String(netTarget[netEditSlot]), false, PAGE_NETCHK);
  }
}

// Tastatur fertig: neues Ziel speichern (leer = loeschen)
void netEditDone(const String& txt) {
  String t = txt;
  t.trim();
  strlcpy(netTarget[netEditSlot], t.c_str(), sizeof(netTarget[netEditSlot]));
  netSaveTargets();
  netStart();
  page = PAGE_NETCHK;
  redraw();
}

// =====================================================
//  Erinnerungen
// =====================================================
struct Remind { uint8_t used, on, h, m, rep; char text[32]; };   // rep: 0 einmal, 1 taeglich, 2 werktags
const int REM_N = 8;
Remind rem[REM_N];
int remLastDay[REM_N];
int remSlot = 0;
Remind remTmp;

static const char* remRepName(int r) {
  return r == 1 ? tr("TAEGLICH") : (r == 2 ? tr("WERKTAGS") : tr("EINMAL"));
}

void remSave(int i) {
  char k[8];
  snprintf(k, sizeof(k), "rm%d", i);
  prefs.begin("padd", false);
  prefs.putBytes(k, &rem[i], sizeof(Remind));
  prefs.end();
}

void remTick() {
  static uint32_t last = 0;
  uint32_t now = millis();
  if (now - last < 1000) return;
  last = now;
  auto dt = M5.Rtc.getDateTime();
  if (dt.date.year < 2024) return;
  struct tm t = {};
  t.tm_year = dt.date.year - 1900; t.tm_mon = dt.date.month - 1; t.tm_mday = dt.date.date;
  mktime(&t);
  int dayId = dt.date.year * 1000 + t.tm_yday;
  bool workday = (t.tm_wday >= 1 && t.tm_wday <= 5);
  for (int i = 0; i < REM_N; i++) {
    Remind& r = rem[i];
    if (!r.used || !r.on) continue;
    if (r.h != dt.time.hours || r.m != dt.time.minutes) continue;
    if (remLastDay[i] == dayId) continue;
    if (r.rep == 2 && !workday) continue;
    remLastDay[i] = dayId;
    char tm[8];
    snprintf(tm, sizeof(tm), "%02d:%02d", r.h, r.m);
    notifPush(String("ERINNERUNG"), String(tm), String(r.text));   // Banner mit Meldungston
    if (r.rep == 0) { r.on = 0; remSave(i); if (page == PAGE_REMIND) drawRemind(); }
  }
}

void drawRemind() {
  drawFrame(tr("ERINNERUNGEN"));
  drawHeaderStatus();
  static char tl[REM_N][8];
  static char ml[REM_N][64];
  const int RY = CONT_Y - 6, RH = 52, RG = 6;
  for (int i = 0; i < REM_N; i++) {
    int y = RY + i * (RH + RG);
    Remind& r = rem[i];
    if (r.used) {
      snprintf(tl[i], sizeof(tl[i]), "%02d:%02d", r.h, r.m);
      String tx = cutUtf8(foldText(r.text), 34);
      snprintf(ml[i], sizeof(ml[i]), "%s   %s", remRepName(r.rep), tx.c_str());
    } else {
      snprintf(tl[i], sizeof(tl[i]), "--:--");
      snprintf(ml[i], sizeof(ml[i]), "%s", tr("-- LEER --"));
    }
    uint16_t c1 = (r.used && r.on) ? C_ORANGE : C_DIM;
    uint16_t c2 = (r.used && r.on) ? C_BLUE : C_DIM;
    addBtn(CONT_X, y, 170, RH, tl[i], c1, ID_REM0 + i);
    addBtn(CONT_X + 180, y, 760, RH, ml[i], c2, ID_REM0 + i);
  }
  addBtn(CONT_X, 618, 300, 48, tr("ZURUECK"), C_PURPLE, ID_TOOLS);
  uiFont(M5.Display, 12, false);
  M5.Display.setTextColor(C_PEACH);
  M5.Display.setTextDatum(middle_left);
  M5.Display.drawString(tr("ZEILE ANTIPPEN ZUM BEARBEITEN"), CONT_X + 330, 642);
}

void drawRemEdit() {
  drawFrame(tr("ERINNERUNG"));
  drawHeaderStatus();
  char b[32];
  snprintf(b, sizeof(b), "%s %d", tr("ERINNERUNG"), remSlot + 1);
  uiFont(M5.Display, 18, true);
  M5.Display.setTextDatum(top_left);
  M5.Display.setTextColor(C_ORANGE);
  M5.Display.drawString(b, CONT_X, CONT_Y - 6);

  M5.Display.setFont(&fonts::FreeSansBold24pt7b);
  M5.Display.setTextSize(2);
  M5.Display.setTextDatum(middle_center);
  M5.Display.setTextColor(remTmp.on ? C_ORANGE : C_PEACH);
  snprintf(b, sizeof(b), "%02d:%02d", remTmp.h, remTmp.m);
  M5.Display.drawString(b, CONT_X + 235, CONT_Y + 98);
  M5.Display.setTextSize(1);

  const int X = CONT_X, Y = CONT_Y;
  addBtn(X,       Y + 165, 107, 56, "+ H",  C_PURPLE, ID_RE_HP);
  addBtn(X + 121, Y + 165, 107, 56, "- H",  C_PURPLE, ID_RE_HM);
  addBtn(X + 242, Y + 165, 107, 56, "+ 5M", C_BLUE,   ID_RE_M5P);
  addBtn(X + 363, Y + 165, 107, 56, "- 5M", C_BLUE,   ID_RE_M5M);
  addBtn(X,       Y + 231, 228, 56, "+ 1M", C_BLUE,   ID_RE_M1P);
  addBtn(X + 242, Y + 231, 228, 56, "- 1M", C_BLUE,   ID_RE_M1M);

  static char tx[48];
  if (remTmp.text[0]) snprintf(tx, sizeof(tx), "%s", cutUtf8(foldText(remTmp.text), 30).c_str());
  else snprintf(tx, sizeof(tx), "%s", tr("TEXT EINGEBEN"));
  addBtn(X + 510, Y + 165, 470, 70, tx, remTmp.text[0] ? C_BLUE : C_DIM, ID_RE_TEXT);
  addBtn(X + 510, Y + 250, 470, 56, remRepName(remTmp.rep), C_PURPLE, ID_RE_REP);
  addBtn(X + 510, Y + 321, 470, 56, remTmp.on ? tr("AKTIV") : tr("AUS"), remTmp.on ? C_ORANGE : C_DIM, ID_RE_ON);

  addBtn(CONT_X, 618, 300, 48, tr("LOESCHEN"), C_RED, ID_RE_DEL);
  addBtn(CONT_X + 330, 618, 300, 48, tr("FERTIG"), C_ORANGE, ID_RE_OK);
  addBtn(CONT_X + 660, 618, 300, 48, tr("ABBRECHEN"), C_PURPLE, ID_RE_CANCEL);
}

void remOpenSlot(int i) {
  remSlot = i;
  if (rem[i].used) remTmp = rem[i];
  else {
    memset(&remTmp, 0, sizeof(remTmp));
    auto dt = M5.Rtc.getDateTime();
    remTmp.h = (uint8_t)((dt.time.hours + 1) % 24);
    remTmp.m = 0;
    remTmp.rep = 0;
    remTmp.on = 1;
  }
  switchPage(PAGE_REMEDIT);
}

void remButton(int id) {
  if (id >= ID_REM0 && id < ID_REM0 + REM_N) { remOpenSlot(id - ID_REM0); return; }
  switch (id) {
    case ID_RE_HP:  remTmp.h = (remTmp.h + 1) % 24;  break;
    case ID_RE_HM:  remTmp.h = (remTmp.h + 23) % 24; break;
    case ID_RE_M5P: remTmp.m = (remTmp.m + 5) % 60;  break;
    case ID_RE_M5M: remTmp.m = (remTmp.m + 55) % 60; break;
    case ID_RE_M1P: remTmp.m = (remTmp.m + 1) % 60;  break;
    case ID_RE_M1M: remTmp.m = (remTmp.m + 59) % 60; break;
    case ID_RE_REP: remTmp.rep = (remTmp.rep + 1) % 3; break;
    case ID_RE_ON:  remTmp.on = remTmp.on ? 0 : 1; break;
    case ID_RE_TEXT:
      kbOpen(KB_MODE_REMTXT, tr("ERINNERUNG: TEXT"), String(remTmp.text), false, PAGE_REMEDIT);
      return;
    case ID_RE_OK:
      remTmp.used = 1;
      if (!remTmp.text[0]) strlcpy(remTmp.text, "ERINNERUNG", sizeof(remTmp.text));
      rem[remSlot] = remTmp;
      remLastDay[remSlot] = 0;
      remSave(remSlot);
      switchPage(PAGE_REMIND);
      return;
    case ID_RE_DEL:
      memset(&rem[remSlot], 0, sizeof(Remind));
      remSave(remSlot);
      switchPage(PAGE_REMIND);
      return;
    case ID_RE_CANCEL:
      switchPage(PAGE_REMIND);
      return;
  }
  drawRemEdit();
}

// Tastatur fertig: Text der Erinnerung uebernehmen
void remTextDone(const String& txt) {
  String t = txt;
  t.trim();
  strlcpy(remTmp.text, cutUtf8(t, (int)sizeof(remTmp.text) - 1).c_str(), sizeof(remTmp.text));
  page = PAGE_REMEDIT;
  redraw();
}


// =====================================================
//  Gemeinsames: Laden der Einstellungen, Hintergrund-Task, Hauptschleife
// =====================================================
void extrasLoad() {
  char k[8];
  prefs.begin("padd", true);
  nightMode   = constrain(prefs.getInt("nmode", 0), 0, 2);
  nightFrom   = constrain(prefs.getInt("nfrom", 22 * 60), 0, 1439);
  nightTo     = constrain(prefs.getInt("nto", 6 * 60 + 30), 0, 1439);
  nightBright = constrain(prefs.getInt("nbr", 60), 10, 150);
  for (int i = 0; i < NET_TARGETS; i++) {
    snprintf(k, sizeof(k), "nt%d", i);
    String s = prefs.getString(k, "");
    strlcpy(netTarget[i], s.c_str(), sizeof(netTarget[i]));
  }
  for (int i = 0; i < REM_N; i++) {
    snprintf(k, sizeof(k), "rm%d", i);
    memset(&rem[i], 0, sizeof(Remind));
    if (prefs.getBytesLength(k) == sizeof(Remind)) prefs.getBytes(k, &rem[i], sizeof(Remind));
    rem[i].text[sizeof(rem[i].text) - 1] = 0;
  }
  String lb = prefs.getString("bblab", "");
  strlcpy(bbLabel, lb.c_str(), sizeof(bbLabel));
  prefs.end();
}

#if ENABLE_WIFI
void extrasTask(void*) {
  for (;;) {
    if (netRequest) {
      netRequest = false;
      for (int i = 0; i < NET_ROWS && !netRequest; i++) {
        netDoStep(i);
        netChanged = true;
        vTaskDelay(pdMS_TO_TICKS(20));
      }
    }
    vTaskDelay(pdMS_TO_TICKS(200));
  }
}
#endif

// ---------- Nachtmodus ----------
void nightSave() {
  prefs.begin("padd", false);
  prefs.putInt("nmode", nightMode);
  prefs.putInt("nfrom", nightFrom);
  prefs.putInt("nto", nightTo);
  prefs.putInt("nbr", nightBright);
  prefs.end();
}

bool nightWanted() {
  if (nightMode != 2) return nightMode == 1;
  auto dt = M5.Rtc.getDateTime();
  if (dt.date.year < 2024) return false;          // Uhr noch nicht gestellt
  int m = dt.time.hours * 60 + dt.time.minutes;
  if (nightFrom <= nightTo) return m >= nightFrom && m < nightTo;
  return m >= nightFrom || m < nightTo;           // ueber Mitternacht
}

// Schaltet Farben und Helligkeit um, sobald sich der Zustand aendert
void nightTick() {
  static uint32_t last = 0;
  if (millis() - last < 500) return;
  last = millis();
  bool want = nightWanted();
  if (want == nightActive || tmRinging || RedAlert::isActive() || page == PAGE_KEYBOARD) return;
  nightActive = want;
  applyTheme();
  if (!ssActive) M5.Display.setBrightness(effBright());
  redraw();
}

void drawNight() {
  drawFrame(tr("NACHTMODUS"));
  drawHeaderStatus();
  const char* names[3] = {tr("AUS"), tr("AN"), tr("ZEITPLAN")};
  for (int i = 0; i < 3; i++) {
    int x = CONT_X + i * 250, y = CONT_Y + 20;
    addBtn(x, y, 230, 70, names[i], nightMode == i ? C_PEACH : C_PURPLE, ID_NI_OFF + i);
    if (nightMode == i) for (int k = 4; k < 7; k++) M5.Display.drawRoundRect(x - k, y - k, 230 + 2 * k, 70 + 2 * k, 35 + k, C_WHITE);
  }
  char b[3][32];
  snprintf(b[0], sizeof(b[0]), "%s  %02d:%02d", tr("BEGINN"), nightFrom / 60, nightFrom % 60);
  snprintf(b[1], sizeof(b[1]), "%s  %02d:%02d", tr("ENDE"), nightTo / 60, nightTo % 60);
  snprintf(b[2], sizeof(b[2]), "%s  %d", tr("HELLIGKEIT"), nightBright);
  for (int i = 0; i < 3; i++) {
    int y = CONT_Y + 130 + i * 90;
    uiFont(M5.Display, 18, true);
    M5.Display.setTextColor(C_TEXT);
    M5.Display.setTextDatum(middle_left);
    M5.Display.drawString(b[i], CONT_X + 10, y + 32);
    addBtn(CONT_X + 500, y, 110, 64, "-", C_BLUE, ID_NI_FROM_M + i * 2);
    addBtn(CONT_X + 630, y, 110, 64, "+", C_ORANGE, ID_NI_FROM_M + i * 2 + 1);
  }
  addBtn(CONT_X + 750, 618, 225, 48, tr("ZURUECK"), C_PURPLE, ID_TOOLS);
}

void nightButton(int id) {
  if (id == ID_NIGHTPAGE) { switchPage(PAGE_NIGHT); return; }
  if (id >= ID_NI_OFF && id <= ID_NI_AUTO) nightMode = id - ID_NI_OFF;
  if (id == ID_NI_FROM_M) nightFrom = (nightFrom + 1440 - 30) % 1440;
  if (id == ID_NI_FROM_P) nightFrom = (nightFrom + 30) % 1440;
  if (id == ID_NI_TO_M)   nightTo = (nightTo + 1440 - 30) % 1440;
  if (id == ID_NI_TO_P)   nightTo = (nightTo + 30) % 1440;
  if (id == ID_NI_BR_M)   nightBright = max(10, nightBright - 10);
  if (id == ID_NI_BR_P)   nightBright = min(150, nightBright + 10);
  nightSave();
  if (nightActive && !ssActive) M5.Display.setBrightness(effBright());
  redraw();
}

// Von loop() aufgerufen
void extrasTick() {
  nightTick();
  sleepTick();
  remTick();
  bambuTick();
  if (netChanged) { netChanged = false; if (page == PAGE_NETCHK) drawNet(); }
}

// Tasten der neuen Seiten; gibt true zurueck, wenn die Taste hier behandelt wurde
bool extrasButton(int id) {
  if (id >= ID_NIGHTPAGE && id <= ID_NI_BR_P) { nightButton(id); return true; }
  if (id >= ID_SL_15 && id <= ID_SL_OFF) { sleepButton(id); return true; }
  if (id == ID_NETPAGE) { netStart(); switchPage(PAGE_NETCHK); return true; }
  if (id == ID_REMPAGE) { switchPage(PAGE_REMIND); return true; }
  if (id == ID_NET_RUN || (id >= ID_NET_T0 && id < ID_NET_T0 + NET_TARGETS)) { netButton(id); return true; }
  if ((id >= ID_REM0 && id < ID_REM0 + REM_N) || (id >= ID_RE_HP && id <= ID_RE_CANCEL)) { remButton(id); return true; }
  if (id >= ID_BBPAGE && id <= ID_BB_NAME) { bambuButton(id); return true; }
  return false;
}
