// =====================================================
//  PADD-Sounds
// =====================================================
bool soundOn      = true;
bool pendingError = false;
const int SND_SR  = 16000;
static int16_t* sndStartup = nullptr;   // 0,4 s Aufwärts-Triller (PSRAM, wird in setup() angelegt)
static int16_t* sndChirp   = nullptr;   // 0,15 s Kommunikations-Zwitschern
static int16_t* allocSnd(size_t n) {
  void* p = ps_calloc(n, sizeof(int16_t));
  if (!p) p = calloc(n, sizeof(int16_t));
  return (int16_t*)p;
}

void makeSweep(int16_t* buf, int n, float f0, float f1) {
  float ph = 0;
  for (int i = 0; i < n; i++) {
    float f = f0 + (f1 - f0) * i / n;
    ph += 2.0f * (float)M_PI * f / SND_SR;
    float env = fminf(1.0f, fminf(i / 200.0f, (n - i) / 500.0f));
    buf[i] = (int16_t)(sinf(ph) * env * 11000.0f);
  }
}

bool sfxReady() { return soundOn && M5.Speaker.isEnabled(); }

// ---- Sound-Pack von der SD-Karte: /sounds/tap.wav, page.wav, error.wav, startup.wav, chirp.wav, notify.wav (Meldungston) ----
struct SndFile { uint8_t* data; size_t size; };
SndFile sndPack[6] = {};
SndFile sndDoorbell = {};      // /sounds/doorbell.wav: Ton fuer Meldungen der Tuerklingel (app "Tuerklingel")

void loadSoundPack() {
  static const char* names[6] = {"tap", "page", "error", "startup", "chirp", "notify"};
  for (int i = 0; i < 6; i++) {
    if (sndPack[i].data) { free(sndPack[i].data); sndPack[i].data = nullptr; sndPack[i].size = 0; }
  }
  if (sndDoorbell.data) { free(sndDoorbell.data); sndDoorbell.data = nullptr; sndDoorbell.size = 0; }
  if (!sdfs) return;
  {
    File f = sdfs->open("/sounds/doorbell.wav");
    if (f) {
      size_t sz = f.size();
      if (sz >= 64 && sz <= 1500000) {
        uint8_t* buf = (uint8_t*)ps_malloc(sz);
        if (buf) { f.read(buf, sz); sndDoorbell.data = buf; sndDoorbell.size = sz; }
      }
      f.close();
    }
  }
  for (int i = 0; i < 6; i++) {
    String path = String("/sounds/") + names[i] + ".wav";
    File f = sdfs->open(path.c_str());
    if (!f) continue;
    size_t sz = f.size();
    if (sz < 64 || sz > 1500000) { f.close(); continue; }
    uint8_t* buf = (uint8_t*)ps_malloc(sz);
    if (!buf) { f.close(); continue; }
    f.read(buf, sz);
    f.close();
    sndPack[i].data = buf;
    sndPack[i].size = sz;
  }
  loadSlotTones();
}

int sndPackCount() {
  int n = 0;
  for (int i = 0; i < 6; i++) if (sndPack[i].data) n++;
  return n;
}

bool playPack(int i) {
  if (i < 0 || i > 5 || !sndPack[i].data) return false;
  M5.Speaker.setChannelVolume(1, systemVolume);
  M5.Speaker.playWav(sndPack[i].data, sndPack[i].size, 1, 1, true);
  return true;
}

// ---- Synthetische Tonfolgen (eine zusammenhängende Wiedergabe statt abgeschnittener Einzeltöne) ----
static int16_t* seqBuf[2] = {nullptr, nullptr};
static int seqIdx = 0;

void sfxSeq(const uint16_t* f, const uint16_t* d, int n) {
  seqIdx ^= 1;
  int16_t* buf = seqBuf[seqIdx];
  int pos = 0;
  float phase = 0.0f;
  for (int k = 0; k < n; k++) {
    int len = SND_SR * d[k] / 1000;
    for (int i = 0; i < len && pos < 8000; i++, pos++) {
      float env = fminf(1.0f, fminf(i / 80.0f, (len - i) / 160.0f));
      phase += 2.0f * (float)M_PI * f[k] / SND_SR;
      buf[pos] = (int16_t)(sinf(phase) * env * 10500.0f * systemVolume / 255.0f);
    }
  }
  M5.Speaker.setChannelVolume(1, 255);
  M5.Speaker.playRaw(buf, pos, SND_SR, false, 1, 1, true);
}

struct Seq { uint16_t f[2]; uint16_t d[2]; int n; };
static const Seq SEQ[3][3] = {   // [Profil][0 = Tap, 1 = Seite, 2 = Fehler]
  { {{1900, 2600}, {30, 45}, 2}, {{1300, 1950}, {40, 70}, 2}, {{330, 250}, {140, 220}, 2} },
  { {{1100, 0},    {55, 0},  1}, {{900, 0},     {90, 0},  1}, {{440, 0},   {220, 0},    1} },
  { {{700, 1500},  {35, 45}, 2}, {{500, 1000},  {50, 90}, 2}, {{900, 300}, {90, 180},   2} }
};

void sfxKindDefault(int kind) {
  if (!sfxReady()) return;
  if (soundProfile == 3 && playPack(kind)) return;
  int pr = (soundProfile == 3) ? 0 : soundProfile;
  const Seq& q = SEQ[pr][kind];
  sfxSeq(q.f, q.d, q.n);
}
// Tastenton (Platz 3) und Seitenwechsel (Platz 4): gewaehlter Ton, sonst das Systemklang-Profil
void sfxKind(int kind) {
  if (!sfxReady()) return;
  if (kind == 0 && slotTonePlay(3)) return;
  if (kind == 1 && slotTonePlay(4)) return;
  sfxKindDefault(kind);
}
void sfxTap()   { sfxKind(0); }   // Tastenton
void sfxPage()  { sfxKind(1); }   // Seitenwechsel
void sfxError() { sfxKind(2); }   // Fehler / abgelehnt

void sfxStartupDefault() {
  if (!sfxReady()) return;
  if (soundProfile == 3 && playPack(3)) return;
  static int16_t scaled[6400];
  for (int i = 0; i < 6400; ++i) scaled[i] = (int32_t)sndStartup[i] * systemVolume / 255;
  M5.Speaker.setChannelVolume(1, 255);
  M5.Speaker.playRaw(scaled, 6400, SND_SR, false, 1, 1, true);
}
// Startton (Platz 5): gewaehlter Ton, sonst der Standard
void sfxStartup() {
  if (!sfxReady()) return;
  if (slotTonePlay(5)) return;
  sfxStartupDefault();
}
void sfxChirp() {
  if (!sfxReady()) return;
  if (soundProfile == 3 && playPack(4)) return;
  static int16_t scaled[2400];
  for (int i = 0; i < 2400; ++i) scaled[i] = (int32_t)sndChirp[i] * systemVolume / 255;
  M5.Speaker.setChannelVolume(1, 255);
  M5.Speaker.playRaw(scaled, 2400, SND_SR, false, 1, 1, true);
}
// ---- Eigene Toene (SYSTEM -> TOENE WAEHLEN): Meldung, Tuerklingel, Timer, Tastenton, Reiterwechsel, Start, Roter Alarm ----
// Auswahl je Platz: "" = Standard, "b0".."b6" = eingebauter Ton, "f:name.wav" = Datei aus /sounds auf der SD-Karte
const int TONE_SLOTS = 7;            // 0 Meldung, 1 Tuerklingel, 2 Timer, 3 Tastenton, 4 Reiterwechsel, 5 Start, 6 Roter Alarm
const int TONE_BUILTIN = 7;
static const char* const TONE_NAMES[TONE_BUILTIN] = {"CHIRP", "PING", "DOPPELTON", "AUFSTEIGEND", "ABSTEIGEND", "TRILLER", "GONG"};
String  toneChoice[TONE_SLOTS];      // gespeicherte Auswahl
SndFile toneData[TONE_SLOTS] = {};   // geladene SD-Datei je Platz
static uint8_t* tonePrevBuf = nullptr;   // Puffer fuers Vorhoeren
static size_t   tonePrevSize = 0;
std::vector<String> toneListKey, toneListLabel;   // Liste auf der Seite TOENE
int toneSlot = 0, toneOffset = 0, toneCursor = 0;
bool toneSavedMsg = false;
static bool     tonePrevOn = false;      // Vorhoeren laeuft (wiederholt sich einige Sekunden)
static int      tonePrevSlot = 0;
static String   tonePrevKey;
static uint32_t tonePrevNextMs = 0, tonePrevEndMs = 0, tonePrevDurMs = 1100;
const uint32_t TONE_PREV_DELAY = 350;    // kurze Pause nach dem Antippen (Tastenton ist dann vorbei)
const uint32_t TONE_PREV_TOTAL = 4500;   // so lange wird vorgehoert

// Dauer einer WAV-Datei in ms (aus dem Kopf: Abtastrate, Kanaele, Bits); 1500 wenn der Kopf unklar ist
static uint32_t wavMs(const uint8_t* h, size_t size) {
  if (!h || size <= 44) return 1500;
  uint32_t rate = h[24] | (h[25] << 8) | (h[26] << 16) | ((uint32_t)h[27] << 24);
  uint32_t ch = h[22] | (h[23] << 8), bits = h[34] | (h[35] << 8);
  if (rate < 4000 || rate > 192000 || ch < 1 || ch > 2 || bits < 8 || bits > 32) return 1500;
  return (uint32_t)(((uint64_t)(size - 44) * 1000ULL) / ((uint64_t)rate * ch * (bits / 8)));
}

static bool toneLoadFile(const char* name, uint8_t** buf, size_t* sz) {
  *buf = nullptr; *sz = 0;
  if (!sdfs || !name || !name[0]) return false;
  String path = String("/sounds/") + name;
  File f = sdfs->open(path.c_str());
  if (!f) return false;
  size_t n = f.size();
  if (n < 64 || n > 1500000) { f.close(); return false; }
  uint8_t* b = (uint8_t*)ps_malloc(n);
  if (!b) { f.close(); return false; }
  f.read(b, n);
  f.close();
  *buf = b; *sz = n;
  return true;
}

// SD-Dateien der gewaehlten Plaetze neu laden (nach dem Start, nach einer neuen Auswahl)
void loadSlotTones() {
  for (int i = 0; i < TONE_SLOTS; i++) {
    if (toneData[i].data) { free(toneData[i].data); toneData[i].data = nullptr; toneData[i].size = 0; }
    if (toneChoice[i].startsWith("f:")) {
      uint8_t* b = nullptr; size_t n = 0;
      if (toneLoadFile(toneChoice[i].c_str() + 2, &b, &n)) { toneData[i].data = b; toneData[i].size = n; }
    }
  }
  applyAlertTone();
}

static uint32_t playBuiltinTone(int i) {
  static const uint16_t F[TONE_BUILTIN][4] = { {0, 0, 0, 0}, {1800, 0, 0, 0}, {1200, 1600, 0, 0}, {800, 1100, 1500, 2000},
                                               {2000, 1500, 1100, 800}, {1800, 1400, 1800, 1400}, {520, 390, 0, 0} };
  static const uint16_t D[TONE_BUILTIN][4] = { {0, 0, 0, 0}, {220, 0, 0, 0}, {120, 170, 0, 0}, {70, 70, 70, 120},
                                               {70, 70, 70, 120}, {60, 60, 60, 60}, {180, 300, 0, 0} };
  static const uint8_t  N[TONE_BUILTIN] = {0, 1, 2, 4, 4, 4, 2};
  if (i < 0 || i >= TONE_BUILTIN) return 0;
  if (i == 0) {                                  // CHIRP (ohne Sound-Pack)
    static int16_t scaled[2400];
    for (int k = 0; k < 2400; ++k) scaled[k] = (int32_t)sndChirp[k] * systemVolume / 255;
    M5.Speaker.setChannelVolume(1, 255);
    M5.Speaker.playRaw(scaled, 2400, SND_SR, false, 1, 1, true);
    return 150;
  }
  sfxSeq(F[i], D[i], N[i]);
  uint32_t ms = 0;
  for (int k = 0; k < N[i]; k++) ms += D[i][k];
  return ms;
}

// Spielt die gewaehlte Auswahl eines Platzes; false = Standard verwenden
bool slotTonePlay(int s) {
  if (s < 0 || s >= TONE_SLOTS) return false;
  const String& k = toneChoice[s];
  if (!k.length()) return false;
  if (k[0] == 'b') {
    int i = k.substring(1).toInt();
    if (i < 0 || i >= TONE_BUILTIN) return false;
    playBuiltinTone(i);
    return true;
  }
  if (toneData[s].data) {
    M5.Speaker.setChannelVolume(1, systemVolume);
    M5.Speaker.playWav(toneData[s].data, toneData[s].size, 1, 1, true);
    return true;
  }
  return false;                                  // Datei fehlt (SD-Karte?) -> Standardton
}

// Roter Alarm (Platz 6): Rueckruf fuer RedAlert.h. Gibt die Dauer zurueck, 0 = Standardton verwenden.
// Der Alarm spielt immer in voller Lautstaerke.
uint32_t alertToneCb() {
  const String& k = toneChoice[6];
  if (!k.length()) return 0;
  if (k[0] == 'b') {
    int sv = systemVolume;
    systemVolume = 255;
    uint32_t d = playBuiltinTone(k.substring(1).toInt());
    systemVolume = sv;
    return d;
  }
  if (toneData[6].data) {
    M5.Speaker.setChannelVolume(2, 255);
    M5.Speaker.playWav(toneData[6].data, toneData[6].size, 1, 2, false);
    return wavMs(toneData[6].data, toneData[6].size);
  }
  return 0;
}
void applyAlertTone() {
  if (toneChoice[6].length()) RedAlert::soundCb = alertToneCb;
  else RedAlert::soundCb = nullptr;
}

// Meldungston vom Handy: gewaehlter Ton, sonst /sounds/notify.wav, sonst der eingebaute Chirp
void sfxNotifyDefault() {
  if (!sfxReady()) return;
  if (playPack(5)) return;
  sfxChirp();
}
void sfxNotify() {
  if (!sfxReady()) return;
  if (slotTonePlay(0)) return;
  sfxNotifyDefault();
}
// Tuerklingel: gewaehlter Ton, sonst /sounds/doorbell.wav, sonst der normale Meldungston
void sfxDoorbellDefault() {
  if (!sfxReady()) return;
  if (sndDoorbell.data) {
    M5.Speaker.setChannelVolume(1, systemVolume);
    M5.Speaker.playWav(sndDoorbell.data, sndDoorbell.size, 1, 1, true);
    return;
  }
  sfxNotify();
}
void sfxDoorbell() {
  if (!sfxReady()) return;
  if (slotTonePlay(1)) return;
  sfxDoorbellDefault();
}
// Timer-Piepton: gewaehlter Ton, sonst der Chirp
void sfxTimer() {
  if (!sfxReady()) return;
  if (slotTonePlay(2)) return;
  sfxChirp();
}

// Vorhoeren eines Eintrags der Tonliste (auch bei ausgeschalteten Systemtoenen)
void tonePreview(int slot, const String& key) {
  if (!M5.Speaker.isEnabled()) return;
  bool so = soundOn;
  soundOn = true;
  if (!key.length()) {                              // STANDARD des jeweiligen Platzes
    tonePrevDurMs = 1500;
    if (slot == 0) sfxNotifyDefault();
    else if (slot == 1) sfxDoorbellDefault();
    else if (slot == 2) sfxChirp();
    else if (slot == 3) { tonePrevDurMs = 300; sfxKindDefault(0); }
    else if (slot == 4) { tonePrevDurMs = 300; sfxKindDefault(1); }
    else if (slot == 5) { tonePrevDurMs = 400; sfxStartupDefault(); }
    else {                                          // Roter Alarm: red_alert.wav, sonst der Notton
      if (RedAlert::wav) {
        M5.Speaker.setChannelVolume(1, systemVolume);
        M5.Speaker.playWav(RedAlert::wav, RedAlert::wavSize, 1, 1, true);
        tonePrevDurMs = wavMs(RedAlert::wav, RedAlert::wavSize);
      } else {
        static const uint16_t nf[2] = {600, 900}, nd[2] = {200, 200};
        sfxSeq(nf, nd, 2);
        tonePrevDurMs = 400;
      }
    }
  } else if (key[0] == 'b') {
    tonePrevDurMs = playBuiltinTone(key.substring(1).toInt());
  } else if (key.startsWith("f:")) {
    M5.Speaker.stop(1);
    if (tonePrevBuf) { free(tonePrevBuf); tonePrevBuf = nullptr; tonePrevSize = 0; }
    if (toneLoadFile(key.c_str() + 2, &tonePrevBuf, &tonePrevSize)) {
      tonePrevDurMs = wavMs(tonePrevBuf, tonePrevSize);
      M5.Speaker.setChannelVolume(1, systemVolume);
      M5.Speaker.playWav(tonePrevBuf, tonePrevSize, 1, 1, true);
    } else {
      sfxError();
    }
  }
  soundOn = so;
}

// Vorhoeren starten: kurz nach dem Antippen, dann wiederholt fuer einige Sekunden
void tonePreviewStart(int slot, const String& key) {
  uint32_t now = millis();
  tonePrevOn = true;
  tonePrevSlot = slot;
  tonePrevKey = key;
  tonePrevDurMs = 700;
  tonePrevNextMs = now + TONE_PREV_DELAY;
  tonePrevEndMs = now + TONE_PREV_DELAY + TONE_PREV_TOTAL;
}
void tonePreviewStop() { tonePrevOn = false; }

// Wird aus loop() aufgerufen
void toneTick() {
  if (!tonePrevOn) return;
  if (page != PAGE_SOUNDS) { tonePrevOn = false; return; }
  uint32_t now = millis();
  if ((int32_t)(now - tonePrevNextMs) < 0) return;
  if ((int32_t)(now - tonePrevEndMs) >= 0) { tonePrevOn = false; return; }
  tonePreview(tonePrevSlot, tonePrevKey);               // setzt tonePrevDurMs
  tonePrevNextMs = now + tonePrevDurMs + 600;           // 0,6 s Pause bis zur Wiederholung
}

// Liste aufbauen: STANDARD, eingebaute Toene, WAV-Dateien aus /sounds
void toneListBuild() {
  toneListKey.clear(); toneListLabel.clear();
  toneListKey.push_back("");  toneListLabel.push_back("STANDARD");
  for (int i = 0; i < TONE_BUILTIN; i++) {
    toneListKey.push_back(String("b") + i);
    toneListLabel.push_back(TONE_NAMES[i]);
  }
  std::vector<String> files;
  if (sdfs) {
    File d = sdfs->open("/sounds");
    if (d && d.isDirectory()) {
      File f = d.openNextFile();
      while (f && files.size() < 40) {
        String n = String(baseName(f.name()).c_str());
        String l = n; l.toLowerCase();
        if (!f.isDirectory() && n.length() && n[0] != '.' && l.endsWith(".wav")) files.push_back(n);
        f.close();
        f = d.openNextFile();
      }
      if (f) f.close();
    }
    if (d) d.close();
  }
  std::sort(files.begin(), files.end(), [](const String& a, const String& b) -> bool { return a < b; });
  for (auto& n : files) {
    toneListKey.push_back(String("f:") + n);
    toneListLabel.push_back(String("SD  ") + n);
  }
}

int toneIndexOf(const String& key) {
  for (int i = 0; i < (int)toneListKey.size(); i++) if (toneListKey[i] == key) return i;
  return 0;
}

// Sonar: kurzer Ping bei jeder Umdrehung
void sfxPing() {
  if (!sfxReady()) return;
  static const uint16_t pf[1] = {1500}, pd[1] = {90};
  sfxSeq(pf, pd, 1);
}

// =====================================================
//  Wetter (Open-Meteo, ohne API-Key)
// =====================================================
// ---------- Gespeicherte Einstellungen (Preferences) ----------
Preferences prefs;
char cfgSsid[40] = WIFI_SSID;
char cfgPass[72] = WIFI_PASS;
WifiCred wcred[WIFI_MAXN];            // gespeicherte WLANs, zuletzt benutztes zuerst
int      wcount = 0;
bool     wifiSavedView = false;       // WLAN-Seite zeigt gespeicherte Netze statt Scan-Ergebnis
volatile bool wifiRequest = false;    // Hintergrund-Task soll ein bekanntes WLAN suchen/verbinden
char locName[40] = WX_NAME;
char locLat[16]  = WX_LAT;
char locLon[16]  = WX_LON;

void radioSaveSlot(int i) {
  char k[8];
  prefs.begin("padd", false);
  snprintf(k, sizeof(k), "rn%d", i); prefs.putString(k, radio[i].name);
  snprintf(k, sizeof(k), "ru%d", i); prefs.putString(k, radio[i].url);
  prefs.end();
}

void radioSaveAll() {
  char k[8];
  prefs.begin("padd", false);
  for (int i = 0; i < RADIO_N; i++) {
    snprintf(k, sizeof(k), "rn%d", i); prefs.putString(k, radio[i].name);
    snprintf(k, sizeof(k), "ru%d", i); prefs.putString(k, radio[i].url);
  }
  prefs.putUChar("rinit", 1);
  prefs.end();
}

void radioLoad() {
  char k[8];
  memset(radio, 0, sizeof(radio));
  prefs.begin("padd", true);
  bool init = prefs.getUChar("rinit", 0) != 0;
  if (init) {
    for (int i = 0; i < RADIO_N; i++) {
      snprintf(k, sizeof(k), "rn%d", i); String n = prefs.getString(k, "");
      snprintf(k, sizeof(k), "ru%d", i); String u = prefs.getString(k, "");
      strlcpy(radio[i].name, n.c_str(), sizeof(radio[i].name));
      strlcpy(radio[i].url, u.c_str(), sizeof(radio[i].url));
    }
  }
  prefs.end();
  if (!init) radioSaveAll();
}

// Datei /radio.txt auf der SD-Karte: pro Zeile "Name|URL" (Platz 1 bis 20)
int radioImportSd() {
  if (!sdOk || !sdfs) return -1;
  File f = sdfs->open("/radio.txt");
  if (!f) return -2;
  int n = 0;
  while (f.available() && n < RADIO_N) {
    String l = f.readStringUntil('\n');
    l.trim();
    if (!l.length() || l[0] == '#') continue;
    int p = l.indexOf('|');
    if (p < 0) p = l.indexOf(';');
    if (p <= 0) continue;
    String nm = l.substring(0, p); nm.trim();
    String u = l.substring(p + 1); u.trim();
    if (!u.length()) continue;
    strlcpy(radio[n].name, nm.c_str(), sizeof(radio[n].name));
    strlcpy(radio[n].url, u.c_str(), sizeof(radio[n].url));
    n++;
  }
  f.close();
  radioSaveAll();
  return n;
}

void saveUiPrefs() {
  prefs.begin("padd", false);
  prefs.putUChar("mvol", (uint8_t)musicVolume);
  prefs.putUChar("svol", (uint8_t)systemVolume);
  prefs.putUChar("theme", (uint8_t)themeIndex);
  prefs.putUChar("sndprof", (uint8_t)soundProfile);
  prefs.putUChar("lang", (uint8_t)lang);
  prefs.putUChar("flip", (uint8_t)screenFlip);
  prefs.putUChar("rmode", (uint8_t)rotMode);
  prefs.putChar("iax", (int8_t)imuAxis);
  prefs.putChar("isg", (int8_t)imuSign);
  prefs.putUChar("if0", (uint8_t)imuFlip0);
  prefs.putUChar("wmot", wakeMotion ? 1 : 0);
  prefs.putUChar("spk", (uint8_t)spkMode);
  prefs.putUChar("spkinv", spkInv ? 1 : 0);
  prefs.putUChar("alh", alHour);
  prefs.putUChar("alm", alMin);
  prefs.putUChar("almode", alMode);
  prefs.putUChar("alsnd", alSound);
  prefs.putUChar("alrad", alRadio);
  prefs.putUChar("antext", antExt);
  prefs.putUChar("sping", sonarPing ? 1 : 0);
  prefs.putUInt("tmset", tmSetSec);
  prefs.putUChar("ssmode", ssMode);
  for (int i = 0; i < TONE_SLOTS; i++) { char k[8]; snprintf(k, sizeof(k), "tn%d", i); prefs.putString(k, toneChoice[i]); }
  prefs.end();
}

void setLanguage(int l) {
  lang = constrain(l, 0, 2);
  saveUiPrefs();
}

void applyRotation() {
  M5.Display.setRotation(screenFlip ? flippedRot : landscapeRot);
}

void applyTheme() {
  // 0 LCARS klassisch, 1 Blau, 2 Rotalarm
  if (themeIndex == 1) {
    C_BG=RGB(2,8,22); C_ORANGE=RGB(70,170,235); C_PEACH=RGB(170,220,255);
    C_PURPLE=RGB(70,95,180); C_BLUE=RGB(30,130,220); C_RED=RGB(255,90,80);
    C_TEXT=RGB(205,230,255); C_DIM=RGB(35,55,85);
  } else if (themeIndex == 2) {
    C_BG=RGB(18,0,0); C_ORANGE=RGB(255,55,35); C_PEACH=RGB(255,170,130);
    C_PURPLE=RGB(150,25,35); C_BLUE=RGB(210,45,35); C_RED=RGB(255,0,0);
    C_TEXT=RGB(255,205,180); C_DIM=RGB(75,25,25);
  } else {
    C_BG=RGB(0,0,0); C_ORANGE=RGB(255,153,0); C_PEACH=RGB(255,204,153);
    C_PURPLE=RGB(204,153,204); C_BLUE=RGB(153,153,255); C_RED=RGB(204,102,102);
    C_TEXT=RGB(255,204,153); C_DIM=RGB(60,50,60);
  }
  C_WHITE = 0xFFFF;
  if (nightActive) {   // Nachtfarben: dunkles Rot, Blau und Lila
    C_BG=RGB(0,0,0); C_ORANGE=RGB(175,30,30); C_PEACH=RGB(75,115,205);
    C_PURPLE=RGB(115,50,145); C_BLUE=RGB(35,75,175); C_RED=RGB(200,30,30);
    C_TEXT=RGB(75,115,205); C_DIM=RGB(30,30,60); C_WHITE=RGB(90,125,210);
  }
}

void loadPrefs() {
  prefs.begin("padd", true);
  musicVolume = prefs.getUChar("mvol", 150); volume = musicVolume;
  systemVolume = prefs.getUChar("svol", 180);
  themeIndex = prefs.getUChar("theme", 0);
  soundProfile = prefs.getUChar("sndprof", 0);
  lang = prefs.getUChar("lang", 0);
  screenFlip = prefs.getUChar("flip", 0);
  rotMode = prefs.getUChar("rmode", screenFlip ? 1 : 0) % 3;
  if (rotMode == 0) screenFlip = 0;
  if (rotMode == 1) screenFlip = 1;
  imuAxis = prefs.getChar("iax", -1);
  if (imuAxis < 0 || imuAxis > 2) imuAxis = -1;
  imuSign = prefs.getChar("isg", 1) < 0 ? -1 : 1;
  imuFlip0 = prefs.getUChar("if0", 0) ? 1 : 0;
  wakeMotion = prefs.getUChar("wmot", 1) != 0;
  spkMode = prefs.getUChar("spk", 0) % 3;
  spkInv = prefs.getUChar("spkinv", 0) != 0;
  alHour = prefs.getUChar("alh", 7) % 24;
  alMin  = prefs.getUChar("alm", 0) % 60;
  alMode = prefs.getUChar("almode", 0) % 3;
  alSound = prefs.getUChar("alsnd", 0) % 2;
  alRadio = prefs.getUChar("alrad", 0) % RADIO_N;
  antExt = prefs.getUChar("antext", 0) ? 1 : 0;
  sonarPing = prefs.getUChar("sping", 1) != 0;
  tmSetSec = prefs.getUInt("tmset", 300);
  if (tmSetSec < 1 || tmSetSec > 5999) tmSetSec = 300;
  tmRemainMs = tmSetSec * 1000UL;
  ssMode = prefs.getUChar("ssmode", 0) % 4;
  prevMinHeapKB = prefs.getUInt("minheap", 0);
  for (int i = 0; i < TONE_SLOTS; i++) {
    char k[8]; snprintf(k, sizeof(k), "tn%d", i);
    String t = prefs.getString(k, "");
    if (t.length() > 60 || !(t.startsWith("b") || t.startsWith("f:"))) t = "";
    toneChoice[i] = t;
  }
  String v = prefs.getString("ssid", "");
  if (v.length()) {
    strlcpy(cfgSsid, v.c_str(), sizeof(cfgSsid));
    strlcpy(cfgPass, prefs.getString("pass", "").c_str(), sizeof(cfgPass));
  }
  {
    char k[8];
    wcount = min((int)prefs.getUChar("wn", 0), WIFI_MAXN);
    int m = 0;
    for (int i = 0; i < wcount; i++) {
      snprintf(k, sizeof(k), "ws%d", i); String a = prefs.getString(k, "");
      snprintf(k, sizeof(k), "wp%d", i); String b = prefs.getString(k, "");
      if (!a.length()) continue;
      strlcpy(wcred[m].ssid, a.c_str(), sizeof(wcred[m].ssid));
      strlcpy(wcred[m].pass, b.c_str(), sizeof(wcred[m].pass));
      m++;
    }
    wcount = m;
    if (wcount == 0 && cfgSsid[0]) wifiAdd(cfgSsid, cfgPass);   // altes einzelnes WLAN uebernehmen
  }
  v = prefs.getString("loc", "");
  if (v.length()) {
    strlcpy(locName, v.c_str(), sizeof(locName));
    strlcpy(locLat, prefs.getString("lat", WX_LAT).c_str(), sizeof(locLat));
    strlcpy(locLon, prefs.getString("lon", WX_LON).c_str(), sizeof(locLon));
  }
  prefs.end();
}
int wifiFind(const char* ssid) {
  for (int i = 0; i < wcount; i++) if (!strcmp(wcred[i].ssid, ssid)) return i;
  return -1;
}

// Netz merken (oder Passwort aktualisieren) und an die erste Stelle setzen. true = Liste hat sich geaendert
bool wifiAdd(const char* ssid, const char* pass) {
  if (!ssid || !ssid[0] || !strcmp(ssid, "DEIN_WLAN")) return false;
  int i = wifiFind(ssid);
  if (i == 0 && !strcmp(wcred[0].pass, pass)) return false;
  if (i < 0) { if (wcount < WIFI_MAXN) wcount++; i = wcount - 1; }
  for (int k = i; k > 0; k--) wcred[k] = wcred[k - 1];
  memset(&wcred[0], 0, sizeof(WifiCred));
  strlcpy(wcred[0].ssid, ssid, sizeof(wcred[0].ssid));
  strlcpy(wcred[0].pass, pass, sizeof(wcred[0].pass));
  return true;
}

void saveWifiPrefs() {
  char k[8];
  prefs.begin("padd", false);
  prefs.putString("ssid", cfgSsid);
  prefs.putString("pass", cfgPass);
  prefs.putUChar("wn", (uint8_t)wcount);
  for (int i = 0; i < WIFI_MAXN; i++) {
    snprintf(k, sizeof(k), "ws%d", i); prefs.putString(k, i < wcount ? wcred[i].ssid : "");
    snprintf(k, sizeof(k), "wp%d", i); prefs.putString(k, i < wcount ? wcred[i].pass : "");
  }
  prefs.end();
}

void wifiForget(int i) {
  if (i < 0 || i >= wcount) return;
  for (int k = i; k < wcount - 1; k++) wcred[k] = wcred[k + 1];
  wcount--;
  memset(&wcred[wcount], 0, sizeof(WifiCred));
  saveWifiPrefs();
}
void saveLocPrefs() {
  prefs.begin("padd", false);
  prefs.putString("loc", locName);
  prefs.putString("lat", locLat);
  prefs.putString("lon", locLon);
  prefs.end();
}

// ---------- Ortssuche ----------
struct GeoRes { char name[40]; char admin[32]; char country[24]; float lat, lon; };
GeoRes geoRes[5];
int geoCount = 0;
volatile int  geoState = 0;                 // 0 leer, 1 suche, 2 fertig, 3 fehler
volatile bool geoRequest = false, geoChanged = false;
char geoQuery[48] = "";
char geoMsg[96]   = "";
void setGeoMsg(const char* m) { strlcpy(geoMsg, m, sizeof(geoMsg)); }

String urlEncode(const char* s) {
  String o;
  char b[4];
  for (; *s; s++) {
    uint8_t c = (uint8_t)*s;
    if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') o += (char)c;
    else { snprintf(b, sizeof(b), "%%%02X", c); o += b; }
  }
  return o;
}

// UTF-8 -> ASCII (die Schrift kennt keine Umlaute)
String asciiFold(const char* s) {
  String o;
  for (const uint8_t* p = (const uint8_t*)s; *p; p++) {
    uint8_t c = *p;
    if (c < 0x80) { o += (char)c; continue; }
    if (c == 0xC3 && p[1]) {
      uint8_t d = *++p;
      switch (d) {
        case 0xA4: o += "ae"; break;  case 0xB6: o += "oe"; break;  case 0xBC: o += "ue"; break;
        case 0x84: o += "Ae"; break;  case 0x96: o += "Oe"; break;  case 0x9C: o += "Ue"; break;
        case 0x9F: o += "ss"; break;
        case 0xA8: case 0xA9: case 0xAA: case 0x88: case 0x89: o += "e"; break;
        case 0xA0: case 0xA1: case 0xA2: o += "a"; break;
        case 0xA7: o += "c"; break;
        case 0xB3: case 0xB4: o += "o"; break;
        case 0xAD: case 0xAE: o += "i"; break;
        case 0xB9: case 0xBA: o += "u"; break;
        case 0xB1: o += "n"; break;
        default: o += "?";
      }
      continue;
    }
    while ((p[1] & 0xC0) == 0x80) p++;
    o += '?';
  }
  return o;
}

String foldText(const char* s) { return (lang == LANG_JA) ? String(s) : asciiFold(s); }

String cutUtf8(const String& str, int maxBytes) {
  if ((int)str.length() <= maxBytes) return str;
  int cut = maxBytes;
  while (cut > 0 && (((uint8_t)str[cut]) & 0xC0) == 0x80) cut--;
  return str.substring(0, cut);
}

struct Weather {
  bool  valid = false;
  float temp = 0, feels = 0, wind = 0, press = 0;
  int   hum = 0, code = 0;
  char  updated[8] = "--:--";
  int   dcode[4] = {0};
  float dmax[4] = {0}, dmin[4] = {0};
  char  dday[4][12] = {{0}};
};
Weather wx;
char wxStatus[96] = "";
void setWx(const char* m) { strlcpy(wxStatus, m, sizeof(wxStatus)); }
volatile bool wxRequest = false, wxChanged = false, wxManual = false, wxFail = false;
volatile bool ntpReady = false;
struct tm ntpTm;
volatile bool     timeRequest = false;   // Zeitabgleich per Knopf angefordert
volatile bool     timeChanged = false;   // Ergebnis liegt vor -> Anzeige aktualisieren
volatile uint8_t  timeState = 0;         // 0 = nichts, 1 = laeuft, 2 = ok, 3 = fehlgeschlagen
volatile uint32_t timeStateMs = 0;       // Zeitpunkt der letzten Statusaenderung
volatile bool     ntpCbFlag = false;
uint32_t          lastTimeSync = 0;      // millis() des letzten erfolgreichen Abgleichs (0 = noch nie)

#if ENABLE_WIFI
static bool wifiTry(const char* ssid, const char* pass, uint32_t ms) {
  WiFi.mode(WIFI_STA);
  WiFi.disconnect(false);
  vTaskDelay(pdMS_TO_TICKS(100));
  WiFi.begin(ssid, pass);
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < ms) vTaskDelay(pdMS_TO_TICKS(250));
  return WiFi.status() == WL_CONNECTED;
}

// Verbindet mit dem zuletzt gewaehlten WLAN, sonst mit dem staerksten gespeicherten in Reichweite
bool wifiEnsure() {
  if (WiFi.status() == WL_CONNECTED) return true;
  bool haveCfg = cfgSsid[0] && strcmp(cfgSsid, "DEIN_WLAN") != 0;
  if (!haveCfg && wcount == 0) {
    setWx(tr("KEIN WLAN: UNTER WLAN NETZ WAEHLEN"));
    return false;
  }
  setWx(tr("VERBINDE MIT WLAN ..."));
  WiFi.mode(WIFI_STA);

  struct Cand { char ssid[40]; char pass[72]; int rssi; };
  static Cand cand[WIFI_MAXN + 1];
  int nc = 0;
  int n = WiFi.scanNetworks();
  if (n < 0) n = 0;
  auto rssiOf = [&](const char* ss) -> int {
    int best = -999;
    for (int i = 0; i < n; i++) if (WiFi.SSID(i) == ss && (int)WiFi.RSSI(i) > best) best = (int)WiFi.RSSI(i);
    return best;
  };
  auto addCand = [&](const char* ss, const char* pw, int bonus) {
    int r = rssiOf(ss);
    if (r == -999) return;
    strlcpy(cand[nc].ssid, ss, sizeof(cand[nc].ssid));
    strlcpy(cand[nc].pass, pw, sizeof(cand[nc].pass));
    cand[nc].rssi = r + bonus;
    nc++;
  };
  if (haveCfg) addCand(cfgSsid, cfgPass, 1000);                            // zuletzt gewaehltes/benutztes Netz zuerst
  for (int i = 0; i < wcount; i++) {
    if (haveCfg && !strcmp(wcred[i].ssid, cfgSsid)) continue;
    addCand(wcred[i].ssid, wcred[i].pass, 0);
  }
  WiFi.scanDelete();
  for (int i = 1; i < nc; i++)                                              // nach Signal sortieren
    for (int j = i; j > 0 && cand[j].rssi > cand[j - 1].rssi; j--) { Cand t = cand[j]; cand[j] = cand[j - 1]; cand[j - 1] = t; }
  if (nc == 0) {                                                            // evtl. verstecktes Netz: Einstellung direkt versuchen
    const char* ss = haveCfg ? cfgSsid : wcred[0].ssid;
    const char* pw = haveCfg ? cfgPass : wcred[0].pass;
    strlcpy(cand[0].ssid, ss, sizeof(cand[0].ssid));
    strlcpy(cand[0].pass, pw, sizeof(cand[0].pass));
    nc = 1;
  }
  for (int i = 0; i < nc; i++) {
    if (wifiTry(cand[i].ssid, cand[i].pass, 12000)) {
      strlcpy(cfgSsid, cand[i].ssid, sizeof(cfgSsid));
      strlcpy(cfgPass, cand[i].pass, sizeof(cfgPass));
      if (wifiAdd(cfgSsid, cfgPass)) saveWifiPrefs();
      return true;
    }
  }
  setWx(tr("WLAN-VERBINDUNG FEHLGESCHLAGEN"));
  return false;
}

// GET mit bis zu 3 Versuchen: bei Verbindungsfehlern (Code <= 0) fehlt oft nur kurz Speicher fuer die Verschluesselung
static int httpGetRetry(HTTPClient& http, WiFiClientSecure& client, const String& url) {
  int code = http.GET();
  for (int i = 1; i < 3 && code <= 0; i++) {
    http.end();
    client.stop();
    vTaskDelay(pdMS_TO_TICKS(1500));
    if (!http.begin(client, url)) break;
    code = http.GET();
  }
  return code;
}

// Holt eine URL. Zuerst als normales http (braucht viel weniger internen Speicher als die
// Verschluesselung). Klappt das nicht (z. B. Weiterleitung auf https), folgt https mit Wiederholung.
static int httpFetch(const String& httpsUrl, String& body) {
  BbYieldGuard yieldGuard;
  {
    WiFiClient plain;
    HTTPClient h;
    h.setConnectTimeout(5000);
    h.setTimeout(8000);
    String u = httpsUrl;
    u.replace("https://", "http://");
    if (h.begin(plain, u)) {
      int c = h.GET();
      if (c == 200) { body = h.getString(); h.end(); return 200; }
      h.end();
    }
  }
  WiFiClientSecure client;
  client.setInsecure();                       // keine Zertifikatspruefung (nur oeffentliche Wetterdaten)
  HTTPClient http;
  http.setTimeout(10000);
  if (!http.begin(client, httpsUrl)) return -100;
  int code = httpGetRetry(http, client, httpsUrl);
  if (code == 200) body = http.getString();
  http.end();
  return code;
}

bool fetchGeo() {
  geoCount = 0;
  String url = String("https://geocoding-api.open-meteo.com/v1/search?count=5&language=") + LANG_CODES[lang] +
               "&format=json&name=" + urlEncode(geoQuery);
  String body;
  int code = httpFetch(url, body);
  if (code != 200) { snprintf(geoMsg, sizeof(geoMsg), tr("HTTP-FEHLER %d"), code); return false; }
  JsonDocument doc;
  if (deserializeJson(doc, body)) { setGeoMsg(tr("DATENFORMAT-FEHLER")); return false; }
  JsonArray arr = doc["results"].as<JsonArray>();
  if (arr.isNull() || arr.size() == 0) { setGeoMsg(tr("KEINE TREFFER")); return false; }
  for (JsonObject o : arr) {
    if (geoCount >= 5) break;
    GeoRes& g = geoRes[geoCount++];
    strlcpy(g.name,    foldText(o["name"] | "").c_str(),    sizeof(g.name));
    strlcpy(g.admin,   foldText(o["admin1"] | "").c_str(),  sizeof(g.admin));
    strlcpy(g.country, foldText(o["country"] | "").c_str(), sizeof(g.country));
    g.lat = o["latitude"] | 0.0f;
    g.lon = o["longitude"] | 0.0f;
  }
  return geoCount > 0;
}

bool fetchWeather() {
  setWx(tr("LADE WETTERDATEN ..."));
  String url = String("https://api.open-meteo.com/v1/forecast?latitude=") + locLat +
               "&longitude=" + locLon +
               "&current=temperature_2m,apparent_temperature,relative_humidity_2m,weather_code,wind_speed_10m,pressure_msl"
               "&daily=weather_code,temperature_2m_max,temperature_2m_min"
               "&timezone=auto&forecast_days=5";
  String body;
  int code = httpFetch(url, body);
  if (code != 200) {
    snprintf(wxStatus, sizeof(wxStatus), tr("HTTP-FEHLER %d"), code);
    return false;
  }

  JsonDocument doc;
  if (deserializeJson(doc, body)) { setWx(tr("DATENFORMAT-FEHLER")); return false; }

  JsonObject c = doc["current"];
  wx.temp  = c["temperature_2m"] | 0.0f;
  wx.feels = c["apparent_temperature"] | 0.0f;
  wx.hum   = c["relative_humidity_2m"] | 0;
  wx.code  = c["weather_code"] | 0;
  wx.wind  = c["wind_speed_10m"] | 0.0f;
  wx.press = c["pressure_msl"] | 0.0f;
  const char* tm = c["time"] | "";
  if (strlen(tm) >= 16) { strncpy(wx.updated, tm + 11, 5); wx.updated[5] = 0; }

  JsonObject d = doc["daily"];
  for (int i = 0; i < 4; i++) {
    wx.dcode[i] = d["weather_code"][i + 1] | 0;
    wx.dmax[i]  = d["temperature_2m_max"][i + 1] | 0.0f;
    wx.dmin[i]  = d["temperature_2m_min"][i + 1] | 0.0f;
    strlcpy(wx.dday[i], d["time"][i + 1] | "", sizeof(wx.dday[i]));
  }
  wx.valid = true;
  setWx("OK");
  return true;
}

static void ntpCb(struct timeval*) { ntpCbFlag = true; }

// Holt die aktuelle Zeit per NTP (startet SNTP neu und wartet bis zu 10 s auf die Antwort)
bool syncTimeNow() {
  ntpCbFlag = false;
  sntp_set_time_sync_notification_cb(ntpCb);
  configTzTime(WX_TZ, "pool.ntp.org", "time.nist.gov");
  uint32_t t0 = millis();
  while (!ntpCbFlag && millis() - t0 < 10000) vTaskDelay(pdMS_TO_TICKS(200));
  if (!ntpCbFlag) return false;
  struct tm ti;
  if (!getLocalTime(&ti, 1000) || ti.tm_year + 1900 < 2024) return false;
  ntpTm = ti;
  ntpReady = true;
  lastTimeSync = millis() ? millis() : 1;
  return true;
}

void weatherTask(void*) {
  uint32_t last = 0;
  bool first = true;
  for (;;) {
    if (wifiRequest) {                       // verlorenes WLAN: bekanntes Netz suchen
      wifiRequest = false;
      if (wifiEnsure()) wxRequest = true;
    }
    if (geoRequest) {
      geoRequest = false;
      bool ok = wifiEnsure();
      if (!ok) strlcpy(geoMsg, wxStatus, sizeof(geoMsg)); else ok = fetchGeo();
      geoState = ok ? 2 : 3;
      geoChanged = true;
    }
    if (timeRequest) {
      timeRequest = false;
      timeState = 1; timeStateMs = millis(); timeChanged = true;
      bool ok = wifiEnsure() && syncTimeNow();
      timeState = ok ? 2 : 3; timeStateMs = millis(); timeChanged = true;
    }
    if (first || wxRequest || millis() - last > 15UL * 60UL * 1000UL) {
      first = false;
      wxRequest = false;
      bool ok = wifiEnsure() && fetchWeather();
      if (WiFi.status() == WL_CONNECTED && (lastTimeSync == 0 || millis() - lastTimeSync > 6UL * 3600UL * 1000UL)) syncTimeNow();
      last = ok ? millis() : millis() - 14UL * 60UL * 1000UL;   // bei Fehler Retry nach 1 min
      wxFail = !ok;
      wxChanged = true;
    }
    vTaskDelay(pdMS_TO_TICKS(300));
  }
}
#endif

const char* wxText(int c) {
  if (c == 0) return tr("KLAR");
  if (c == 1) return tr("UEBERWIEGEND KLAR");
  if (c == 2) return tr("TEILS BEWOELKT");
  if (c == 3) return tr("BEDECKT");
  if (c == 45 || c == 48) return tr("NEBEL");
  if (c >= 51 && c <= 57) return tr("NIESELREGEN");
  if (c == 66 || c == 67) return tr("GEFRIERENDER REGEN");
  if (c >= 61 && c <= 65) return tr("REGEN");
  if (c == 77) return tr("SCHNEEKOERNER");
  if (c >= 71 && c <= 75) return tr("SCHNEEFALL");
  if (c >= 80 && c <= 82) return tr("REGENSCHAUER");
  if (c == 85 || c == 86) return tr("SCHNEESCHAUER");
  if (c >= 95) return tr("GEWITTER");
  return tr("UNBEKANNT");
}

static void wxCloud(int cx, int cy, int s, uint16_t col) {
  cv.fillCircle(cx - s / 6, cy, s / 6, col);
  cv.fillCircle(cx + s / 20, cy - s / 6, s / 5, col);
  cv.fillCircle(cx + s / 4, cy, s / 7, col);
  cv.fillRoundRect(cx - s / 3, cy - s / 12, 2 * s / 3 + s / 10, s / 4, s / 8, col);
}

static void wxSun(int cx, int cy, int s, uint16_t col) {
  cv.fillCircle(cx, cy, s / 4, col);
  float r = fmaxf(1.5f, s / 50.0f);
  for (int i = 0; i < 8; i++) {
    float a = i * (float)M_PI / 4.0f;
    cv.drawWideLine(cx + cosf(a) * s * 0.34f, cy + sinf(a) * s * 0.34f,
                    cx + cosf(a) * s * 0.50f, cy + sinf(a) * s * 0.50f, r, col);
  }
}

void drawWxIcon(int cx, int cy, int s, int code) {
  float r = fmaxf(1.5f, s / 40.0f);
  if (code == 0) { wxSun(cx, cy, s, C_ORANGE); return; }
  if (code == 1 || code == 2) {
    wxSun(cx - s / 6, cy - s / 6, s * 3 / 4, C_ORANGE);
    wxCloud(cx + s / 12, cy + s / 10, s, C_PURPLE);
    return;
  }
  int ccy = cy - s / 10;
  wxCloud(cx, ccy, s, C_PURPLE);
  int y0 = ccy + s / 5;
  bool rain  = (code >= 51 && code <= 67) || (code >= 80 && code <= 82);
  bool snow  = (code >= 71 && code <= 77) || code == 85 || code == 86;
  bool storm = code >= 95;
  bool fog   = (code == 45 || code == 48);
  if (rain) {
    for (int i = 0; i < 3; i++) {
      int x = cx - s / 5 + i * s / 5;
      cv.drawWideLine(x, y0, x - s / 12, y0 + s / 4, r, C_BLUE);
    }
  } else if (snow) {
    for (int i = 0; i < 3; i++) {
      int x = cx - s / 5 + i * s / 5;
      cv.fillCircle(x, y0 + s / 8 + (i % 2) * s / 10, fmaxf(2.0f, s / 22.0f), C_TEXT);
    }
  } else if (storm) {
    cv.fillTriangle(cx + s / 12, y0 - s / 20, cx - s / 8, y0 + s / 6, cx + s / 30, y0 + s / 6, C_ORANGE);
    cv.fillTriangle(cx + s / 30, y0 + s / 8, cx - s / 12, y0 + s / 3, cx + s / 8, y0 + s / 8, C_ORANGE);
  } else if (fog) {
    for (int i = 0; i < 3; i++)
      cv.drawWideLine(cx - s / 3, y0 + i * s / 10, cx + s / 3, y0 + i * s / 10, r, C_PEACH);
  }
}

const char* wdName(int d) {
  static const char* DE[] = {"SO", "MO", "DI", "MI", "DO", "FR", "SA"};
  static const char* EN[] = {"SU", "MO", "TU", "WE", "TH", "FR", "SA"};
  static const char* JA[] = {"日", "月", "火", "水", "木", "金", "土"};
  d = constrain(d, 0, 6);
  return (lang == LANG_JA) ? JA[d] : (lang == LANG_EN ? EN[d] : DE[d]);
}

void drawWeather() {
  cv.fillSprite(C_BG);

  // Buttons (im Sprite gezeichnet, Touch-Bereiche separat registriert)
  uiFont(cv, 18, true);
  cv.setTextColor(C_WHITE);
  cv.setTextDatum(middle_center);
  lcFill(cv, 490, 10, 230, 52, 26, C_PURPLE);
  cv.drawString(tr("ORT"), 605, 36);
  lcFill(cv, 740, 10, 230, 52, 26, C_BLUE);
  cv.drawString(tr("UPDATE"), 855, 36);

  uiFont(cv, 18, true);
  cv.setTextColor(C_PEACH);
  cv.setTextDatum(top_left);
  cv.drawString(locName, 10, 10);

#if !ENABLE_WIFI
  uiFont(cv, 18, false);
  cv.setTextColor(C_RED);
  cv.drawString(tr("WLAN IM SKETCH DEAKTIVIERT"), 10, 110);
  cv.setTextColor(C_TEXT);
  cv.drawString(tr("ENABLE_WIFI auf 1 setzen."), 10, 165);
  pushCv();
  return;
#else
  if (!wx.valid) {
    uiFont(cv, 18, false);
    cv.setTextColor(C_ORANGE);
    cv.drawString(wxStatus, 10, 110);
    pushCv();
    return;
  }

  drawWxIcon(130, 125, 170, wx.code);
  uiFont(cv, 18, false);
  cv.setTextColor(C_ORANGE);
  cv.setTextDatum(top_left);
  cv.drawString(wxText(wx.code), 10, 215);

  char b[40];
  snprintf(b, sizeof(b), "%.1f", wx.temp);
  cv.setFont(&fonts::FreeSansBold24pt7b);
  cv.setTextSize(2);
  cv.setTextColor(C_PEACH);
  cv.drawString(b, 10, 255);
  int w = cv.textWidth(b);
  cv.drawCircle(10 + w + 14, 255 + 18, 11, C_PEACH);
  cv.drawCircle(10 + w + 14, 255 + 18, 9, C_PEACH);
  cv.drawString("C", 10 + w + 32, 255);
  cv.setTextSize(1);

  uiFont(cv, 18, false);
  const char* lab[5] = {tr("GEFUEHLT"), tr("FEUCHTE"), tr("WIND"), tr("DRUCK"), tr("STAND")};
  char val[5][24];
  snprintf(val[0], 24, "%.1f C", wx.feels);
  snprintf(val[1], 24, "%d %%", wx.hum);
  snprintf(val[2], 24, "%.0f km/h", wx.wind);
  snprintf(val[3], 24, "%.0f hPa", wx.press);
  snprintf(val[4], 24, "%s", wx.updated);
  for (int i = 0; i < 5; i++) {
    int y = 90 + i * 50;
    cv.setTextColor(C_TEXT);   cv.drawString(lab[i], 500, y);
    cv.setTextColor(C_ORANGE); cv.drawString(val[i], 750, y);
  }

  int cw = 230, cyc = CH - 150;
  for (int i = 0; i < 4; i++) {
    int x = i * (cw + 20);
    lcFill(cv, x, cyc, cw, 140, 28, C_DIM);
    int yy = 0, mm = 0, dd = 0;
    sscanf(wx.dday[i], "%d-%d-%d", &yy, &mm, &dd);
    struct tm t = {};
    t.tm_year = yy - 1900; t.tm_mon = mm - 1; t.tm_mday = dd;
    mktime(&t);
    uiFont(cv, 18, true);
    cv.setTextColor(C_PEACH);
    cv.setTextDatum(top_center);
    cv.drawString(wdName(t.tm_wday), x + cw / 2, cyc + 6);
    drawWxIcon(x + cw / 2, cyc + 78, 64, wx.dcode[i]);
    uiFont(cv, 12, false);
    cv.setTextColor(C_TEXT);
    snprintf(b, sizeof(b), "%.0f / %.0f C", wx.dmax[i], wx.dmin[i]);
    cv.drawString(b, x + cw / 2, cyc + 108);
  }
  pushCv();
#endif
}

void drawWeatherPage() {
  drawFrame(tr("WETTERSTATION"));
  drawHeaderStatus();
  buttons.push_back({CONT_X + 490, CONT_Y + 10, 230, 52, "", C_PURPLE, ID_WXLOC});
  buttons.push_back({CONT_X + 740, CONT_Y + 10, 230, 52, "", C_BLUE, ID_WXREFRESH});
  drawWeather();
}

