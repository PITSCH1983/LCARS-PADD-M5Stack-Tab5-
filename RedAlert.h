#pragma once
// ============================================================
//  RED ALERT fuer den Tab5-PADD (Version 3: Original-Look mit Animation)
//  - lokal ausloesbar (Button SYSTEM -> ROTER ALARM)
//  - optional per Google Home ueber Sinric Pro (RED_ALERT_SINRIC = 1)
//  Benoetigt: M5Unified; fuer Google Home die Bibliothek "SinricPro"
//  Die .ino muss dafuer NICHT geaendert werden (gleiche Schnittstelle).
// ============================================================
#include <M5Unified.h>
#include <FS.h>
#include <math.h>

#ifndef RED_ALERT_SINRIC
  #define RED_ALERT_SINRIC 1
#endif

#if RED_ALERT_SINRIC
  #include <WiFi.h>
  #include <SinricPro.h>
  #include <SinricProSwitch.h>
  // --- Zugangsdaten aus dem Sinric-Pro-Dashboard (sinric.pro) ---
  #define SINRIC_APP_KEY     "HIER-APP-KEY"
  #define SINRIC_APP_SECRET  "HIER-APP-SECRET"
  #define SINRIC_SWITCH_ID   "HIER-DEVICE-ID"   // Geraet vom Typ "Switch"
#endif

#define RED_ALERT_WAV  "/sounds/red_alert.wav"   // optional, auf der SD-Karte
#ifndef RED_ALERT_GAP_MS
  #define RED_ALERT_GAP_MS 1000   // Pause zwischen zwei Alarmtoenen in Millisekunden (nur Ton)
#endif

namespace RedAlert {

static bool     active    = false;
static uint32_t lastFrame = 0;
static uint32_t startMs   = 0;
static bool     sndPlaying = false;
static uint32_t sndStartMs = 0;
static uint32_t sndNextMs  = 0;
static uint8_t* wav       = nullptr;
static size_t   wavSize   = 0;
static M5Canvas* spr      = nullptr;   // Puffer, damit die Animation nicht flackert
static void   (*onEnd)()   = nullptr;   // nach dem Alarm: Bildschirm neu zeichnen
static void   (*onStart)() = nullptr;   // vor dem Alarm: Musik/Mikrofon stoppen
static const char* subtitle = "TIPPEN ZUM BEENDEN";
// Optional: eigener Alarmton. Der Rueckruf spielt einen Ton und gibt dessen Dauer in ms zurueck;
// 0 = nicht spielbar -> Standardton (red_alert.wav bzw. Notton).
static uint32_t (*soundCb)() = nullptr;
#if RED_ALERT_SINRIC
static bool     sinricStarted = false;
static SinricProSwitch& sw() { return SinricPro[SINRIC_SWITCH_ID]; }
#endif

static void loadWav(fs::FS* fs) {
  if (!fs) return;
  File f = fs->open(RED_ALERT_WAV);
  if (!f) return;
  size_t n = f.size();
  if (n < 64 || n > 3000000) { f.close(); return; }
  wav = (uint8_t*)ps_malloc(n);
  if (!wav) { f.close(); return; }
  f.read(wav, n);
  f.close();
  wavSize = n;
}

// Reines Rot mit Helligkeit 0..1 (RGB565)
static uint16_t redLevel(float v) {
  if (v < 0) v = 0;
  if (v > 1) v = 1;
  int r = (int)(255.0f * v);
  return (uint16_t)((r & 0xF8) << 8);
}

// Das Alarm-Bild im Original-Look. Entwurfsgroesse 515 x 388, wird mit s skaliert.
// ox/oy = Position der linken oberen Ecke im Zielpuffer, t = Zeit in Sekunden.
static void drawPanel(lgfx::LGFXBase* g, int ox, int oy, float s, float t) {
  const float T  = 1.2f;    // Dauer eines Pulses (Flaechen + Schrift)
  const float Tc = 0.9f;    // Dauer des Lauflichts in den Streifen
  float pulse = 0.5f - 0.5f * cosf(2.0f * (float)PI * t / T);   // 0..1
  uint16_t mainCol = redLevel(0.40f + 0.60f * pulse);

  auto X = [&](float v) { return ox + (int)(v * s); };
  auto Y = [&](float v) { return oy + (int)(v * s); };

  g->fillRect(ox, oy, X(515) - ox, Y(388) - oy, TFT_BLACK);

  // Vier Keile (oben/unten, links/rechts)
  for (int fx = 0; fx < 2; fx++) {
    for (int fy = 0; fy < 2; fy++) {
      auto mx = [&](float v) { return fx ? 515.0f - v : v; };
      auto my = [&](float v) { return fy ? 388.0f - v : v; };
      g->fillTriangle(X(mx(75)),  Y(my(75)),
                      X(mx(165)), Y(my(12)),
                      X(mx(165)), Y(my(118)), mainCol);
    }
  }

  // Seitenbalken links und rechts (aussen abgerundet)
  g->fillRoundRect(X(33), Y(153), X(97) - X(33), Y(236) - Y(153), (int)(22 * s), mainCol);
  g->fillRect(X(75), Y(153), X(97) - X(75), Y(236) - Y(153), mainCol);
  g->fillRoundRect(X(419), Y(153), X(483) - X(419), Y(236) - Y(153), (int)(22 * s), mainCol);
  g->fillRect(X(419), Y(153), X(441) - X(419), Y(236) - Y(153), mainCol);

  // Dunkle Saeulen oben und unten mit rotem Schimmer
  for (int fy = 0; fy < 2; fy++) {
    for (int py = Y(12); py < Y(118); py++) {
      float v = (py - oy) / s;                 // Position in Entwurfseinheiten (oben)
      float d = (v - 62.0f) / 30.0f;
      float glow = expf(-d * d) * (0.25f + 0.75f * pulse) * 0.32f;
      int yy = fy ? (oy + (int)(388 * s) - (py - oy)) - 1 : py;
      g->drawFastHLine(X(168), yy, X(347) - X(168), redLevel(glow));
    }
  }

  // Drei Streifen je Saeule mit Lauflicht (laeuft zur Mitte hin)
  const float sy[3] = {40, 58, 69};
  const float sh[3] = {14, 9, 13};
  for (int i = 0; i < 3; i++) {
    float w = 0.5f + 0.5f * cosf(2.0f * (float)PI * (t / Tc - i / 3.0f));
    uint16_t c = redLevel(0.25f + 0.75f * w);
    g->fillRect(X(172), Y(sy[i]), X(343) - X(172), Y(sy[i] + sh[i]) - Y(sy[i]), c);
    float yb = 388.0f - (sy[i] + sh[i]);
    g->fillRect(X(172), Y(yb), X(343) - X(172), Y(yb + sh[i]) - Y(yb), c);
  }

  // Schrift
  g->setFont(&fonts::FreeSansBold24pt7b);
  g->setTextDatum(middle_center);
  g->setTextColor(mainCol);
  g->setTextSize(1);
  float w1 = (float)g->textWidth("ALERT");
  float w2 = (float)g->textWidth("CONDITION: RED");
  if (w1 > 0) { g->setTextSize((289.0f * s) / w1); g->drawString("ALERT", X(257.5f), Y(177)); }
  g->setTextSize(1);
  if (w2 > 0) { g->setTextSize((289.0f * s) / w2); g->drawString("CONDITION: RED", X(257.5f), Y(226)); }

  // Kleiner Hinweis ganz unten
  g->setFont(&fonts::FreeSansBold9pt7b);
  g->setTextSize(1);
  g->setTextColor(redLevel(0.55f));
  g->drawString(subtitle, X(257.5f), Y(382));
  g->setTextSize(1);
}

static void renderFrame() {
  auto& d = M5.Display;
  float s = fminf(d.width() / 515.0f, d.height() / 388.0f);
  int sw_ = (int)(515 * s), sh_ = (int)(388 * s);
  int ox = (d.width() - sw_) / 2, oy = (d.height() - sh_) / 2;
  float t = (millis() - startMs) / 1000.0f;
  if (spr) {
    drawPanel(spr, 0, 0, s, t);
    spr->pushSprite(ox, oy);
  } else {   // Notloesung ohne Puffer (kann flackern)
    d.startWrite();
    drawPanel(&d, ox, oy, s, t);
    d.endWrite();
  }
}

static void start() {
  if (active) return;
  if (onStart) onStart();
  active = true;
  startMs = millis();
  lastFrame = 0;   // sofort zeichnen
  sndPlaying = false; sndNextMs = 0;   // erster Ton sofort
  auto& d = M5.Display;
  d.setBrightness(255);
  d.fillScreen(TFT_BLACK);
  float s = fminf(d.width() / 515.0f, d.height() / 388.0f);
  spr = new M5Canvas(&M5.Display);
  spr->setPsram(true);
  spr->setColorDepth(16);
  if (!spr->createSprite((int)(515 * s), (int)(388 * s))) { delete spr; spr = nullptr; }
}

// reportToCloud = true: Schalter in Google Home wieder auf "aus" setzen
static void stop(bool reportToCloud) {
  if (!active) return;
  active = false;
  M5.Speaker.stop(2);
  M5.Speaker.stop(1);
  if (spr) { spr->deleteSprite(); delete spr; spr = nullptr; }
  if (onEnd) onEnd();
#if RED_ALERT_SINRIC
  if (reportToCloud && sinricStarted) sw().sendPowerStateEvent(false);
#else
  (void)reportToCloud;
#endif
}

static bool isActive() { return active; }

#if RED_ALERT_SINRIC
// "Hey Google, schalte Rote Alarmstufe ein/aus"
static bool onPowerState(const String&, bool& state) {
  if (state) start(); else stop(false);
  return true;
}
#endif

// Einmal in setup() aufrufen. fs darf nullptr sein (dann Notton statt WAV).
static void begin(fs::FS* fs, void (*endCb)() = nullptr, void (*startCb)() = nullptr) {
  onEnd = endCb;
  onStart = startCb;
  loadWav(fs);
}

// In loop() direkt nach M5.update() aufrufen.
// Rueckgabe true = der Alarm war aktiv: den Rest von loop() dann ueberspringen
// (auch im Moment des Beendens, damit der Tipp nichts darunter ausloest).
static bool loop() {
#if RED_ALERT_SINRIC
  // Nur starten, wenn echte Zugangsdaten eingetragen sind (nicht die Platzhalter "HIER-...")
  if (!sinricStarted && WiFi.status() == WL_CONNECTED &&
      strncmp(SINRIC_APP_KEY, "HIER", 4) != 0 && strncmp(SINRIC_APP_SECRET, "HIER", 4) != 0 &&
      strncmp(SINRIC_SWITCH_ID, "HIER", 4) != 0) {
    sw().onPowerState(onPowerState);
    SinricPro.begin(SINRIC_APP_KEY, SINRIC_APP_SECRET);
    sinricStarted = true;
  }
  if (sinricStarted) SinricPro.handle();
#endif
  if (!active) return false;

  if (M5.Touch.getDetail().wasPressed()) { stop(true); return true; }

  if (millis() - lastFrame >= 66) {   // ca. 15 Bilder pro Sekunde
    lastFrame = millis();
    renderFrame();
  }

  bool custom = false;
  if (soundCb) {
    custom = true;
    if ((int32_t)(millis() - sndNextMs) >= 0) {
      uint32_t dur = soundCb();
      if (dur > 0) { if (dur < 100) dur = 100; sndNextMs = millis() + dur + RED_ALERT_GAP_MS; }
      else custom = false;               // Auswahl nicht spielbar -> Standardton
    }
  }
  if (custom) {
    // eigener Ton laeuft bzw. wartet auf die Wiederholung
  } else if (wav) {
    bool pl = M5.Speaker.isPlaying(2);
    if (sndPlaying && !pl && millis() - sndStartMs > 150) {   // Ton ist zu Ende: Pause starten
      sndPlaying = false;
      sndNextMs = millis() + RED_ALERT_GAP_MS;
    }
    if (!sndPlaying && (int32_t)(millis() - sndNextMs) >= 0) {
      M5.Speaker.setChannelVolume(2, 255);
      M5.Speaker.playWav(wav, wavSize, 1, 2, false);
      sndPlaying = true; sndStartMs = millis();
    }
  } else if (!M5.Speaker.isPlaying(2)) {
    M5.Speaker.tone(((millis() / 500) & 1) ? 900 : 600, 400, 2);
  }
  return true;
}

}  // namespace RedAlert
