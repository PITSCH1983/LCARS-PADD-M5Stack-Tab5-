// ============================================================
//  Tuerklingel -> PADD  (Zusatzprojekt zum LCARS PADD, Version 1)
//  Idee und Projekt: Pitsch83 (entstanden mit Hilfe von Claude, Anthropic)
//  Copyright (C) 2026 Pitsch83 - Lizenz GPL-3.0, ohne Gewaehrleistung
//
//  Board: D1 mini (ESP8266) - in der Arduino IDE "LOLIN(WEMOS) D1 R2 & mini"
//  NUR fuer Gongs mit Batterien (hier 2 x AA). NIE an eine Klingel am Stromnetz!
//
//  Verdrahtung: GND -> Minus der Gong-Batterien
//               D5  -> 1 kOhm -> roter Draht am Lautsprecher
//               D5  -> 10..47 kOhm -> GND   (kleiner = weniger Stoerungen)
//
//  Unten eintragen: WLAN, IP-Adresse des PADD (steht im Reiter WLAN) und
//  PADD_KEY (derselbe Wert wie NOTIFY_KEY in LCARS_PADD_V1.ino).
//  Der Sketch zaehlt die Signalwechsel am Pin D5. Viele Wechsel = Klingelton.
// ============================================================
#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClient.h>
#include <WiFiClientSecure.h>

// ---- hier deine Daten eintragen ----
const char* WLAN_NAME     = "DEIN_WLAN";
const char* WLAN_PASSWORT = "DEIN_PASSWORT";
// ---- PADD ----
const char* PADD_IP  = "192.168.1.50";
const char* PADD_KEY = "bitte-aendern";
// ---- Handy (ntfy.sh): Themenname = dein Geheimwort, lang und zufaellig waehlen! ----
// In der ntfy-App dasselbe Thema abonnieren. Leer lassen = keine Handy-Meldung.
const char* NTFY_THEMA = "";
// ------------------------------------

const int  KLINGEL_PIN   = D5;
const unsigned long SPERRZEIT_MS = 20000;   // nach einer Meldung 20 s Pause; jede Aktivitaet verlaengert sie
const int  SCHWELLE      = 100;             // Signalwechsel pro 100 ms, ab hier gilt es als Klingeln
                                            // (zu empfindlich -> hoeher, wird nicht erkannt -> niedriger)
const int  FENSTER_NOETIG = 2;              // so viele starke 100-ms-Fenster ...
const unsigned long FENSTER_ZEIT_MS = 1500;  // ... innerhalb dieser Zeit sind noetig (filtert einzelne Stoerimpulse)

volatile uint32_t flanken = 0;
void ICACHE_RAM_ATTR flankeISR() { flanken++; }

unsigned long letzteMeldung = 0;

String urlEncode(const String& s) {
  String o;
  const char* hex = "0123456789ABCDEF";
  for (size_t i = 0; i < s.length(); i++) {
    uint8_t c = s[i];
    if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') o += (char)c;
    else { o += '%'; o += hex[c >> 4]; o += hex[c & 15]; }
  }
  return o;
}

void wlanVerbinden() {
  if (WiFi.status() == WL_CONNECTED) return;
  WiFi.mode(WIFI_STA);
  WiFi.begin(WLAN_NAME, WLAN_PASSWORT);
  Serial.print("WLAN ...");
  unsigned long t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 15000) { delay(250); Serial.print("."); }
  Serial.println(WiFi.status() == WL_CONNECTED ? " verbunden" : " FEHLER");
}

void meldungSenden(int staerke) {
  wlanVerbinden();
  if (WiFi.status() != WL_CONNECTED) return;
  String url = String("http://") + PADD_IP + "/notify?key=" + PADD_KEY +
               "&app=" + urlEncode("Tuerklingel") +
               "&title=" + urlEncode("Tuerklingel") +
               "&text=" + urlEncode(String("Es hat geklingelt (Signal ") + staerke + ")");
  WiFiClient client;
  HTTPClient http;
  http.setTimeout(4000);
  if (http.begin(client, url)) {
    int code = http.GET();
    Serial.printf("PADD antwortet: %d\n", code);
    http.end();
  }
}

void handyMeldung() {
  if (strlen(NTFY_THEMA) == 0 || WiFi.status() != WL_CONNECTED) return;
  WiFiClientSecure client;
  client.setInsecure();                      // Zertifikat wird nicht geprueft (reicht fuer diese Meldung)
  client.setBufferSizes(1024, 512);
  HTTPClient http;
  http.setTimeout(6000);
  String url = String("https://ntfy.sh/") + NTFY_THEMA;
  if (http.begin(client, url)) {
    http.addHeader("Title", "Tuerklingel");
    http.addHeader("Priority", "high");
    http.addHeader("Tags", "bell");
    int code = http.POST("Es hat geklingelt");
    Serial.printf("ntfy antwortet: %d\n", code);
    http.end();
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(KLINGEL_PIN, INPUT);              // Widerstand nach GND ist extern (10..47 kOhm)
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, HIGH);          // LED aus (beim D1 mini ist LOW = an)
  attachInterrupt(digitalPinToInterrupt(KLINGEL_PIN), flankeISR, CHANGE);
  wlanVerbinden();
  Serial.println("Bereit.");
}

void loop() {
  static unsigned long fensterStart = 0;
  if (millis() - fensterStart >= 100) {
    fensterStart = millis();
    noInterrupts(); uint32_t n = flanken; flanken = 0; interrupts();
    if (n > 0) Serial.printf("Signalwechsel in 100 ms: %u\n", (unsigned)n);   // zum Einstellen der Schwelle
    static int starke = 0;
    static unsigned long ersteStarke = 0;
    static uint32_t maxN = 0;
    bool gesperrt = (letzteMeldung != 0) && (millis() - letzteMeldung <= SPERRZEIT_MS);
    if (gesperrt) {                          // waehrend der Sperre: alles verwerfen, Nachklang verlaengert die Sperre
      starke = 0;
      if (n >= 20) letzteMeldung = millis();
    } else if (n >= SCHWELLE) {
      if (starke == 0 || millis() - ersteStarke > FENSTER_ZEIT_MS) { starke = 0; ersteStarke = millis(); maxN = 0; }
      starke++;
      if (n > maxN) maxN = n;
    }
    if (!gesperrt && starke >= FENSTER_NOETIG) {
      starke = 0;
      letzteMeldung = millis();
      Serial.println("Klingel!");
      digitalWrite(LED_BUILTIN, LOW);
      meldungSenden((int)maxN);              // zuerst ans PADD (schnell)
      handyMeldung();                        // dann aufs Handy
      letzteMeldung = millis();              // Sperre zaehlt ab dem Ende des Sendens
      digitalWrite(LED_BUILTIN, HIGH);
      noInterrupts(); flanken = 0; interrupts();
    }
  }
  delay(2);
}
