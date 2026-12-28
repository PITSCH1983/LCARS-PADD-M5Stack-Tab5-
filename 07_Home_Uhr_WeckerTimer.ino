// =====================================================
//  Weitere Seiten
// =====================================================
void drawHome() {
  drawFrame(tr("ALLE SYSTEME NORMAL"));
  drawHeaderStatus();
  M5.Display.setTextDatum(top_left);
  uiFont(M5.Display, 24, false);

  int y = CONT_Y + 10;
  M5.Display.setTextColor(C_ORANGE);
  M5.Display.drawString("USS  TAB-5   NCC-1701-M5", CONT_X + 10, y);
  y += 70;
  uiFont(M5.Display, 18, false);
  M5.Display.setTextColor(C_TEXT);
  char b[96];
  snprintf(b, sizeof(b), tr("Batterie ........ %d %%"), (int)M5.Power.getBatteryLevel());
  M5.Display.drawString(b, CONT_X + 10, y); y += 50;
  snprintf(b, sizeof(b), tr("Datenspeicher ... %s"), sdOk ? tr("ONLINE") : tr("OFFLINE"));
  M5.Display.drawString(b, CONT_X + 10, y); y += 50;
  snprintf(b, sizeof(b), tr("Audiotitel ...... %d"), (int)tracks.size());
  M5.Display.drawString(b, CONT_X + 10, y); y += 50;
  snprintf(b, sizeof(b), tr("Lagesensor ...... %s"), M5.Imu.isEnabled() ? tr("ONLINE") : tr("OFFLINE"));
  M5.Display.drawString(b, CONT_X + 10, y); y += 50;
  M5.Display.drawString(tr("Subraum-Kommunikation ... STANDBY"), CONT_X + 10, y);

  int cx = CONT_X + 10, cy = H - 130;
  uint16_t cols[] = {C_ORANGE, C_PEACH, C_PURPLE, C_BLUE, C_ORANGE};
  int widths[]    = {260, 120, 200, 90, 160};
  for (int i = 0; i < 5; i++) {
    lcFill(M5.Display, cx, cy, widths[i], 36, 18, cols[i]);
    cx += widths[i] + 10;
  }
}

void drawPcStatus();

// Inhalt des SYSTEM-Reiters: scrollbar (nach oben/unten wischen)
void drawSystemBody() {
  const int VY0 = CONT_Y - 10, VY1 = H - 48, BH = 54;
  const int CX0 = SIDE_W + 8, CWD = W - SIDE_W - 8;
  if ((int)buttons.size() > sysBtnBase) buttons.erase(buttons.begin() + sysBtnBase, buttons.end());
  M5.Display.fillRect(CX0, VY0, CWD, VY1 - VY0, C_BG);
  M5.Display.setClipRect(CX0, VY0, CWD, VY1 - VY0);

  // Beschriftung immer mit eigener Farbe zeichnen
  auto label = [&](const char* t, int yy) {
    uiFont(M5.Display, 12, false);
    M5.Display.setTextColor(C_ORANGE);
    M5.Display.setTextDatum(middle_left);
    M5.Display.drawString(t, CONT_X + 10, yy);
  };
  // Taste: nur zeichnen/antippbar, soweit sie im sichtbaren Bereich liegt
  auto B = [&](int x, int yc, int w, const char* lb, uint16_t c, int id) {
    int top = yc - BH / 2;
    if (top >= VY1 || top + BH <= VY0) return;
    drawPill(x, top, w, BH, c, lb);
    int y0 = max(top, VY0), y1 = min(top + BH, VY1);
    if (y1 - y0 >= 16) buttons.push_back({x, y0, w, y1 - y0, lb, c, id});
  };
  auto group = [&](const char* t, int yy) {
    uiFont(M5.Display, 12, true);
    M5.Display.setTextColor(C_PEACH);
    M5.Display.setTextDatum(middle_left);
    M5.Display.drawString(t, CONT_X + 10, yy);
    int tw = M5.Display.textWidth(t);
    M5.Display.fillRoundRect(CONT_X + 10 + tw + 16, yy - 3, W - 40 - (CONT_X + 10 + tw + 16), 6, 3, C_PURPLE);
  };
  auto slider = [&](int yy, int val, uint16_t col) {
    M5.Display.fillRoundRect(CONT_X + 455, yy - 6, 420, 12, 6, C_DIM);
    if (val > 0) M5.Display.fillRoundRect(CONT_X + 455, yy - 6, max(12, 420 * val / 255), 12, 6, col);
  };

  int y = CONT_Y + 22 - sysScroll;
  group(tr("ANZEIGE UND KLANG"), y);

  y += 55;
  label(tr("Display"), y);
  B(CONT_X + 235, y, 82, "-", C_PEACH, ID_BRIDN);
  B(CONT_X + 330, y, 82, "+", C_PEACH, ID_BRIUP);
  slider(y, brightness, C_BLUE);

  y += 70;
  label(tr("Musik"), y);
  B(CONT_X + 235, y, 82, "-", C_PEACH, ID_MUSICDN);
  B(CONT_X + 330, y, 82, "+", C_PEACH, ID_MUSICUP);
  slider(y, musicVolume, C_BLUE);

  y += 70;
  label(tr("Systemton"), y);
  B(CONT_X + 235, y, 82, "-", C_PEACH, ID_SYSVOL_DN);
  B(CONT_X + 330, y, 82, "+", C_PEACH, ID_SYSVOL_UP);
  slider(y, systemVolume, C_ORANGE);

  y += 70;
  const char* themes[] = {tr("LCARS KLASSISCH"), tr("BLAU"), tr("ROTALARM")};
  label(tr("Farbschema"), y);
  B(CONT_X + 235, y, 82, "<", C_PURPLE, ID_THEME_PREV);
  B(CONT_X + 330, y, 340, themes[themeIndex], C_BLUE, ID_THEME_NEXT);

  y += 70;
  const char* sndNames[] = {"LCARS", tr("SANFT"), tr("RETRO / ALARM"), "ORIGINAL (SD)"};
  label(tr("Systemklang"), y);
  B(CONT_X + 235, y, 82, "<", C_PURPLE, ID_SND_PREV);
  B(CONT_X + 330, y, 340, sndNames[soundProfile], C_BLUE, ID_SND_NEXT);
  B(CONT_X + 690, y, 220, soundOn ? tr("TOENE AN") : tr("TOENE AUS"), soundOn ? C_BLUE : C_RED, ID_SOUND);

  y += 70;
  label(tr("Toene"), y);
  B(CONT_X + 330, y, 340, tr("TOENE WAEHLEN"), C_ORANGE, ID_SNDPAGE);

  y += 75;
  group(tr("SYSTEM"), y);

  y += 55;
  label(tr("Sprache"), y);
  B(CONT_X + 235, y, 82, "<", C_PURPLE, ID_LANG_PREV);
  B(CONT_X + 330, y, 340, LANG_NAMES[lang], C_ORANGE, ID_LANG_NEXT);
  {
    const char* sl[4] = {tr("SCHONER AUS"), tr("SCHONER 1 MIN"), tr("SCHONER 5 MIN"), tr("SCHONER 15 MIN")};
    B(CONT_X + 690, y, 270, sl[ssMode], ssMode ? C_ORANGE : C_DIM, ID_SAVER);
  }

  y += 70;
  label(tr("Bild drehen"), y);
  const char* rl[3] = {tr("BILD NORMAL"), tr("BILD 180 GRAD"), tr("BILD AUTO")};
  B(CONT_X + 330, y, 340, rl[rotMode], C_PURPLE, ID_ROT);
  B(CONT_X + 690, y, 270, tr("ROTER ALARM"), C_RED, ID_REDALERT);

  y += 70;
  label(tr("Aufwecken"), y);
  B(CONT_X + 330, y, 340, wakeMotion ? tr("BEWEGUNG AN") : tr("BEWEGUNG AUS"), wakeMotion ? C_BLUE : C_DIM, ID_MOTION);

  y += 70;
  label(tr("Lautsprecher"), y);
  {
    const char* sm[3] = {tr("INTERN AN"), tr("INTERN AUS"), tr("INTERN AUTO")};
    B(CONT_X + 330, y, 340, sm[spkMode], spkMode == 1 ? C_RED : C_BLUE, ID_SPK);
    if (spkMode == 2) B(CONT_X + 690, y, 270, spkHeadphone() ? tr("KOPFHOERER: JA") : tr("KOPFHOERER: NEIN"), C_PURPLE, ID_SPKINV);
  }

  y += 70;
  label(tr("Antenne"), y);
  B(CONT_X + 330, y, 340, antExt ? tr("WLAN EXTERN (MMCX)") : tr("WLAN INTERN"), antExt ? C_RED : C_BLUE, ID_ANT);
  if (antExt) {
    uiFont(M5.Display, 12, false);
    M5.Display.setTextColor(C_ORANGE);
    M5.Display.setTextDatum(middle_left);
    M5.Display.drawString(tr("NUR MIT ANTENNE AM ANSCHLUSS!"), CONT_X + 690, y);
  }

  y += 75;
  group(tr("INFO UND PC"), y);

  y += 55;
  B(CONT_X + 235, y, 420, tr("PC-SYSTEMSTATUS"), C_ORANGE, ID_PCSTATUS);
  uiFont(M5.Display, 12, false);
  M5.Display.setTextColor(C_TEXT);
  M5.Display.setTextDatum(middle_left);
  M5.Display.drawString(tr("USB-Verbindung: 115200 Baud"), CONT_X + 675, y);

  y += 62;
  M5.Display.setTextColor(C_TEXT);
  M5.Display.setTextDatum(middle_left);
  M5.Display.drawString(FW_VERSION, CONT_X + 10, y);
  y += 32;
  char rb[56];
  snprintf(rb, sizeof(rb), "%s %s", tr("START:"), resetReasonText());
  M5.Display.drawString(rb, CONT_X + 10, y);
  y += 24;

  M5.Display.clearClipRect();

  // wie weit kann gescrollt werden?
  sysMax = max(0, (y + sysScroll) - VY1 + 6);
  if (sysScroll > sysMax) sysScroll = sysMax;
  if (sysMax > 0) {                       // Scroll-Anzeige am rechten Rand
    int th = VY1 - VY0;
    int bh = max(40, th * th / (th + sysMax));
    int by = VY0 + (th - bh) * sysScroll / sysMax;
    M5.Display.fillRoundRect(W - 12, VY0, 6, th, 3, C_DIM);
    M5.Display.fillRoundRect(W - 12, by, 6, bh, 3, C_ORANGE);
  }
}

void drawSystem() {
  drawFrame(tr("SYSTEMSTEUERUNG"));
  drawHeaderStatus();
  sysBtnBase = (int)buttons.size();
  drawSystemBody();
}

// Datenformat der Windows-Begleitsoftware: eine JSON-Zeile pro Sekunde.
struct PcStats {
  float cpu = -1, ram = -1, cpuTemp = -999, gpu = -1, gpuTemp = -999;
  uint32_t ramUsed = 0, ramTotal = 0, uptime = 0, lastSeen = 0;
} pcStats;
char pcLine[512];
size_t pcLineLen = 0;

float jsonNumber(const char* line, const char* key, float fallback) {
  char needle[40]; snprintf(needle, sizeof(needle), "\"%s\":", key);
  const char* p = strstr(line, needle);
  if (!p) return fallback;
  p += strlen(needle);
  while (*p == ' ' || *p == '\t') ++p;
  if (!strncmp(p, "null", 4)) return fallback;
  return strtof(p, nullptr);
}

void parsePcLine(const char* line) {
  if (!strstr(line, "\"type\":\"pc\"")) return;
  pcStats.cpu = jsonNumber(line, "cpu", -1);
  pcStats.ram = jsonNumber(line, "ram", -1);
  pcStats.cpuTemp = jsonNumber(line, "cpu_temp_c", -999);
  pcStats.gpu = jsonNumber(line, "gpu", -1);
  pcStats.gpuTemp = jsonNumber(line, "gpu_temp_c", -999);
  pcStats.ramUsed = (uint32_t)max(0.0f, jsonNumber(line, "ram_used_mb", 0));
  pcStats.ramTotal = (uint32_t)max(0.0f, jsonNumber(line, "ram_total_mb", 0));
  pcStats.uptime = (uint32_t)max(0.0f, jsonNumber(line, "uptime_s", 0));
  pcStats.lastSeen = millis();
}

void readPcSerial() {
  while (Serial.available()) {
    char c = (char)Serial.read();
    if (c == '\n' || c == '\r') {
      if (pcLineLen) { pcLine[pcLineLen] = 0; parsePcLine(pcLine); pcLineLen = 0; }
    } else if (pcLineLen < sizeof(pcLine) - 1) pcLine[pcLineLen++] = c;
    else pcLineLen = 0;
  }
}

void drawPcStatus() {
  drawFrame(tr("PC-SYSTEMSTATUS"));
  drawHeaderStatus();
  bool connected = pcStats.lastSeen && millis() - pcStats.lastSeen < 5000;
  M5.Display.setTextDatum(middle_left);
  uiFont(M5.Display, 18, true);
  M5.Display.setTextColor(connected ? C_BLUE : C_RED);
  M5.Display.drawString(connected ? tr("WINDOWS-PC VERBUNDEN") : tr("WARTE AUF WINDOWS-PC ..."), CONT_X + 15, CONT_Y + 28);
  uiFont(M5.Display, 18, false);
  M5.Display.setTextColor(C_TEXT);
  char b[100]; int y = CONT_Y + 105;
  if (connected) {
    snprintf(b, sizeof(b), tr("CPU-Auslastung:       %.1f %%"), pcStats.cpu); M5.Display.drawString(b, CONT_X + 20, y); y += 56;
    snprintf(b, sizeof(b), tr("RAM-Auslastung:       %.1f %%"), pcStats.ram); M5.Display.drawString(b, CONT_X + 20, y); y += 56;
    if (pcStats.ramTotal) snprintf(b, sizeof(b), tr("Arbeitsspeicher:      %lu / %lu MB"), (unsigned long)pcStats.ramUsed, (unsigned long)pcStats.ramTotal);
    else snprintf(b, sizeof(b), tr("Arbeitsspeicher:      keine Daten"));
    M5.Display.drawString(b, CONT_X + 20, y); y += 56;
    if (pcStats.cpuTemp > -100) snprintf(b, sizeof(b), tr("CPU-Temperatur:       %.1f C"), pcStats.cpuTemp);
    else snprintf(b, sizeof(b), tr("CPU-Temperatur:       nicht verfuegbar"));
    M5.Display.drawString(b, CONT_X + 20, y); y += 56;
    if (pcStats.gpu >= 0) snprintf(b, sizeof(b), tr("GPU-Auslastung:       %.1f %%"), pcStats.gpu);
    else snprintf(b, sizeof(b), tr("GPU-Auslastung:       nicht verfuegbar"));
    M5.Display.drawString(b, CONT_X + 20, y); y += 56;
    if (pcStats.gpuTemp > -100) snprintf(b, sizeof(b), tr("GPU-Temperatur:       %.1f C"), pcStats.gpuTemp);
    else snprintf(b, sizeof(b), tr("GPU-Temperatur:       nicht verfuegbar"));
    M5.Display.drawString(b, CONT_X + 20, y); y += 56;
    snprintf(b, sizeof(b), tr("Laufzeit:             %lu Sekunden"), (unsigned long)pcStats.uptime); M5.Display.drawString(b, CONT_X + 20, y);
  } else {
    M5.Display.drawString(tr("1. USB-Kabel mit dem Windows-PC verbinden."), CONT_X + 20, y); y += 58;
    M5.Display.drawString(tr("2. PADD_Windows11_Link.py starten."), CONT_X + 20, y); y += 58;
    M5.Display.drawString(tr("3. Den passenden COM-Port auswaehlen."), CONT_X + 20, y); y += 58;
    M5.Display.drawString(tr("Serielle Verbindung: 115200 Baud / JSON"), CONT_X + 20, y);
  }
  addBtn(CONT_X + 20, H - 105, 260, 62, tr("ZURUECK"), C_BLUE, ID_PCBACK);
}

// =====================================================
//  UHR (LCARS-Stil, Schrift Antonio als VLW von der SD-Karte)
//  Dateien: /fonts/Antonio-Bold-170.vlw (Uhrzeit), /fonts/Antonio-Bold-42.vlw (Texte)
//  Fehlen die Dateien, wird die eingebaute Schrift verwendet.
// =====================================================
static bool     clkFontsTried = false;
static int      clkLastSec   = -1;

// ---- Eigener Schriftzeichner fuer die VLW-Dateien (Antonio von der SD-Karte) ----
// Liest das VLW-Format selbst und zeichnet die Zeichen pixelweise in den Zeichenpuffer.
// Der eingebaute VLW-Lader von M5GFX hat beim Oeffnen der Uhr einen Neustart ausgeloest.
static Vlw clkBig, clkSmall, clkHuge;   // Uhrzeit, Texte, Uhrzeit im Vollbild (optional)

static uint32_t vBE(const uint8_t* p) {
  return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

static bool vlwLoad(Vlw& f, const char* path) {
  if (!sdfs) return false;
  File fl = sdfs->open(path);
  if (!fl) return false;
  size_t n = fl.size();
  if (n < 64 || n > 4000000) { fl.close(); return false; }
  uint8_t* b = (uint8_t*)ps_malloc(n);
  if (!b) { fl.close(); return false; }
  size_t got = fl.read(b, n);
  fl.close();
  int cnt = (int)vBE(b);
  if (got != n || cnt <= 0 || cnt > 1000 || vBE(b + 4) != 11 || 24 + (size_t)cnt * 28 > n) { free(b); return false; }
  uint32_t* off = (uint32_t*)ps_malloc(cnt * sizeof(uint32_t));
  if (!off) { free(b); return false; }
  size_t pos = 24 + (size_t)cnt * 28;
  for (int i = 0; i < cnt; i++) {
    const uint8_t* g = b + 24 + (size_t)i * 28;
    off[i] = (uint32_t)pos;
    pos += (size_t)vBE(g + 4) * (size_t)vBE(g + 8);
    if (pos > n) { free(b); free(off); return false; }
  }
  f.data = b;
  f.n = cnt;
  f.size = (int)vBE(b + 8);
  f.asc = (int)vBE(b + 16);
  f.desc = (int)vBE(b + 20);
  f.off = off;
  return true;
}

static int vlwIdx(const Vlw& f, uint32_t cp) {
  int lo = 0, hi = f.n - 1;
  while (lo <= hi) {
    int mid = (lo + hi) / 2;
    uint32_t c = vBE(f.data + 24 + (size_t)mid * 28);
    if (c == cp) return mid;
    if (c < cp) lo = mid + 1; else hi = mid - 1;
  }
  return -1;
}

static int vlwWidth(const Vlw& f, const char* s) {
  int w = 0;
  for (; *s; s++) {
    int i = vlwIdx(f, (uint8_t)*s);
    if (i >= 0) w += (int32_t)vBE(f.data + 24 + (size_t)i * 28 + 12);
  }
  return w;
}

// Hoehe der Grossbuchstaben (oder Ziffern): fuer die Ausrichtung "oben"
static int vlwCap(const Vlw& f) {
  int i = vlwIdx(f, 'H');
  if (i < 0) i = vlwIdx(f, '0');
  if (i < 0) return f.size * 7 / 10;
  return (int32_t)vBE(f.data + 24 + (size_t)i * 28 + 16);
}

static uint16_t vlwBlend(uint16_t bg, uint16_t fg, int a) {
  int br = (bg >> 11) & 31, bgn = (bg >> 5) & 63, bb = bg & 31;
  int fr = (fg >> 11) & 31, fgn = (fg >> 5) & 63, fb = fg & 31;
  int r = (fr * a + br * (255 - a)) / 255;
  int g = (fgn * a + bgn * (255 - a)) / 255;
  int bl = (fb * a + bb * (255 - a)) / 255;
  return (uint16_t)((r << 11) | (g << 5) | bl);
}

static lgfx::LGFXBase* clkTgt = &cv;   // Ziel der Uhr: normaler Puffer oder Vollbild-Puffer

static inline int vlwA(const uint8_t* bm, int w, int h, int x, int y) {
  if (x < 0) x = 0; else if (x >= w) x = w - 1;
  if (y < 0) y = 0; else if (y >= h) y = h - 1;
  return bm[y * w + x];
}

// Zeichnet Text mit der VLW-Schrift, optional vergroessert (sc > 1, weiche Kanten per Interpolation)
static void vlwDraw(const Vlw& f, const char* s, int x, int baseY, uint16_t fg, uint16_t bg, float sc = 1.0f) {
  lgfx::LGFXBase& g = *clkTgt;
  const int GW = g.width(), GH = g.height();
  float pen = (float)x;
  for (; *s; s++) {
    int i = vlwIdx(f, (uint8_t)*s);
    if (i < 0) continue;
    const uint8_t* gl = f.data + 24 + (size_t)i * 28;
    int h = (int32_t)vBE(gl + 4), w = (int32_t)vBE(gl + 8), adv = (int32_t)vBE(gl + 12);
    int up = (int32_t)vBE(gl + 16), left = (int32_t)vBE(gl + 20);
    const uint8_t* bm = f.data + f.off[i];
    if (w > 0 && h > 0) {
      int dw = (int)ceilf(w * sc), dh = (int)ceilf(h * sc);
      int ox = (int)lroundf(pen + left * sc), oy = baseY - (int)lroundf(up * sc);
      for (int dy = 0; dy < dh; dy++) {
        int py = oy + dy;
        if (py < 0 || py >= GH) continue;
        float sy = (dy + 0.5f) / sc - 0.5f;
        int y0 = (int)floorf(sy);
        float fy = sy - y0;
        int run = -1;
        for (int dx = 0; dx <= dw; dx++) {
          int a = 0;
          if (dx < dw) {
            float sx = (dx + 0.5f) / sc - 0.5f;
            int x0 = (int)floorf(sx);
            float fx = sx - x0;
            float top = vlwA(bm, w, h, x0, y0) * (1 - fx) + vlwA(bm, w, h, x0 + 1, y0) * fx;
            float bot = vlwA(bm, w, h, x0, y0 + 1) * (1 - fx) + vlwA(bm, w, h, x0 + 1, y0 + 1) * fx;
            a = (int)(top * (1 - fy) + bot * fy + 0.5f);
          }
          if (dx < dw && a >= 248) { if (run < 0) run = dx; continue; }
          if (run >= 0) {                                   // zusammenhaengende volle Pixel als eine Linie
            int xs = ox + run, xe = ox + dx - 1;
            if (xs < 0) xs = 0;
            if (xe >= GW) xe = GW - 1;
            if (xe >= xs) g.drawFastHLine(xs, py, xe - xs + 1, fg);
            run = -1;
          }
          if (dx < dw && a >= 8) {
            int px = ox + dx;
            if (px >= 0 && px < GW) g.drawPixel(px, py, vlwBlend(bg, fg, a));
          }
        }
      }
    }
    pen += adv * sc;
  }
}

// Vollbild-Puffer (ganzer Bildschirm, im PSRAM), nur fuer die Vollbild-Uhr
static M5Canvas clkFs(&M5.Display);
static bool clkFsTried = false, clkFsOk = false;
static bool clkFsEnsure() {
  if (clkFsTried) return clkFsOk;
  clkFsTried = true;
  clkFs.setPsram(true);
  clkFs.setColorDepth(16);
  clkFsOk = clkFs.createSprite(W, H);
  return clkFsOk;
}

// ---- Vollbild-Uhr: grosse Ziffern einmal vergroessern und als kleine Bilder merken ----
// Das Vergroessern jeder Ziffer ist rechenintensiv. Wuerde man es jede Sekunde neu machen, bliebe die
// Hauptschleife stecken und ein Tipp auf den Bildschirm wuerde nicht mehr erkannt.
static ClkG clkG[11];                    // 0-9 und Doppelpunkt
static float clkGScale = 0;
static const Vlw* clkGFont = nullptr;
static char clkFsKey[200] = "";          // Inhalt, der gerade im Vollbild-Puffer steht

static int clkGIdx(char c) { return c == ':' ? 10 : ((c >= '0' && c <= '9') ? c - '0' : -1); }

static void clkGFree() {
  for (auto& g : clkG) {
    if (g.s) { g.s->deleteSprite(); delete g.s; g.s = nullptr; }
    g.ready = false;
  }
}

static ClkG* clkGet(const Vlw& f, char c, float sc) {
  int k = clkGIdx(c);
  if (k < 0) return nullptr;
  if (clkGScale != sc || clkGFont != &f) { clkGFree(); clkGScale = sc; clkGFont = &f; }
  ClkG& g = clkG[k];
  if (g.ready) return &g;
  int i = vlwIdx(f, (uint8_t)c);
  if (i < 0) return nullptr;
  const uint8_t* gl = f.data + 24 + (size_t)i * 28;
  int h = (int32_t)vBE(gl + 4), w = (int32_t)vBE(gl + 8);
  g.adv = (int32_t)vBE(gl + 12) * sc;
  g.up = (int)lroundf((int32_t)vBE(gl + 16) * sc);
  g.left = (int)lroundf((int32_t)vBE(gl + 20) * sc);
  if (w > 0 && h > 0) {
    M5Canvas* sp = new M5Canvas(&M5.Display);
    sp->setPsram(true);
    sp->setColorDepth(16);
    if (!sp->createSprite((int)ceilf(w * sc) + 2, (int)ceilf(h * sc) + 2)) { delete sp; return nullptr; }
    sp->fillScreen(C_BG);
    lgfx::LGFXBase* keep = clkTgt;
    clkTgt = sp;
    char one[2] = {c, 0};
    vlwDraw(f, one, -g.left, g.up, C_ORANGE, C_BG, sc);
    clkTgt = keep;
    g.s = sp;
  }
  g.ready = true;
  return &g;
}

// Zeichnet die grosse Uhrzeit aus den gemerkten Ziffern in den Vollbild-Puffer
static void clkDrawBigTime(const Vlw& f, const char* s, int x, int base, float sc) {
  float pen = (float)x;
  for (; *s; s++) {
    ClkG* g = clkGet(f, *s, sc);
    if (g) {
      if (g->s) g->s->pushSprite(&clkFs, (int)lroundf(pen) + g->left, base - g->up, (uint16_t)C_BG);
      pen += g->adv;
    } else {                              // Zeichen ohne Bild (z. B. "-"): direkt zeichnen
      char one[2] = {*s, 0};
      lgfx::LGFXBase* keep = clkTgt;
      clkTgt = &clkFs;
      vlwDraw(f, one, (int)lroundf(pen), base, C_ORANGE, C_BG, sc);
      clkTgt = keep;
      pen += vlwWidth(f, one) * sc;
    }
  }
}

static void clkLoadFonts() {
  if (clkFontsTried || !sdfs) return;
  clkFontsTried = true;
  vlwLoad(clkBig,   "/fonts/Antonio-Bold-170.vlw");
  vlwLoad(clkSmall, "/fonts/Antonio-Bold-42.vlw");
  vlwLoad(clkHuge,  "/fonts/Antonio-Bold-300.vlw");   // optional
}

enum { CK_BL, CK_TL, CK_TC };   // Ausrichtung: unten links (Grundlinie), oben links, oben Mitte

static const Vlw* clkVlw(int sel, bool full, bool ja) {   // sel 0 = Uhrzeit, 1 = Text
  if (sel == 0) {
    if (full && clkHuge.data) return &clkHuge;
    return clkBig.data ? &clkBig : nullptr;
  }
  if (ja) return nullptr;
  return clkSmall.data ? &clkSmall : nullptr;
}

// Ersatzschrift, solange die Antonio-Dateien fehlen
static void clkFallbackFont(int sel, bool full, bool ja) {
  clkTgt->setTextSize(1);
  if (sel == 0) { clkTgt->setFont(&fonts::FreeSansBold24pt7b); clkTgt->setTextSize(full ? 6 : 4); }
  else          uiFont(*clkTgt, 18, true, ja);
}

static int clkW(int sel, bool full, bool ja, const char* s) {
  const Vlw* f = clkVlw(sel, full, ja);
  if (f) return vlwWidth(*f, s);
  clkFallbackFont(sel, full, ja);
  return clkTgt->textWidth(s);
}

static void clkT(int sel, bool full, bool ja, const char* s, int x, int y, int datum, uint16_t col, float sc = 1.0f) {
  const Vlw* f = clkVlw(sel, full, ja);
  if (f) {
    if (datum == CK_TC) x -= (int)(vlwWidth(*f, s) * sc / 2);
    int base = (datum == CK_BL) ? y : y + (int)(vlwCap(*f) * sc);
    vlwDraw(*f, s, x, base, col, C_BG, sc);
    return;
  }
  clkFallbackFont(sel, full, ja);
  clkTgt->setTextDatum(datum == CK_BL ? bottom_left : (datum == CK_TL ? top_left : top_center));
  clkTgt->setTextColor(col);
  clkTgt->drawString(s, x, y);
}

// Zeichnet die Uhr in den Inhaltsbereich (normal) bzw. mittig auf den ganzen Bildschirm (Vollbild)
void drawClock() {
  clkLoadFonts();
  auto dt = M5.Rtc.getDateTime();
  if (dt.time.seconds == clkLastSec) return;
  clkLastSec = dt.time.seconds;

  bool full  = (page == PAGE_CLOCKFULL);
  bool valid = dt.date.year >= 2024;
  bool ja    = (lang == LANG_JA);
  struct tm t = {};
  t.tm_year = dt.date.year - 1900; t.tm_mon = dt.date.month - 1; t.tm_mday = dt.date.date;
  mktime(&t);
  float stardate = (dt.date.year - 2000) * 1000.0f + (t.tm_yday / 365.0f) * 1000.0f;   // wie in der Kopfzeile

  static const char* WD_DE[7] = {"SONNTAG", "MONTAG", "DIENSTAG", "MITTWOCH", "DONNERSTAG", "FREITAG", "SAMSTAG"};
  static const char* WD_EN[7] = {"SUNDAY", "MONDAY", "TUESDAY", "WEDNESDAY", "THURSDAY", "FRIDAY", "SATURDAY"};
  static const char* WD_JA[7] = {"日", "月", "火", "水", "木", "金", "土"};
  static const char* MO_DE[12] = {"JANUAR", "FEBRUAR", "MAERZ", "APRIL", "MAI", "JUNI", "JULI", "AUGUST", "SEPTEMBER", "OKTOBER", "NOVEMBER", "DEZEMBER"};
  static const char* MO_EN[12] = {"JANUARY", "FEBRUARY", "MARCH", "APRIL", "MAY", "JUNE", "JULY", "AUGUST", "SEPTEMBER", "OCTOBER", "NOVEMBER", "DECEMBER"};

  char timeBuf[16], secBuf[8], dateBuf[96], sdBuf[48];
  if (valid) { snprintf(timeBuf, sizeof(timeBuf), "%02d:%02d", dt.time.hours, dt.time.minutes); snprintf(secBuf, sizeof(secBuf), ":%02d", dt.time.seconds); }
  else       { snprintf(timeBuf, sizeof(timeBuf), "--:--"); snprintf(secBuf, sizeof(secBuf), ":--"); }
  if (!valid)               snprintf(dateBuf, sizeof(dateBuf), "---");
  else if (ja)              snprintf(dateBuf, sizeof(dateBuf), "%d年%d月%d日  %s曜日", dt.date.year, dt.date.month, dt.date.date, WD_JA[t.tm_wday]);
  else if (lang == LANG_DE) snprintf(dateBuf, sizeof(dateBuf), "%s, %d. %s %d", WD_DE[t.tm_wday], dt.date.date, MO_DE[dt.date.month - 1], dt.date.year);
  else                      snprintf(dateBuf, sizeof(dateBuf), "%s %d %s %d", WD_EN[t.tm_wday], dt.date.date, MO_EN[dt.date.month - 1], dt.date.year);
  if (valid) snprintf(sdBuf, sizeof(sdBuf), "%s %.1f", tr("STERNZEIT"), stardate);
  else       snprintf(sdBuf, sizeof(sdBuf), "%s ---", tr("STERNZEIT"));

  bool useFs = full && clkFsEnsure();
  clkTgt = useFs ? (lgfx::LGFXBase*)&clkFs : (lgfx::LGFXBase*)&cv;
  const int TW = clkTgt->width();
  const int TH = clkTgt->height();
  const Vlw* ftime = clkVlw(0, full, false);
  const Vlw* fsmall = clkVlw(1, full, false);
  bool fsFast = useFs && ftime;           // Vollbild mit Schrift: nur das Noetige neu zeichnen
  if (!fsFast) clkTgt->fillScreen(C_BG);
  if (!full) {
    lcFill(cv, 0, 0, 260, 26, 13, C_ORANGE);
    lcFill(cv, 270, 0, 120, 26, 13, C_PEACH);
    lcFill(cv, 400, 0, CW - 400, 26, 13, C_PURPLE);
  }
  if (useFs && !fsFast) {   // LCARS-Balken oben und unten (Ersatzschrift)
    int bw = TW / 3;
    lcFill(clkFs, 0, 0, bw, 26, 13, C_ORANGE);
    lcFill(clkFs, bw + 10, 0, bw / 2, 26, 13, C_PEACH);
    lcFill(clkFs, bw + bw / 2 + 20, 0, TW - (bw + bw / 2 + 20), 26, 13, C_PURPLE);
    lcFill(clkFs, 0, TH - 26, TW - (bw + bw / 2 + 20), 26, 13, C_PURPLE);
    lcFill(clkFs, TW - (bw + bw / 2 + 10), TH - 26, bw / 2, 26, 13, C_PEACH);
    lcFill(clkFs, TW - bw, TH - 26, bw, 26, 13, C_ORANGE);
  }

  if (fsFast) {
    // Vollbild: Uhrzeit so gross wie moeglich (max. 3-fach), Datum und Sternzeit in doppelter Groesse darunter
    const float ts = fsmall ? 2.0f : 1.0f;                         // Massstab der Texte
    float tw0 = (float)vlwWidth(*ftime, timeBuf);
    float sw0 = fsmall ? (float)vlwWidth(*fsmall, secBuf) : 0.0f;
    float cap0 = (float)vlwCap(*ftime);
    float textCap = fsmall ? vlwCap(*fsmall) * ts : 30.0f;
    float scW = (TW * 0.94f - 24.0f - sw0 * ts) / tw0;
    float scH = (TH - 52.0f - 40.0f - (textCap * 2.0f + 70.0f)) / cap0;
    float sc = fminf(3.0f, fminf(scW, scH));
    if (sc < 1.0f) sc = 1.0f;
    float capT = cap0 * sc;
    float blockH = capT + 40.0f + textCap + 28.0f + textCap;
    int timeBase = (int)((TH - blockH) / 2.0f + capT);
    int x0 = (int)((TW - (tw0 * sc + 24.0f + sw0 * ts)) / 2.0f);
    int secX = x0 + (int)(tw0 * sc) + 24;

    char key[200];
    snprintf(key, sizeof(key), "%s|%s|%s|%d", timeBuf, dateBuf, sdBuf, (int)lang);
    bool redrawAll = strcmp(key, clkFsKey) != 0;
    if (redrawAll) {                                               // nur bei Minutenwechsel (oder beim Oeffnen)
      strlcpy(clkFsKey, key, sizeof(clkFsKey));
      clkFs.fillScreen(C_BG);
      int bw = TW / 3;
      lcFill(clkFs, 0, 0, bw, 26, 13, C_ORANGE);
      lcFill(clkFs, bw + 10, 0, bw / 2, 26, 13, C_PEACH);
      lcFill(clkFs, bw + bw / 2 + 20, 0, TW - (bw + bw / 2 + 20), 26, 13, C_PURPLE);
      lcFill(clkFs, 0, TH - 26, TW - (bw + bw / 2 + 20), 26, 13, C_PURPLE);
      lcFill(clkFs, TW - (bw + bw / 2 + 10), TH - 26, bw / 2, 26, 13, C_PEACH);
      lcFill(clkFs, TW - bw, TH - 26, bw, 26, 13, C_ORANGE);
      clkDrawBigTime(*ftime, timeBuf, x0, timeBase, sc);
      clkT(1, true, ja, dateBuf, TW / 2, timeBase + 40, CK_TC, C_PEACH, ts);
      clkT(1, true, ja, sdBuf, TW / 2, timeBase + 40 + (int)textCap + 28, CK_TC, C_PURPLE, ts);
    }
    // Sekunden: nur dieses kleine Feld neu zeichnen
    int rx = secX - 6, rw = (int)(sw0 * ts) + 24;
    int rh = (int)textCap + 20, ry = timeBase - (int)textCap - 10;
    if (rx < 0) rx = 0;
    if (rx + rw > TW) rw = TW - rx;
    clkFs.fillRect(rx, ry, rw, rh, C_BG);
    if (fsmall) vlwDraw(*fsmall, secBuf, secX, timeBase, C_PEACH, C_BG, ts);
    if (redrawAll) {
      clkFs.pushSprite(0, 0);
    } else {
      M5.Display.setClipRect(rx, ry, rw, rh);
      clkFs.pushSprite(0, 0);
      M5.Display.clearClipRect();
    }
  } else {
    // Breiten messen, damit Uhrzeit + Sekunden im Vollbild mittig stehen
    int tw = clkW(0, full, false, timeBuf);
    int sw = clkW(1, full, false, secBuf);
    int x0 = full ? (TW - (tw + 16 + sw)) / 2 : 20;
    int timeY = full ? 330 : 250;
    clkT(0, full, false, timeBuf, x0, timeY, CK_BL, C_ORANGE);
    clkT(1, full, false, secBuf, x0 + tw + 16, timeY, CK_BL, C_PEACH);

    // Datum + Sternzeit
    int tx = full ? TW / 2 : 20;
    int dm = full ? CK_TC : CK_TL;
    clkT(1, full, ja, dateBuf, tx, full ? 355 : 280, dm, C_PEACH);
    clkT(1, full, ja, sdBuf, tx, full ? 420 : 345, dm, C_PURPLE);
  }

  if (!full) {
    // Wecker / Timer kurz anzeigen
    {
      char ib[80];
      int iy = 395;
      cv.setTextDatum(top_left);
      cv.setTextColor(C_PEACH);
      if (alMode) {
        snprintf(ib, sizeof(ib), "%s %02d:%02d  %s%s", tr("WECKER"), alHour, alMin, alMode == 1 ? tr("TAEGLICH") : tr("WERKTAGS"), alSound ? "  RADIO" : "");
        clkT(1, false, ja, ib, 20, iy, CK_TL, C_PEACH);
        iy += 40;
      }
      if (tmRunning) {
        int32_t d = (int32_t)(tmEndMs - millis());
        int s = d > 0 ? (int)((d + 999) / 1000) : 0;
        snprintf(ib, sizeof(ib), "%s %02d:%02d", tr("TIMER"), s / 60, s % 60);
        clkT(1, false, ja, ib, 20, iy, CK_TL, C_PEACH);
      }
    }
    // Hinweis, falls die Schriftdateien fehlen
    if (!clkBig.data || !clkSmall.data) {
      uiFont(cv, 12, false);
      cv.setTextSize(1);
      cv.setTextColor(C_DIM);
      cv.setTextDatum(bottom_left);
      cv.drawString("/fonts/Antonio-Bold-170.vlw + -42.vlw", 20, CH - 70);
    }
    // Dekorative Balken unten
    int cx = 20, cy = CH - 50;
    uint16_t cols[] = {C_ORANGE, C_PEACH, C_PURPLE, C_BLUE, C_ORANGE};
    int widths[]    = {260, 120, 200, 90, 160};
    for (int i = 0; i < 5; i++) {
      lcFill(cv, cx, cy, widths[i], 36, 18, cols[i]);
      cx += widths[i] + 10;
    }
    // Vollbild-Knopf (die Tastflaeche wird in drawClockPage() angelegt)
    cvPill(CW - 280, CH - 60, 260, 56, C_BLUE, tr("VOLLBILD"));
    cvPill(CW - 280, CH - 128, 260, 56, C_ORANGE, tr("ZEIT STELLEN"));
    cvPill(CW - 280, CH - 196, 260, 56, C_PURPLE, tr("WECKER/TIMER"));
    {
      const char* st = nullptr;
      uint16_t sc = C_PEACH;
      if (timeState == 1) st = tr("ABGLEICH LAEUFT...");
      else if (timeState == 2 && millis() - timeStateMs < 8000) st = tr("ZEIT GESTELLT");
      else if (timeState == 3 && millis() - timeStateMs < 8000) { st = tr("ABGLEICH FEHLGESCHLAGEN"); sc = C_RED; }
      if (st) {
        uiFont(cv, 18, true);
        cv.setTextDatum(middle_right);
        cv.setTextColor(sc);
        cv.drawString(st, CW - 300, CH - 100);
      }
    }
  }

  clkTgt->setTextSize(1);
  clkTgt = &cv;
  if (fsFast) { }
  else if (useFs) clkFs.pushSprite(0, 0);
  else if (full) cv.pushSprite((W - CW) / 2, (H - CH) / 2);
  else pushCv();
}

void drawClockPage() {
  drawFrame(tr("ZEITSYNCHRONISATION"));
  drawHeaderStatus();
  buttons.push_back({CONT_X + CW - 280, CONT_Y + CH - 60, 260, 56, "", C_DIM, ID_CLOCKFULL});
  buttons.push_back({CONT_X + CW - 280, CONT_Y + CH - 128, 260, 56, "", C_DIM, ID_TIMESYNC});
  buttons.push_back({CONT_X + CW - 280, CONT_Y + CH - 196, 260, 56, "", C_DIM, ID_ALARMPAGE});
  clkLastSec = -1;
  drawClock();
}

// Vollbild: ganzer Bildschirm, ein Tipp irgendwo beendet ihn
void drawClockFullPage() {
  buttons.clear();
  M5.Display.fillScreen(C_BG);
  int bw = W / 3;
  lcFill(M5.Display, 0, 0, bw, 26, 13, C_ORANGE);
  lcFill(M5.Display, bw + 10, 0, bw / 2, 26, 13, C_PEACH);
  lcFill(M5.Display, bw + bw / 2 + 20, 0, W - (bw + bw / 2 + 20), 26, 13, C_PURPLE);
  lcFill(M5.Display, 0, H - 26, W - (bw + bw / 2 + 20), 26, 13, C_PURPLE);
  lcFill(M5.Display, W - (bw + bw / 2 + 10), H - 26, bw / 2, 26, 13, C_PEACH);
  lcFill(M5.Display, W - bw, H - 26, bw, 26, 13, C_ORANGE);
  buttons.push_back({0, 0, W, H, "", C_DIM, ID_CLOCKEXIT});
  clkFsKey[0] = 0;
  clkLastSec = -1;
  drawClock();
}

// =====================================================
//  WECKER & TIMER
// =====================================================
void drawAlarmBody() {
  bool ja = (lang == LANG_JA);
  cv.fillScreen(C_BG);

  // Ueberschriften
  uiFont(cv, 24, true, ja);
  cv.setTextDatum(top_left);
  cv.setTextColor(C_ORANGE);
  cv.drawString(tr("WECKER"), 0, 0);
  cv.setTextColor(C_BLUE);
  cv.drawString(tr("TIMER"), 510, 0);

  // Grosse Zeitanzeigen
  char buf[24];
  cv.setFont(&fonts::FreeSansBold24pt7b);
  cv.setTextSize(2);
  cv.setTextDatum(middle_center);
  snprintf(buf, sizeof(buf), "%02d:%02d", alHour, alMin);
  cv.setTextColor(alMode ? C_ORANGE : C_PEACH);
  cv.drawString(buf, 235, 98);
  int rem;
  if (tmRunning) { int32_t d = (int32_t)(tmEndMs - millis()); rem = d > 0 ? (int)((d + 999) / 1000) : 0; }
  else rem = (int)((tmRemainMs + 999) / 1000);
  snprintf(buf, sizeof(buf), "%02d:%02d", rem / 60, rem % 60);
  if (tmRinging) cv.setTextColor(((millis() / 500) & 1) ? C_RED : C_PEACH);
  else           cv.setTextColor(tmRunning ? C_BLUE : C_PEACH);
  cv.drawString(buf, 745, 98);
  cv.setTextSize(1);

  // Wecker: Stunden und Minuten
  cvPill(0,   165, 107, 56, C_PURPLE, "+ H");
  cvPill(121, 165, 107, 56, C_PURPLE, "- H");
  cvPill(242, 165, 107, 56, C_BLUE,   "+ 5M");
  cvPill(363, 165, 107, 56, C_BLUE,   "- 5M");
  cvPill(0,   231, 228, 56, C_BLUE,   "+ 1M");
  cvPill(242, 231, 228, 56, C_BLUE,   "- 1M");
  cvPill(0, 300, 470, 70, alRadioOn ? C_RED : (alMode ? C_ORANGE : C_DIM),
         alRadioOn ? tr("RADIO-WECKER STOPP") : (alMode == 0 ? tr("AUS") : (alMode == 1 ? tr("TAEGLICH") : tr("WERKTAGS"))));

  // Signal: Roter Alarm oder Radio mit festem Sender
  cvPill(0, 380, 228, 56, alSound ? C_ORANGE : C_PURPLE, alSound ? tr("TON: RADIO") : tr("TON: ALARM"));
  if (alSound) {
    cvPill(242, 380, 56, 56, C_BLUE, "<");
    cvPill(306, 380, 56, 56, C_BLUE, ">");
    uiFont(cv, 12, false, ja);
    cv.setTextDatum(middle_left);
    cv.setTextColor(C_PEACH);
    String sb = String(tr("SENDER")) + " " + String(alRadio + 1) + ": " + (radio[alRadio].url[0] ? foldText(radio[alRadio].name) : String("-"));
    cv.drawString(sb, 0, 458);
  }

  // Timer
  cvPill(510, 165, 148, 56, C_PURPLE, "+1 MIN");
  cvPill(671, 165, 148, 56, C_PURPLE, "+5 MIN");
  cvPill(832, 165, 148, 56, C_PURPLE, "+10 MIN");
  cvPill(510, 231, 228, 56, tmRinging ? C_RED : C_ORANGE,
         tmRinging ? tr("STOPP") : (tmRunning ? tr("PAUSE") : tr("START")));
  cvPill(752, 231, 218, 56, C_BLUE, tr("RESET"));
  if (tmRinging) {
    uiFont(cv, 24, true, ja);
    cv.setTextDatum(top_left);
    cv.setTextColor(C_RED);
    cv.drawString(tr("TIMER ABGELAUFEN"), 510, 305);
  }
  drawSleepPart();   // Einschlaf-Timer (11_Extras.ino)

  // Dekorative Balken unten
  int cx = 0, cy = CH - 50;
  uint16_t cols[] = {C_ORANGE, C_PEACH, C_PURPLE, C_BLUE};
  int widths[]    = {260, 120, 200, 90};
  for (int i = 0; i < 4; i++) {
    lcFill(cv, cx, cy, widths[i], 36, 18, cols[i]);
    cx += widths[i] + 10;
  }
  pushCv();
}

void drawAlarmPage() {
  drawFrame(tr("WECKER/TIMER"));
  drawHeaderStatus();
  auto B = [&](int x, int y, int w, int h, int id) {
    buttons.push_back({CONT_X + x, CONT_Y + y, w, h, "", C_DIM, id});
  };
  B(0, 165, 107, 56, ID_AL_HP);   B(121, 165, 107, 56, ID_AL_HM);
  B(242, 165, 107, 56, ID_AL_M5P); B(363, 165, 107, 56, ID_AL_M5M);
  B(0, 231, 228, 56, ID_AL_M1P);  B(242, 231, 228, 56, ID_AL_M1M);
  B(0, 300, 470, 70, ID_AL_MODE);
  B(0, 380, 228, 56, ID_AL_SND);  B(242, 380, 56, 56, ID_AL_SELM);  B(306, 380, 56, 56, ID_AL_SELP);
  B(510, 165, 148, 56, ID_TM_1);  B(671, 165, 148, 56, ID_TM_5);  B(832, 165, 148, 56, ID_TM_10);
  B(510, 231, 228, 56, ID_TM_START); B(752, 231, 218, 56, ID_TM_RESET);
  B(510, 395, 110, 56, ID_SL_15); B(630, 395, 110, 56, ID_SL_30); B(750, 395, 110, 56, ID_SL_60); B(870, 395, 110, 56, ID_SL_OFF);
  drawAlarmBody();
}

// ---- Radio-Wecker: statt Rotem Alarm einen festen Radiosender starten ----
int radioNextSlot(int from, int dir) {
  for (int k = 1; k <= RADIO_N; k++) {
    int s = ((from + dir * k) % RADIO_N + RADIO_N) % RADIO_N;
    if (radio[s].url[0]) return s;
  }
  return from;
}

void alVolRestore() {
  if (alVolBackup >= 0 && musicVolume == 100) { musicVolume = alVolBackup; volume = musicVolume; }
  alVolBackup = -1;
}

void alRadioStop() {
  alRadioOn = false;
  stopPlayback();
  alVolRestore();
}

void alRadioFire() {
  alRadioOn = true;
  alRadioStart = millis();
  alErrSince = 0;
  alTries = 0;
  alVolBackup = -1;
  if (musicVolume < 100) { alVolBackup = musicVolume; musicVolume = 100; volume = 100; }   // ein Wecker darf nicht stumm sein
  ssWake();
  if (micMode) { micStop(); micMode = false; }
  startRadio(alRadio);
  if (page != PAGE_ALARM && page != PAGE_KEYBOARD) switchPage(PAGE_ALARM);
  else if (page == PAGE_ALARM) drawAlarmBody();
}

// Wird alle 500 ms aufgerufen, solange der Radio-Wecker klingelt
void alRadioWatch(uint32_t now) {
  bool changed = false;
  if (radioIdx < 0) { alRadioOn = false; alVolRestore(); changed = true; }                // Radio wurde woanders gestoppt
  else if (now - alRadioStart > 3600000UL) { alRadioStop(); changed = true; }              // nach 1 Stunde von selbst aus
  else if (radioState == 3) {                                                              // Verbindung fehlgeschlagen
    if (!alErrSince) alErrSince = now;
    if (now - alErrSince > 4000) {
      alErrSince = 0;
      if (alTries < 3) { alTries++; startRadio(alRadio); }
      else { alRadioStop(); RedAlert::start(); changed = true; }                           // Notloesung: Roter Alarm
    }
  } else alErrSince = 0;
  if (changed && page == PAGE_ALARM) drawAlarmBody();
}

void alarmButton(int id) {
  switch (id) {
    case ID_AL_HP:  alHour = (alHour + 1) % 24;  break;
    case ID_AL_HM:  alHour = (alHour + 23) % 24; break;
    case ID_AL_M5P: alMin = (alMin + 5) % 60;    break;
    case ID_AL_M5M: alMin = (alMin + 55) % 60;   break;
    case ID_AL_M1P: alMin = (alMin + 1) % 60;    break;
    case ID_AL_M1M: alMin = (alMin + 59) % 60;   break;
    case ID_AL_MODE:
      if (alRadioOn) { alRadioStop(); drawAlarmBody(); return; }   // Radio-Wecker beenden (heute nicht erneut)
      alMode = (alMode + 1) % 3;
      break;
    case ID_AL_SND:
      alSound = alSound ? 0 : 1;
      if (alSound && !radio[alRadio].url[0]) alRadio = radioNextSlot(alRadio, 1);
      break;
    case ID_AL_SELM: if (alSound) alRadio = radioNextSlot(alRadio, -1); break;
    case ID_AL_SELP: if (alSound) alRadio = radioNextSlot(alRadio, 1);  break;
    case ID_TM_1: case ID_TM_5: case ID_TM_10: {
      if (tmRinging) break;
      uint32_t add = (id == ID_TM_1 ? 1 : (id == ID_TM_5 ? 5 : 10)) * 60000UL;
      if (tmRunning) tmEndMs += add;
      else {
        tmRemainMs += add;
        if (tmRemainMs > 5999000UL) tmRemainMs = 5999000UL;
        tmSetSec = tmRemainMs / 1000;
      }
      break;
    }
    case ID_TM_START:
      if (tmRinging) { tmRinging = false; tmRemainMs = tmSetSec * 1000UL; }
      else if (tmRunning) { int32_t d = (int32_t)(tmEndMs - millis()); tmRemainMs = d > 0 ? (uint32_t)d : 0; tmRunning = false; }
      else if (tmRemainMs > 0) { tmEndMs = millis() + tmRemainMs; tmRunning = true; }
      break;
    case ID_TM_RESET:
      tmRunning = false; tmRinging = false; tmRemainMs = tmSetSec * 1000UL;
      break;
  }
  if (id >= ID_AL_HP && id <= ID_AL_MODE) alLastDay = -1;   // nach einer Aenderung darf der Wecker heute noch klingeln
  saveUiPrefs();
  drawAlarmBody();
}

// Wird in loop() aufgerufen: loest Wecker (Roter Alarm) und Timer aus
void alarmTick() {
  static uint32_t lastChk = 0;
  uint32_t now = millis();
  if (now - lastChk < 500) return;
  lastChk = now;

  if (alRadioOn) alRadioWatch(now);
  if (alMode != 0) {
    auto dt = M5.Rtc.getDateTime();
    if (dt.date.year >= 2024 && dt.time.hours == alHour && dt.time.minutes == alMin) {
      struct tm t = {};
      t.tm_year = dt.date.year - 1900; t.tm_mon = dt.date.month - 1; t.tm_mday = dt.date.date;
      mktime(&t);
      int dayId = dt.date.year * 1000 + t.tm_yday;
      bool dayOk = (alMode == 1) || (t.tm_wday >= 1 && t.tm_wday <= 5);
      if (dayOk && alLastDay != dayId) {
        alLastDay = dayId;
        if (alSound == 1 && radio[alRadio].url[0]) alRadioFire();
        else RedAlert::start();
      }
    }
  }

  if (tmRunning && (int32_t)(now - tmEndMs) >= 0) {
    tmRunning = false;
    tmRemainMs = 0;
    tmRinging = true;
    tmLastBeep = 0;
    ssWake();
    if (page != PAGE_ALARM && page != PAGE_KEYBOARD) switchPage(PAGE_ALARM);
    else if (page == PAGE_ALARM) drawAlarmBody();
  }
  if (tmRinging && now - tmLastBeep > 1500) { tmLastBeep = now; sfxTimer(); }
}

void drawLivePage(const char* title, void (*fn)()) {
  drawFrame(title);
  drawHeaderStatus();
  fn();
}

void redraw() {
  switch (page) {
    case PAGE_HOME:      drawHome();   break;
    case PAGE_MEDIA:     drawMedia();  break;
    case PAGE_WEATHER:   drawWeatherPage(); break;
    case PAGE_TRICORDER: drawLivePage(tr("TRICORDER"), drawTricorder); break;
    case PAGE_POWER:     drawLivePage(tr("ENERGIE-SYSTEME"), drawPower); break;
    case PAGE_AUDIO:     drawAudioPage(); break;
    case PAGE_WIFI:      drawWifi();   break;
    case PAGE_SYSTEM:    drawSystem(); break;
    case PAGE_PC:        drawPcStatus(); break;
    case PAGE_TERMINAL:  drawTerminalPage(); break;
    case PAGE_FILES:     drawFilesPage(); break;
    case PAGE_FILEVIEW:  drawFileViewPage(); break;
    case PAGE_KEYBOARD:  drawKeyboard(); break;
    case PAGE_LOCATION:  drawLocation(); break;
    case PAGE_CLOCK:     drawClockPage(); break;
    case PAGE_CLOCKFULL: drawClockFullPage(); break;
    case PAGE_ALARM:     drawAlarmPage(); break;
    case PAGE_RADIO:     drawRadio(); break;
    case PAGE_TOOLS:     drawTools(); break;
    case PAGE_NOTIFY:    drawNotifyList(); break;
    case PAGE_SONAR:     drawSonarPage(); break;
    case PAGE_SOUNDS:    drawSounds(); break;
    case PAGE_NETCHK:    drawNet(); break;
    case PAGE_REMIND:    drawRemind(); break;
    case PAGE_REMEDIT:   drawRemEdit(); break;
    case PAGE_BAMBU:     drawBambu(); break;
    case PAGE_NIGHT:     drawNight(); break;
  }
}

void switchPage(Page p) {
  if (page == PAGE_AUDIO && p != PAGE_AUDIO && micMode) { micStop(); micMode = false; }
  if (page == PAGE_SONAR && p != PAGE_SONAR) sonarLeave();
  if (p == PAGE_SYSTEM && page != PAGE_SYSTEM) sysScroll = 0;
  page = p;
  redraw();
}

// Roter Alarm: vorher Musik/Mikrofon stoppen, nachher Bildschirm wiederherstellen
void alertStarted() {
  if (ssActive) { ssActive = false; page = ssPrev; }   // Schoner beenden, Seite fuer nachher merken
  stopPlayback();
  if (micMode) { micStop(); micMode = false; }
  RedAlert::subtitle = (lang == LANG_DE) ? "ZUM BEENDEN TIPPEN" : "TAP TO CANCEL";
}
void alertEnded() {
  M5.Display.setBrightness(effBright());
  lastActivity = millis();
  redraw();
}

