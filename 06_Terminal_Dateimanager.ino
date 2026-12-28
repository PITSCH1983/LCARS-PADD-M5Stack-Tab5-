// =====================================================
//  Terminal (Befehlszeile direkt auf dem Gerät)
// =====================================================
std::deque<String> termBuf;
int termScroll = 0;
const int TERM_COLS = 68;
const int TERM_MAX_LINES = 300;

void termAddLine(const String& line) {
  String l = line;
  while (true) {
    if ((int)l.length() <= TERM_COLS) { termBuf.push_back(l); break; }
    termBuf.push_back(l.substring(0, TERM_COLS));
    l = "  " + l.substring(TERM_COLS);
  }
  while ((int)termBuf.size() > TERM_MAX_LINES) termBuf.pop_front();
}

void termAdd(const String& text) {
  int start = 0;
  while (true) {
    int nl = text.indexOf('\n', start);
    if (nl < 0) { termAddLine(text.substring(start)); break; }
    termAddLine(text.substring(start, nl));
    start = nl + 1;
  }
}

void termPrintf(const char* fmt, ...) {
  char b[256];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(b, sizeof(b), fmt, ap);
  va_end(ap);
  termAdd(String(b));
}

void drawTerminal() {
  cv.fillSprite(C_BG);
  int logH = CH - 80;
  cv.drawRoundRect(0, 0, CW, logH, 16, C_PURPLE);
  cv.setFont(&fonts::FreeMono12pt7b);
  cv.setTextDatum(top_left);
  const int LH = 24;
  int rows = (logH - 20) / LH;
  int total = (int)termBuf.size();
  int maxScroll = max(0, total - rows);
  if (termScroll > maxScroll) termScroll = maxScroll;
  if (termScroll < 0) termScroll = 0;
  int first = max(0, total - rows - termScroll);
  for (int i = 0; i < rows && first + i < total; i++) {
    const String& l = termBuf[first + i];
    const char* ptr = l.c_str();
    uint16_t col = C_TEXT;
    if (l.startsWith(">")) col = C_ORANGE;
    else if (l.startsWith("!")) { col = C_RED; ptr++; }
    cv.setTextColor(col);
    cv.drawString(ptr, 14, 10 + i * LH);
  }
  if (termScroll > 0) {
    cv.setTextColor(C_PEACH);
    cv.setTextDatum(top_right);
    cv.drawString("^ scrolled", CW - 14, 8);
  }
  int by = CH - 66;
  lcFill(cv, 0, by, 560, 56, 28, C_DIM);
  uiFont(cv, 12, false);
  cv.setTextColor(C_PEACH);
  cv.setTextDatum(middle_left);
  cv.drawString((String("> ") + tr("Tippen zum Eingeben")).c_str(), 26, by + 28);
  cvPill(570, by, 120, 56, C_PURPLE, "UP");
  cvPill(700, by, 120, 56, C_PURPLE, "DN");
  cvPill(830, by, 140, 56, C_ORANGE, "CLR");
  pushCv();
}

void drawTerminalPage() {
  drawFrame(tr("TERMINAL"));
  drawHeaderStatus();
  buttons.push_back({CONT_X, CONT_Y + CH - 66, 560, 56, "", C_DIM, ID_TERMIN});
  buttons.push_back({CONT_X + 570, CONT_Y + CH - 66, 120, 56, "", C_DIM, ID_TERMUP});
  buttons.push_back({CONT_X + 700, CONT_Y + CH - 66, 120, 56, "", C_DIM, ID_TERMDN});
  buttons.push_back({CONT_X + 830, CONT_Y + CH - 66, 140, 56, "", C_DIM, ID_TERMCLR});
  drawTerminal();
}

String termTok(const String& str, int n) {
  int i = 0, idx = 0, len = (int)str.length();
  while (true) {
    while (i < len && str[i] == ' ') i++;
    if (i >= len) return "";
    int j = i;
    while (j < len && str[j] != ' ') j++;
    if (idx == n) return str.substring(i, j);
    idx++;
    i = j;
  }
}

String termRest(const String& str) {      // alles nach dem ersten Wort
  int sp = str.indexOf(' ');
  if (sp < 0) return "";
  String r = str.substring(sp + 1);
  r.trim();
  return r;
}

void termLs(const String& pathIn) {
  if (!sdfs) { termAdd("!SD card not available"); return; }
  String path = pathIn.length() ? pathIn : String("/");
  File d = sdfs->open(path.c_str());
  if (!d) { termPrintf("!cannot open %s", path.c_str()); return; }
  if (!d.isDirectory()) { termPrintf("%s  %u bytes", path.c_str(), (unsigned)d.size()); d.close(); return; }
  int n = 0;
  File f = d.openNextFile();
  while (f && n < 40) {
    termPrintf("%c %-34s %u", f.isDirectory() ? 'd' : '-', baseName(f.name()).c_str(), (unsigned)f.size());
    f.close();
    f = d.openNextFile();
    n++;
  }
  if (f) { f.close(); termAdd("... (more entries not shown)"); }
  d.close();
}

void termCat(const String& path) {
  if (!sdfs) { termAdd("!SD card not available"); return; }
  if (path.length() == 0) { termAdd("!usage: cat <file>"); return; }
  File f = sdfs->open(path.c_str());
  if (!f || f.isDirectory()) { termPrintf("!cannot read %s", path.c_str()); if (f) f.close(); return; }
  String content;
  while (f.available() && content.length() < 1500) {
    char c = (char)f.read();
    if (c == '\r') continue;
    content += (c >= 32 || c == '\n') ? c : '.';
  }
  bool more = f.available();
  f.close();
  termAdd(content);
  if (more) termAdd("... (truncated)");
}

void termExec(String cmd) {
  cmd.trim();
  termScroll = 0;
  termAdd("> " + cmd);
  if (cmd.length() == 0) return;
  String c = termTok(cmd, 0);
  c.toLowerCase();
  String a1 = termTok(cmd, 1), a2 = termTok(cmd, 2), a3 = termTok(cmd, 3);
  String a1l = a1;
  a1l.toLowerCase();

  if (c == "help") {
    termAdd("help status time mem bat imu ip clear echo <text>");
    termAdd("radio [n | list | stop | import]   (import reads /radio.txt: Name|URL)");
    termAdd("spk [on | off | auto | inv]   internal speakers");
    termAdd("audio [fix]   speaker diagnosis / repair attempt");
    termAdd("ant [int | ext]   wifi antenna (external needs an antenna!)");
    termAdd("notify [test]   phone message address / test");
    termAdd("wifi [scan | connect <ssid> [pass]]   weather [refresh]");
    termAdd("ls [path]   cat <file>   tracks   play [n]   stop   next   prev");
    termAdd("vol | sysvol [0-255]   bright [20-255]   theme [0-2]");
    termAdd("lang [de|en|ja]   sound [0-3 | reload]   rot [0|180]   reboot");
    termAdd("ver   reset   ota   (Protokoll: cat /padd_log.txt)");
  } else if (c == "status") {
    termPrintf("battery : %d %% (%d mV)%s", (int)M5.Power.getBatteryLevel(), (int)M5.Power.getBatteryVoltage(),
               M5.Power.isCharging() == m5::Power_Class::is_charging ? ", charging" : "");
#if ENABLE_WIFI
    if (WiFi.status() == WL_CONNECTED) termPrintf("wifi    : %s  %s", WiFi.SSID().c_str(), WiFi.localIP().toString().c_str());
    else termAdd("wifi    : not connected");
#endif
    termPrintf("sd      : %s, %d tracks", sdOk ? sdInfo : "none", (int)tracks.size());
    termPrintf("memory  : %u KB heap, %u KB psram free", (unsigned)(ESP.getFreeHeap() / 1024), (unsigned)(ESP.getFreePsram() / 1024));
    termPrintf("uptime  : %lu s", (unsigned long)(millis() / 1000));
    termPrintf("firmware: %s", FW_VERSION);
    termPrintf("ui      : lang %s, theme %d, sound profile %d (%d pack files)", LANG_CODES[lang], themeIndex, soundProfile, sndPackCount());
  } else if (c == "ver") {
    termPrintf("firmware: %s", FW_VERSION);
  } else if (c == "reset") {
    termPrintf("last start: %s", resetReasonText());
    termPrintf("previous run: min internal free %u KB", (unsigned)prevMinHeapKB);
  } else if (c == "ota") {
#if ENABLE_WIFI && ENABLE_OTA
    termPrintf("ota: %s (%s)", otaStarted ? "ready" : "waiting for wifi", OTA_HOSTNAME);
#else
    termAdd("ota: disabled");
#endif
#if ENABLE_WIFI
    if (WiFi.status() == WL_CONNECTED) termPrintf("radio web page: http://%s/  (user padd)", WiFi.localIP().toString().c_str());
#endif
  } else if (c == "time") {
    auto dt = M5.Rtc.getDateTime();
    termPrintf("%04d-%02d-%02d %02d:%02d:%02d", dt.date.year, dt.date.month, dt.date.date,
               dt.time.hours, dt.time.minutes, dt.time.seconds);
  } else if (c == "mem") {
    termPrintf("internal free %u KB (min %u KB)", (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024),
               (unsigned)(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL) / 1024));
    termPrintf("largest block %u KB, DMA block %u KB",
               (unsigned)(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) / 1024),
               (unsigned)(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA) / 1024));
    termPrintf("psram free %u KB, tracks %d", (unsigned)(ESP.getFreePsram() / 1024), (int)tracks.size());
    termPrintf("loop stack: %u bytes never used (of %u)", (unsigned)uxTaskGetStackHighWaterMark(NULL), (unsigned)getArduinoLoopTaskStackSize());
  } else if (c == "bat") {
    termPrintf("%d %%  %d mV  %d mA  usb %d mV", (int)M5.Power.getBatteryLevel(), (int)M5.Power.getBatteryVoltage(),
               (int)M5.Power.getBatteryCurrent(), (int)M5.Power.getVBUSVoltage());
  } else if (c == "imu") {
    if (!M5.Imu.isEnabled()) { termAdd("!imu not available"); }
    else {
      M5.Imu.update();
      auto d = M5.Imu.getImuData();
      termPrintf("acc  %+.2f %+.2f %+.2f g", d.accel.x, d.accel.y, d.accel.z);
      termPrintf("gyro %+.1f %+.1f %+.1f dps", d.gyro.x, d.gyro.y, d.gyro.z);
    }
  } else if (c == "ip") {
#if ENABLE_WIFI
    if (WiFi.status() == WL_CONNECTED) termPrintf("%s", WiFi.localIP().toString().c_str());
    else termAdd("!not connected");
#else
    termAdd("!wifi disabled in sketch");
#endif
  } else if (c == "clear") {
    termBuf.clear();
  } else if (c == "echo") {
    termAdd(termRest(cmd));
  } else if (c == "wifi") {
#if ENABLE_WIFI
    if (a1l == "scan") {
      termAdd("scanning ...");
      WiFi.mode(WIFI_STA);
      int n = WiFi.scanNetworks();
      termPrintf("%d networks", n);
      for (int i = 0; i < n && i < 15; i++)
        termPrintf(" %-24s %4d dBm ch%-2d %s", foldText(WiFi.SSID(i).c_str()).c_str(), (int)WiFi.RSSI(i),
                   (int)WiFi.channel(i), WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? "open" : "sec");
      WiFi.scanDelete();
    } else if (a1l == "list") {
      for (int i = 0; i < wcount; i++) termPrintf("%d %s", i + 1, foldText(wcred[i].ssid).c_str());
      if (!wcount) termAdd("no saved networks");
    } else if (a1l == "forget" && a2.length()) {
      int n = a2.toInt();
      if (n >= 1 && n <= wcount) { wifiForget(n - 1); termAdd("forgotten"); } else termAdd("!no such entry");
    } else if (a1l == "connect" && a2.length()) {
      connectWifi(a2, a3);
      termPrintf("connecting to %s ...", a2.c_str());
    } else if (WiFi.status() == WL_CONNECTED) {
      termPrintf("connected: %s  %s  %d dBm", WiFi.SSID().c_str(), WiFi.localIP().toString().c_str(), (int)WiFi.RSSI());
    } else {
      termAdd("not connected  (wifi scan | list | forget <n> | connect <ssid> [pass])");
    }
#else
    termAdd("!wifi disabled in sketch");
#endif
  } else if (c == "weather") {
    if (a1l == "refresh") {
      wxRequest = true;
      setWx("...");
      termAdd("weather refresh requested");
    } else if (wx.valid) {
      termPrintf("%s: %.1f C (feels %.1f), humidity %d%%, wind %.0f km/h, %.0f hPa", locName, wx.temp, wx.feels,
                 wx.hum, wx.wind, wx.press);
    } else {
      termPrintf("!no weather data (%s)", wxStatus);
    }
  } else if (c == "ls") {
    termLs(termRest(cmd));
  } else if (c == "cat") {
    termCat(termRest(cmd));
  } else if (c == "tracks") {
    if (tracks.empty()) termAdd("no tracks");
    for (int i = 0; i < (int)tracks.size() && i < 40; i++) termPrintf("%2d %s", i + 1, baseName(tracks[i]).c_str());
  } else if (c == "play") {
    int idx = a1.length() ? a1.toInt() - 1 : selTrack;
    if (startPlayback(idx)) termPrintf("playing %s", baseName(tracks[idx]).c_str());
    else termAdd("!no such track");
  } else if (c == "stop") {
    stopPlayback();
    termAdd("stopped");
  } else if (c == "next" || c == "prev") {
    if (tracks.empty()) { termAdd("!no tracks"); }
    else {
      int n = (int)tracks.size();
      int idx = (c == "next") ? (selTrack + 1) % n : (selTrack + n - 1) % n;
      startPlayback(idx);
      termPrintf("playing %s", baseName(tracks[idx]).c_str());
    }
  } else if (c == "vol") {
    if (a1.length()) { musicVolume = constrain(a1.toInt(), 0, 255); volume = musicVolume; saveUiPrefs(); }
    termPrintf("music volume %d", musicVolume);
  } else if (c == "sysvol") {
    if (a1.length()) { systemVolume = constrain(a1.toInt(), 0, 255); saveUiPrefs(); }
    termPrintf("system sound volume %d", systemVolume);
  } else if (c == "bright") {
    if (a1.length()) { brightness = constrain(a1.toInt(), 20, 255); M5.Display.setBrightness(effBright()); }
    termPrintf("brightness %d", brightness);
  } else if (c == "theme") {
    if (a1.length()) { themeIndex = constrain(a1.toInt(), 0, 2); applyTheme(); saveUiPrefs(); }
    termPrintf("theme %d (0 classic, 1 blue, 2 red alert)", themeIndex);
  } else if (c == "lang") {
    if (a1l == "de") setLanguage(LANG_DE);
    else if (a1l == "en") setLanguage(LANG_EN);
    else if (a1l == "ja") setLanguage(LANG_JA);
    termPrintf("language %s", LANG_CODES[lang]);
  } else if (c == "sound") {
    if (a1l == "reload") { loadSoundPack(); termPrintf("%d of 6 sound files loaded from /sounds, doorbell.wav %s", sndPackCount(), sndDoorbell.data ? "yes" : "no"); }
    else if (a1.length()) { soundProfile = constrain(a1.toInt(), 0, 3); saveUiPrefs(); sfxTap(); }
    termPrintf("sound profile %d (0 lcars, 1 soft, 2 retro, 3 sd files: %d/6 found)", soundProfile, sndPackCount());
  } else if (c == "notify") {
    if (a1l == "test") {
      notifPush("TEST", "Hallo vom PADD", "Dies ist eine Testmeldung. Wenn du sie siehst, funktioniert die Anzeige.");
      termAdd("test message sent");
    } else {
#if ENABLE_WIFI
      if (WiFi.status() == WL_CONNECTED)
        termPrintf("http://%s/notify?key=%s&app=APP&title=TITEL&text=TEXT", WiFi.localIP().toString().c_str(), NOTIFY_KEY);
      else
#endif
      termAdd("!no wifi");
      termAdd("notify test   shows a test message");
    }
  } else if (c == "spk") {
    if (a1l == "on") spkMode = 0;
    else if (a1l == "off") spkMode = 1;
    else if (a1l == "auto") spkMode = 2;
    else if (a1l == "inv") spkInv = !spkInv;
    if (a1l.length()) { saveUiPrefs(); spkApply(); }
    termPrintf("speaker %s, headphone pin %d, headphones %s%s", spkMode == 0 ? "on" : (spkMode == 1 ? "off" : "auto"),
               (int)spkHeadphoneRaw(), spkHeadphone() ? "yes" : "no", spkInv ? " (inverted)" : "");
  } else if (c == "audio") {
    // Diagnose: bei stummem Start "audio" eintippen und die Zeilen ablesen; "audio fix" versucht eine Reparatur
    if (a1l == "fix") {
      uint8_t o = M5.In_I2C.readRegister8(0x43, 0x05, 400000);
      termPrintf("fix: reg05 before = 0x%02X", (unsigned)o);
      M5.In_I2C.writeRegister8(0x43, 0x05, (uint8_t)(o | 0x02), 400000);
      M5.Speaker.end(); delay(100); M5.Speaker.begin(); M5.Speaker.setVolume(255);
      sfxChirp();
    }
    termPrintf("io 0x43: dir=0x%02X out=0x%02X in=0x%02X",
               (unsigned)M5.In_I2C.readRegister8(0x43, 0x03, 400000),
               (unsigned)M5.In_I2C.readRegister8(0x43, 0x05, 400000),
               (unsigned)M5.In_I2C.readRegister8(0x43, 0x0F, 400000));
    termPrintf("speaker enabled=%d running=%d vol=%d mode=%d sound=%d",
               (int)M5.Speaker.isEnabled(), (int)M5.Speaker.isRunning(), (int)M5.Speaker.getVolume(), (int)spkMode, (int)soundOn);
  } else if (c == "ant") {
    if (a1l == "ext") antExt = 1;
    else if (a1l == "int") antExt = 0;
    if (a1l.length()) { saveUiPrefs(); antApply(); }
    termPrintf("wifi antenna: %s (io expander reg 0x05 = 0x%02X)", antExt ? "external" : "internal",
               (unsigned)M5.In_I2C.readRegister8(0x43, 0x05, 400000));
  } else if (c == "radio") {
    if (a1l == "import") {
      int n = radioImportSd();
      if (n == -1) termAdd("!no SD card");
      else if (n == -2) termAdd("!/radio.txt not found on SD");
      else termPrintf("radio: %d stations imported", n);
    } else if (a1l == "stop") {
      stopPlayback(); termAdd("radio stopped");
    } else if (a1l == "list" || !a1.length()) {
      for (int i = 0; i < RADIO_N; i++) if (radio[i].url[0]) termPrintf("%02d %s", i + 1, radio[i].name);
    } else {
      int n = a1.toInt();
      if (n >= 1 && n <= RADIO_N && radio[n - 1].url[0]) { startRadio(n - 1); termPrintf("radio %d: %s", n, radio[n - 1].name); }
      else termAdd("!no such slot");
    }
  } else if (c == "rot") {
    if (a1l == "auto") { rotMode = 2; imuAxis = -1; saveUiPrefs(); }
    else if (a1.length()) { screenFlip = (a1.toInt() == 180) ? 1 : 0; rotMode = screenFlip; saveUiPrefs(); applyRotation(); }
    termPrintf("rotation %s (rot 0 | rot 180 | rot auto)", rotMode == 2 ? "auto" : (screenFlip ? "180" : "0"));
  } else if (c == "reboot") {
    termAdd("rebooting ...");
    drawTerminal();
    delay(300);
    ESP.restart();
  } else {
    termPrintf("!unknown command: %s  (try 'help')", c.c_str());
  }
}

// =====================================================
//  Dateimanager (SD-Karte)
// =====================================================
struct FmEntry { String name; bool dir; uint32_t size; };
std::vector<FmEntry> fmList;
String fmPath = "/";
int  fmSel = -1, fmOffset = 0;
bool fmConfirm = false;
char fmMsg[96] = "";
const int FM_ROWS = 7, FM_ROW_H = 52;

std::vector<String> fvLines;
int fvScroll = 0;
String fvTitle;

void fmSetMsg(const char* m) { strlcpy(fmMsg, m, sizeof(fmMsg)); }

String fmChild(const String& name) {
  return (fmPath == "/") ? String("/") + name : fmPath + "/" + name;
}

String fmFmtSize(uint32_t b) {
  char t[24];
  if (b < 1024) snprintf(t, sizeof(t), "%u B", (unsigned)b);
  else if (b < 1024UL * 1024UL) snprintf(t, sizeof(t), "%.1f KB", b / 1024.0f);
  else snprintf(t, sizeof(t), "%.1f MB", b / 1048576.0f);
  return String(t);
}

void fmLoad() {
  fmList.clear();
  fmSel = -1;
  fmOffset = 0;
  fmConfirm = false;
  if (!sdfs) return;
  File d = sdfs->open(fmPath.c_str());
  if (!d || !d.isDirectory()) { if (d) d.close(); return; }
  File f = d.openNextFile();
  while (f && fmList.size() < 300) {
    String n = String(baseName(f.name()).c_str());
    if (n.length() && n[0] != '.') fmList.push_back({n, f.isDirectory(), (uint32_t)f.size()});
    f.close();
    f = d.openNextFile();
  }
  if (f) f.close();
  d.close();
  std::sort(fmList.begin(), fmList.end(), [](const FmEntry& a, const FmEntry& b) -> bool {
    if (a.dir != b.dir) return a.dir;
    String x = a.name, y = b.name;
    x.toLowerCase();
    y.toLowerCase();
    return x < y;
  });
}

void drawFmBody() {
  eraseBtns(ID_FMUP, ID_FMNO);
  eraseBtns(ID_FMROW0, ID_FMROW0 + FM_ROWS - 1);
  M5.Display.fillRect(CONT_X - 6, CONT_Y - 6, W - CONT_X + 2, H - CONT_Y - 44, C_BG);

  // Pfadleiste + Ebene hoch
  lcFill(M5.Display, CONT_X, CONT_Y, 800, 52, 26, C_PURPLE);
  uiFont(M5.Display, 12, false);
  M5.Display.setTextColor(C_WHITE);
  M5.Display.setTextDatum(middle_left);
  String pth = foldText(fmPath.c_str());
  if (pth.length() > 52) {
    int st = pth.length() - 49;
    while (st < (int)pth.length() && (((uint8_t)pth[st]) & 0xC0) == 0x80) st++;
    pth = String("...") + pth.substring(st);
  }
  M5.Display.drawString(pth, CONT_X + 24, CONT_Y + 26);
  addBtn(W - 170, CONT_Y, 150, 52, "..", C_ORANGE, ID_FMPARENT);

  // Liste
  int ly = CONT_Y + 66;
  int lw = W - CONT_X - 190;
  if (!sdfs) {
    uiFont(M5.Display, 18, false);
    M5.Display.setTextColor(C_RED);
    M5.Display.setTextDatum(middle_left);
    M5.Display.drawString(tr("SD-KARTE NICHT ERKANNT"), CONT_X + 10, ly + 30);
  } else if (fmList.empty()) {
    uiFont(M5.Display, 18, false);
    M5.Display.setTextColor(C_TEXT);
    M5.Display.setTextDatum(middle_left);
    M5.Display.drawString(tr("(leer)"), CONT_X + 10, ly + 30);
  }
  for (int i = 0; i < FM_ROWS; i++) {
    int idx = fmOffset + i;
    if (idx >= (int)fmList.size()) break;
    const FmEntry& e = fmList[idx];
    int y = ly + i * FM_ROW_H;
    bool sel = (idx == fmSel);
    lcFill(M5.Display, CONT_X, y, lw, FM_ROW_H - 6, 20, sel ? C_PURPLE : C_DIM);
    uiFont(M5.Display, 18, false);
    M5.Display.setTextDatum(middle_left);
    M5.Display.setTextColor(sel ? C_WHITE : (e.dir ? C_ORANGE : C_TEXT));
    String nm = foldText(e.name.c_str());
    if (nm.length() > 34) nm = cutUtf8(nm, 32) + "..";
    if (e.dir) nm = "[" + nm + "]";
    M5.Display.drawString(nm, CONT_X + 20, y + (FM_ROW_H - 6) / 2);
    if (!e.dir) {
      uiFont(M5.Display, 12, false);
      M5.Display.setTextDatum(middle_right);
      M5.Display.drawString(fmFmtSize(e.size), CONT_X + lw - 20, y + (FM_ROW_H - 6) / 2);
    }
    buttons.push_back({CONT_X, y, lw, FM_ROW_H - 6, "", C_DIM, ID_FMROW0 + i});
  }
  addBtn(W - 170, ly, 150, 60, "UP", C_PURPLE, ID_FMUP);
  addBtn(W - 170, ly + 76, 150, 60, "DN", C_PURPLE, ID_FMDN);

  // Infozeile
  int iy = ly + FM_ROWS * FM_ROW_H + 4;
  uiFont(M5.Display, 12, false);
  M5.Display.setTextDatum(middle_left);
  char b[160];
  if (fmMsg[0]) {
    M5.Display.setTextColor(C_ORANGE);
    M5.Display.drawString(fmMsg, CONT_X, iy + 14);
  } else if (fmSel >= 0 && fmSel < (int)fmList.size()) {
    const FmEntry& e = fmList[fmSel];
    String nm = cutUtf8(foldText(e.name.c_str()), 60);
    snprintf(b, sizeof(b), "%s%s%s", nm.c_str(), e.dir ? "" : "   ", e.dir ? "" : fmFmtSize(e.size).c_str());
    M5.Display.setTextColor(C_PEACH);
    M5.Display.drawString(b, CONT_X, iy + 14);
  } else {
    snprintf(b, sizeof(b), tr("%d Eintraege"), (int)fmList.size());
    M5.Display.setTextColor(C_TEXT);
    M5.Display.drawString(b, CONT_X, iy + 14);
  }

  // Aktionen
  int by = H - 125, bw = 230, gap = 14, bx = CONT_X;
  if (fmConfirm) {
    addBtn(bx, by, 470, 70, tr("WIRKLICH LOESCHEN"), C_RED, ID_FMYES);
    addBtn(bx + 484, by, 470, 70, tr("ABBRECHEN"), C_BLUE, ID_FMNO);
  } else {
    addBtn(bx, by, bw, 70, tr("OEFFNEN"), C_BLUE, ID_FMOPEN);       bx += bw + gap;
    addBtn(bx, by, bw, 70, tr("LOESCHEN"), C_RED, ID_FMDEL);        bx += bw + gap;
    addBtn(bx, by, bw, 70, tr("UMBENENNEN"), C_PURPLE, ID_FMREN);   bx += bw + gap;
    addBtn(bx, by, bw, 70, tr("NEUER ORDNER"), C_ORANGE, ID_FMNEW);
  }
}

void drawFilesPage() {
  drawFrame(tr("DATEIEN"));
  drawHeaderStatus();
  drawFmBody();
}

// ---------- Textanzeige ----------
void drawFileView() {
  cv.fillSprite(C_BG);
  int logH = CH - 80;
  cv.drawRoundRect(0, 0, CW, logH, 16, C_PURPLE);
  cv.setFont(&fonts::FreeMono12pt7b);
  cv.setTextDatum(top_left);
  const int LH = 24;
  int rows = (logH - 20) / LH;
  int total = (int)fvLines.size();
  int maxScroll = max(0, total - rows);
  if (fvScroll > maxScroll) fvScroll = maxScroll;
  if (fvScroll < 0) fvScroll = 0;
  cv.setTextColor(C_TEXT);
  for (int i = 0; i < rows && fvScroll + i < total; i++)
    cv.drawString(fvLines[fvScroll + i].c_str(), 14, 10 + i * LH);
  char b[40];
  snprintf(b, sizeof(b), "%d/%d", min(total, fvScroll + rows), total);
  cv.setTextColor(C_PEACH);
  cv.setTextDatum(top_right);
  cv.drawString(b, CW - 14, 8);
  int by = CH - 66;
  cvPill(0, by, 300, 56, C_BLUE, tr("ZURUECK"));
  cvPill(310, by, 120, 56, C_PURPLE, "UP");
  cvPill(440, by, 120, 56, C_PURPLE, "DN");
  pushCv();
}

void drawFileViewPage() {
  String t = cutUtf8(fvTitle, 40);
  drawFrame(t.c_str());
  drawHeaderStatus();
  buttons.push_back({CONT_X, CONT_Y + CH - 66, 300, 56, "", C_DIM, ID_FVBACK});
  buttons.push_back({CONT_X + 310, CONT_Y + CH - 66, 120, 56, "", C_DIM, ID_FVUP});
  buttons.push_back({CONT_X + 440, CONT_Y + CH - 66, 120, 56, "", C_DIM, ID_FVDN});
  drawFileView();
}

void fvOpen(const String& path, const String& name) {
  fvLines.clear();
  fvScroll = 0;
  fvTitle = foldText(name.c_str());
  File f = sdfs ? sdfs->open(path.c_str()) : File();
  if (!f) { fmSetMsg(tr("FEHLER BEIM OEFFNEN")); pendingError = true; drawFmBody(); return; }
  String cur;
  int n = 0;
  while (f.available() && n < 8000) {
    char c = (char)f.read();
    n++;
    if (c == '\r') continue;
    if (c == '\n') { fvLines.push_back(cur); cur = ""; continue; }
    if (c == '\t') c = ' ';
    if ((uint8_t)c >= 0x80) { if ((c & 0xC0) == 0x80) continue; c = '?'; }
    else if ((uint8_t)c < 32) c = '.';
    cur += c;
    if ((int)cur.length() >= TERM_COLS) { fvLines.push_back(cur); cur = ""; }
  }
  if (cur.length()) fvLines.push_back(cur);
  bool more = f.available();
  f.close();
  if (more) fvLines.push_back("... (truncated)");
  if (fvLines.empty()) fvLines.push_back("(empty file)");
  page = PAGE_FILEVIEW;
  drawFileViewPage();
}

// ---------- Aktionen ----------
void fmOpenSel() {
  if (fmSel < 0 || fmSel >= (int)fmList.size()) { pendingError = true; return; }
  const FmEntry e = fmList[fmSel];
  String path = fmChild(e.name);
  if (e.dir) {
    fmPath = path;
    fmLoad();
    fmMsg[0] = 0;
    drawFmBody();
    return;
  }
  String low = e.name;
  low.toLowerCase();
  if (low.endsWith(".mp3")) {
    int idx = -1;
    for (int k = 0; k < (int)tracks.size(); k++) if (String(tracks[k].c_str()) == path) { idx = k; break; }
    if (idx < 0) { tracks.push_back(std::string(path.c_str())); idx = (int)tracks.size() - 1; }
    startPlayback(idx);
    fmSetMsg(tr("SPIELE AB"));
    drawFmBody();
    return;
  }
  static const char* TEXT_EXT[] = {".txt", ".log", ".json", ".csv", ".ini", ".cfg", ".md", ".xml", ".py", ".ino", ".h", ".c", ".cpp"};
  for (const char* ext : TEXT_EXT) {
    if (low.endsWith(ext)) { fvOpen(path, e.name); return; }
  }
  fmSetMsg(tr("DATEITYP NICHT UNTERSTUETZT"));
  pendingError = true;
  drawFmBody();
}

void fmRowTap(int i) {
  int idx = fmOffset + i;
  if (idx < 0 || idx >= (int)fmList.size()) return;
  fmMsg[0] = 0;
  fmConfirm = false;
  if (idx == fmSel) { fmOpenSel(); return; }     // zweites Antippen = öffnen
  fmSel = idx;
  drawFmBody();
}

void fmDoDelete() {
  fmConfirm = false;
  if (fmSel < 0 || fmSel >= (int)fmList.size() || !sdfs) { pendingError = true; drawFmBody(); return; }
  const FmEntry e = fmList[fmSel];
  String path = fmChild(e.name);
  bool ok = e.dir ? sdfs->rmdir(path.c_str()) : sdfs->remove(path.c_str());
  if (ok) { fmLoad(); fmSetMsg(tr("GELOESCHT")); }
  else { fmSetMsg(e.dir ? tr("ORDNER IST NICHT LEER") : tr("FEHLER BEIM LOESCHEN")); pendingError = true; }
  drawFmBody();
}

void fmDoRename(String n) {
  n.trim();
  if (!sdfs || n.length() == 0 || n.indexOf('/') >= 0 || fmSel < 0 || fmSel >= (int)fmList.size()) {
    fmSetMsg(tr("FEHLER BEIM UMBENENNEN"));
    pendingError = true;
    return;
  }
  String from = fmChild(fmList[fmSel].name), to = fmChild(n);
  if (sdfs->rename(from.c_str(), to.c_str())) { fmLoad(); fmSetMsg(tr("UMBENANNT")); }
  else { fmSetMsg(tr("FEHLER BEIM UMBENENNEN")); pendingError = true; }
}

void fmDoMkdir(String n) {
  n.trim();
  if (!sdfs || n.length() == 0 || n.indexOf('/') >= 0) {
    fmSetMsg(tr("FEHLER BEIM ANLEGEN"));
    pendingError = true;
    return;
  }
  if (sdfs->mkdir(fmChild(n).c_str())) { fmLoad(); fmSetMsg(tr("ORDNER ANGELEGT")); }
  else { fmSetMsg(tr("FEHLER BEIM ANLEGEN")); pendingError = true; }
}

