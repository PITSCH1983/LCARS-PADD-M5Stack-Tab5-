/*
 * LCARS PADD - Version 1
 * Firmware fuer den M5Stack Tab5 im Stil eines Star-Trek-PADD (privates Fan-Projekt)
 *
 * Idee und Projekt: Pitsch83   (entstanden mit Hilfe von Claude, Anthropic)
 * Copyright (C) 2026 Pitsch83
 * Lizenz: GNU General Public License, Version 3 (GPL-3.0) - siehe Datei LICENSE.
 * Ohne jede Gewaehrleistung.
 *
 * Sprachen: Deutsch / English / 日本語  (SYSTEM -> Sprache)
 *
 * Vor dem Hochladen: die Datei LIESMICH.txt lesen und unten die Passwoerter aendern.
 *
 * Benoetigt: M5Stack Board-Paket (getestet mit 3.3.10), M5Unified,
 *            ESP8266Audio, ArduinoJson 7.x
 *            (SinricPro nur, wenn ENABLE_SINRIC auf 1 steht)
 */

#define ENABLE_WIFI  1
#define ENABLE_JA_FONT 1   // japanische Schrift (efont) - bei Kompilierfehlern auf 0 setzen
#define ENABLE_SINRIC 0   // Google-Home-Anbindung des Roten Alarms (Bibliothek SinricPro noetig); 0 = nur lokaler Alarm
#define FW_VERSION "LCARS_PADD_V1.1"
#define ENABLE_OTA 0                  // Update ueber WLAN: erst auf 1 setzen, wenn unten ein Passwort eingetragen ist
#define OTA_HOSTNAME "tab5-padd"
#define OTA_PASSWORD ""               // eigenes Passwort eintragen (nur noetig mit ENABLE_OTA 1)
#define NOTIFY_KEY   "bitte-aendern"  // Schluessel fuer Meldungen vom Handy (Parameter key=...)
#define WEB_PASSWORD "bitte-aendern"  // Passwort der Radio-Webseite (Benutzername: padd)
#define ENABLE_SDMMC 1   // SD-Karte zusätzlich im SDMMC-Modus versuchen (0 = aus)
#define WIFI_SSID   "DEIN_WLAN"
#define WIFI_PASS   "DEIN_PASSWORT"

// Standort für die Wetteranzeige (Standard: Zürich)
#define WX_LAT   "47.3769"
#define WX_LON   "8.5417"
#define WX_NAME  "ZUERICH"
#define WX_TZ    "CET-1CEST,M3.5.0,M10.5.0/3"   // Mitteleuropäische Zeit

#include <M5Unified.h>

#include <SD.h>
#include <SPI.h>
#include <vector>
#include <string>
#include <math.h>
#include <AudioFileSourceFS.h>
#include <FS.h>
#include <Preferences.h>
#include <algorithm>
#include <deque>
#include <stdarg.h>
#if ENABLE_WIFI && ENABLE_SINRIC
  #define RED_ALERT_SINRIC 1
#else
  #define RED_ALERT_SINRIC 0
#endif
#include "RedAlert.h"
#if ENABLE_SDMMC
  #include <SD_MMC.h>
#endif
#include <AudioGeneratorMP3.h>
#include <AudioOutput.h>
#include <esp_heap_caps.h>
#include <esp_system.h>
#if ENABLE_WIFI
#include <esp_sntp.h>
#if ENABLE_OTA
#include <ArduinoOTA.h>
#endif
  #include <WiFi.h>
  #include <WiFiClientSecure.h>
  #include <HTTPClient.h>
  #include <WebServer.h>
  #include <AudioFileSourceICYStream.h>
  #include <AudioFileSourceBuffer.h>
  #include <ArduinoJson.h>
#endif

// ---------- SD-Karte (Tab5, SPI-Modus) ----------
#define SD_SPI_SCK_PIN  43
#define SD_SPI_MISO_PIN 39
#define SD_SPI_MOSI_PIN 44
#define SD_SPI_CS_PIN   42

// ---------- LCARS Farben ----------
#define RGB(r,g,b) M5.Display.color565(r,g,b)
uint16_t C_BG, C_ORANGE, C_PEACH, C_PURPLE, C_BLUE, C_RED, C_TEXT, C_DIM;
uint16_t C_WHITE = 0xFFFF;         // Beschriftung auf farbigen Flächen (nachts abgedunkelt)

// ---------- Nachtmodus ----------
uint8_t nightMode   = 0;           // 0 aus, 1 an, 2 nach Zeitplan
int     nightFrom   = 22 * 60;     // Beginn in Minuten ab Mitternacht
int     nightTo     = 6 * 60 + 30; // Ende
int     nightBright = 60;          // Helligkeit im Nachtmodus
bool    nightActive = false;       // gerade aktiv?

// ---------- Layout ----------
int W, H;
const int SIDE_W = 250;
const int CONT_X = 280;
const int CONT_Y = 130;
int CW, CH;                       // Größe des Inhaltsbereichs (Sprite)
M5Canvas cv(&M5.Display);         // Sprite für flackerfreie Live-Anzeigen

enum Page { PAGE_HOME, PAGE_MEDIA, PAGE_WEATHER, PAGE_TRICORDER, PAGE_POWER, PAGE_AUDIO, PAGE_WIFI, PAGE_SYSTEM, PAGE_PC, PAGE_TERMINAL, PAGE_FILES, PAGE_FILEVIEW,
            PAGE_KEYBOARD, PAGE_LOCATION, PAGE_CLOCK, PAGE_CLOCKFULL, PAGE_ALARM, PAGE_RADIO, PAGE_TOOLS, PAGE_NOTIFY, PAGE_SONAR, PAGE_SOUNDS,
            PAGE_NETCHK, PAGE_REMIND, PAGE_REMEDIT, PAGE_BAMBU, PAGE_NIGHT };
void redraw();
void switchPage(Page p);
void readPcSerial();
void termExec(String cmd);
void fmDoMkdir(String n);
void fmDoRename(String n);
bool slotTonePlay(int s);
void applyAlertTone();
void saveUiPrefs();
void drawRemind();
bool extrasButton(int id);

// ---------- Sprache (DE / EN / JA) ----------
enum Lang { LANG_DE, LANG_EN, LANG_JA };
int lang = LANG_DE;
static const char* LANG_NAMES[3] = {"DEUTSCH", "ENGLISH", "日本語"};
static const char* LANG_CODES[3] = {"de", "en", "ja"};

// ---- VLW-Schrift (Uhr): Typ steht oben, weil Arduino die Funktionsprototypen vor die erste Funktion setzt ----
// Radiosender-Platz (Internet-Radio, 20 Favoriten)
struct RadioSt { char name[28]; char url[168]; };
const int RADIO_N = 20;

// Meldung vom Smartphone
struct NotifSt { char app[24]; char title[48]; char text[160]; char tm[8]; };
const int NOTIF_N = 8;

// Gespeichertes WLAN (bis zu 5)
struct WifiCred { char ssid[40]; char pass[72]; };
const int WIFI_MAXN = 5;

// Gemerkte, vergroesserte Ziffer der Vollbild-Uhr (muss vor der ersten Funktion stehen)
struct ClkG { M5Canvas* s = nullptr; bool ready = false; int left = 0, up = 0; float adv = 0; };

struct Vlw {
  const uint8_t* data = nullptr;
  int n = 0, size = 0, asc = 0, desc = 0;
  uint32_t* off = nullptr;     // Beginn der Bitmap jedes Zeichens
};

bool hasNonAscii(const char* s) {
  for (; s && *s; s++) if ((uint8_t)*s >= 0x80) return true;
  return false;
}

void uiFont(lgfx::LGFXBase& g, int size, bool bold = false, bool forceJa = false) {
#if ENABLE_JA_FONT
  if (lang == LANG_JA || forceJa) {
    if (size <= 12) g.setFont(&fonts::efontJA_16);
    else            g.setFont(&fonts::efontJA_24);
    return;
  }
#endif
  if (size <= 12)      { if (bold) g.setFont(&fonts::FreeSansBold12pt7b); else g.setFont(&fonts::FreeSans12pt7b); }
  else if (size <= 18) { if (bold) g.setFont(&fonts::FreeSansBold18pt7b); else g.setFont(&fonts::FreeSans18pt7b); }
  else                 { if (bold) g.setFont(&fonts::FreeSansBold24pt7b); else g.setFont(&fonts::FreeSans24pt7b); }
}

struct Tr { const char* de; const char* en; const char* ja; };
static const Tr TR_TAB[] = {
  {"HOME", "HOME", "ホーム"},
  {"MEDIA", "MEDIA", "メディア"},
  {"WETTER", "WEATHER", "天気"},
  {"TRICORDER", "TRICORDER", "トライコーダー"},
  {"ENERGIE", "POWER", "電力"},
  {"AUDIO", "AUDIO", "音響"},
  {"WLAN", "WIFI", "Wi-Fi"},
  {"TERMINAL", "TERMINAL", "ターミナル"},
  {"SYSTEM", "SYSTEM", "システム"},
  {"ALLE SYSTEME NORMAL", "ALL SYSTEMS NORMAL", "全システム正常"},
  {"MEDIA PLAYER", "MEDIA PLAYER", "メディアプレーヤー"},
  {"WETTERSTATION", "WEATHER STATION", "気象ステーション"},
  {"ENERGIE-SYSTEME", "POWER SYSTEMS", "動力システム"},
  {"AKUSTIK-SENSOREN", "ACOUSTIC SENSORS", "音響センサー"},
  {"WLAN-SENSOREN", "WIFI SENSORS", "Wi-Fiセンサー"},
  {"SYSTEMSTEUERUNG", "SYSTEM CONTROL", "システム制御"},
  {"PC-SYSTEMSTATUS", "PC SYSTEM STATUS", "PCシステム状態"},
  {"ORT SUCHEN", "FIND LOCATION", "場所を検索"},
  {"ORT SUCHEN (z.B. Bern)", "FIND LOCATION (e.g. Bern)", "場所を検索 (例: Bern)"},
  {"SD-KARTE NICHT ERKANNT", "SD CARD NOT DETECTED", "SDカード未検出"},
  {"SD NEU LADEN", "RELOAD SD", "SD再読込"},
  {"SD OK - KEINE MP3 GEFUNDEN", "SD OK - NO MP3 FOUND", "SD正常 - MP3なし"},
  {"WIEDERGABE: ", "NOW PLAYING: ", "再生中: "},
  {"BEREIT", "READY", "待機中"},
  {"PLAY/STOP", "PLAY/STOP", "再生/停止"},
  {"Kein Titel aktiv - PLAY startet die Musik", "No track active - PLAY starts music", "曲なし - PLAYで再生"},
  {"Mikrofon aktiv - Lautsprecher aus", "Microphone active - speaker off", "マイク作動中 - スピーカー停止"},
  {"MIKROFON NICHT VERFUEGBAR", "MICROPHONE UNAVAILABLE", "マイク使用不可"},
  {"MIKRO", "MIC", "マイク"},
  {"MUSIK", "MUSIC", "音楽"},
  {"LAGESENSOR NICHT VERFUEGBAR", "MOTION SENSOR UNAVAILABLE", "モーションセンサー使用不可"},
  {"NICKEN  %+.1f GRAD", "PITCH  %+.1f DEG", "ピッチ  %+.1f 度"},
  {"ROLLEN  %+.1f GRAD", "ROLL  %+.1f DEG", "ロール  %+.1f 度"},
  {"GESAMT  %.2f g", "TOTAL  %.2f g", "合計  %.2f g"},
  {"LADUNG    %d %%", "CHARGE    %d %%", "充電量    %d %%"},
  {"SPANNUNG  %.2f V", "VOLTAGE  %.2f V", "電圧  %.2f V"},
  {"STROM     %d mA", "CURRENT  %d mA", "電流  %d mA"},
  {"LEISTUNG  %.1f W", "POWER    %.1f W", "電力  %.1f W"},
  {"STATUS: LADEN", "STATUS: CHARGING", "状態: 充電中"},
  {"STATUS: BATTERIEBETRIEB", "STATUS: ON BATTERY", "状態: バッテリー駆動"},
  {"SPANNUNGSVERLAUF (2 min)", "VOLTAGE HISTORY (2 min)", "電圧履歴 (2分)"},
  {"ORT", "PLACE", "場所"},
  {"UPDATE", "UPDATE", "更新"},
  {"WLAN IM SKETCH DEAKTIVIERT", "WIFI DISABLED IN SKETCH", "スケッチでWi-Fi無効"},
  {"ENABLE_WIFI auf 1 setzen.", "Set ENABLE_WIFI to 1.", "ENABLE_WIFIを1にしてください"},
  {"GEFUEHLT", "FEELS LIKE", "体感"},
  {"FEUCHTE", "HUMIDITY", "湿度"},
  {"WIND", "WIND", "風"},
  {"DRUCK", "PRESSURE", "気圧"},
  {"STAND", "UPDATED", "更新時刻"},
  {"KLAR", "CLEAR", "快晴"},
  {"UEBERWIEGEND KLAR", "MOSTLY CLEAR", "おおむね晴れ"},
  {"TEILS BEWOELKT", "PARTLY CLOUDY", "晴れ時々曇り"},
  {"BEDECKT", "OVERCAST", "曇り"},
  {"NEBEL", "FOG", "霧"},
  {"NIESELREGEN", "DRIZZLE", "霧雨"},
  {"GEFRIERENDER REGEN", "FREEZING RAIN", "着氷性の雨"},
  {"REGEN", "RAIN", "雨"},
  {"SCHNEEKOERNER", "SNOW GRAINS", "雪あられ"},
  {"SCHNEEFALL", "SNOW", "雪"},
  {"REGENSCHAUER", "RAIN SHOWERS", "にわか雨"},
  {"SCHNEESCHAUER", "SNOW SHOWERS", "にわか雪"},
  {"GEWITTER", "THUNDERSTORM", "雷雨"},
  {"UNBEKANNT", "UNKNOWN", "不明"},
  {"KEIN WLAN: UNTER WLAN NETZ WAEHLEN", "NO WIFI: CHOOSE A NETWORK UNDER WLAN", "Wi-Fi未設定: WLAN画面で選択"},
  {"VERBINDE MIT WLAN ...", "CONNECTING TO WIFI ...", "Wi-Fi接続中 ..."},
  {"WLAN-VERBINDUNG FEHLGESCHLAGEN", "WIFI CONNECTION FAILED", "Wi-Fi接続失敗"},
  {"LADE WETTERDATEN ...", "LOADING WEATHER DATA ...", "天気データ取得中 ..."},
  {"AKTUALISIERE ...", "UPDATING ...", "更新中 ..."},
  {"VERBINDE ...", "CONNECTING ...", "接続中 ..."},
  {"WARTE AUF WLAN ...", "WAITING FOR WIFI ...", "Wi-Fi待機中 ..."},
  {"HTTP-START FEHLGESCHLAGEN", "HTTP START FAILED", "HTTP開始失敗"},
  {"DATENFORMAT-FEHLER", "DATA FORMAT ERROR", "データ形式エラー"},
  {"KEINE TREFFER", "NO RESULTS", "結果なし"},
  {"HTTP-FEHLER %d", "HTTP ERROR %d", "HTTPエラー %d"},
  {"SCAN", "SCAN", "スキャン"},
  {"VERBUNDEN: %s", "CONNECTED: %s", "接続済み: %s"},
  {"NICHT VERBUNDEN", "NOT CONNECTED", "未接続"},
  {"WLAN DEAKTIVIERT (ENABLE_WIFI)", "WIFI DISABLED (ENABLE_WIFI)", "Wi-Fi無効 (ENABLE_WIFI)"},
  {"SCAN antippen, dann ein Netz auswaehlen.", "Tap SCAN, then choose a network.", "スキャンをタップしてネットワークを選択"},
  {"KEINE NETZWERKE GEFUNDEN", "NO NETWORKS FOUND", "ネットワークなし"},
  {"WLAN-MODUL DEAKTIVIERT", "WIFI MODULE DISABLED", "Wi-Fiモジュール無効"},
  {"SCANNE ...", "SCANNING ...", "スキャン中 ..."},
  {"(versteckt)", "(hidden)", "(非公開)"},
  {"ABBR", "CANCEL", "取消"},
  {"LEERTASTE", "SPACE", "スペース"},
  {"VERBERG", "HIDE", "隠す"},
  {"ZEIGEN", "SHOW", "表示"},
  {"PASSWORT: ", "PASSWORD: ", "パスワード: "},
  {"SUCHE ...", "SEARCHING ...", "検索中 ..."},
  {"NEUE SUCHE", "NEW SEARCH", "再検索"},
  {"ZURUECK", "BACK", "戻る"},
  {"Batterie ........ %d %%", "Battery ......... %d %%", "バッテリー ...... %d %%"},
  {"Datenspeicher ... %s", "Data storage .... %s", "データ保存 ...... %s"},
  {"Audiotitel ...... %d", "Audio tracks .... %d", "曲数 ........... %d"},
  {"Lagesensor ...... %s", "Motion sensor ... %s", "モーションセンサー %s"},
  {"Subraum-Kommunikation ... STANDBY", "Subspace comm ... STANDBY", "サブスペース通信 ... 待機"},
  {"ONLINE", "ONLINE", "オンライン"},
  {"OFFLINE", "OFFLINE", "オフライン"},
  {"Display", "Display", "ディスプレイ"},
  {"Musik", "Music", "音楽"},
  {"Systemton", "System sound", "システム音"},
  {"Farbschema", "Color theme", "カラーテーマ"},
  {"LCARS KLASSISCH", "LCARS CLASSIC", "LCARSクラシック"},
  {"BLAU", "BLUE", "ブルー"},
  {"ROTALARM", "RED ALERT", "レッドアラート"},
  {"Systemklang", "Sound profile", "サウンド"},
  {"SANFT", "SOFT", "ソフト"},
  {"RETRO / ALARM", "RETRO / ALARM", "レトロ/警報"},
  {"TOENE AN", "SOUND ON", "音 ON"},
  {"TOENE AUS", "SOUND OFF", "音 OFF"},
  {"USB-Verbindung: 115200 Baud", "USB link: 115200 baud", "USB接続: 115200 baud"},
  {"Sprache", "Language", "言語"},
  {"Tippen zum Eingeben", "Tap to type", "タップして入力"},
  {"WINDOWS-PC VERBUNDEN", "WINDOWS PC CONNECTED", "Windows PC接続中"},
  {"WARTE AUF WINDOWS-PC ...", "WAITING FOR WINDOWS PC ...", "Windows PC待機中 ..."},
  {"CPU-Auslastung:       %.1f %%", "CPU load:             %.1f %%", "CPU使用率:          %.1f %%"},
  {"RAM-Auslastung:       %.1f %%", "RAM load:             %.1f %%", "RAM使用率:          %.1f %%"},
  {"Arbeitsspeicher:      %lu / %lu MB", "Memory:              %lu / %lu MB", "メモリ:              %lu / %lu MB"},
  {"Arbeitsspeicher:      keine Daten", "Memory:              no data", "メモリ:              データなし"},
  {"CPU-Temperatur:       %.1f C", "CPU temp:            %.1f C", "CPU温度:            %.1f C"},
  {"CPU-Temperatur:       nicht verfuegbar", "CPU temp:            unavailable", "CPU温度:            取得不可"},
  {"GPU-Auslastung:       %.1f %%", "GPU load:             %.1f %%", "GPU使用率:          %.1f %%"},
  {"GPU-Auslastung:       nicht verfuegbar", "GPU load:             unavailable", "GPU使用率:          取得不可"},
  {"GPU-Temperatur:       %.1f C", "GPU temp:            %.1f C", "GPU温度:            %.1f C"},
  {"GPU-Temperatur:       nicht verfuegbar", "GPU temp:            unavailable", "GPU温度:            取得不可"},
  {"Laufzeit:             %lu Sekunden", "Uptime:              %lu seconds", "稼働時間:          %lu 秒"},
  {"1. USB-Kabel mit dem Windows-PC verbinden.", "1. Connect the USB cable to the Windows PC.", "1. USBケーブルでWindows PCに接続"},
  {"2. PADD_Windows11_Link.py starten.", "2. Start PADD_Windows11_Link.py.", "2. PADD_Windows11_Link.py を起動"},
  {"3. Den passenden COM-Port auswaehlen.", "3. Select the matching COM port.", "3. 正しいCOMポートを選択"},
  {"Serielle Verbindung: 115200 Baud / JSON", "Serial link: 115200 baud / JSON", "シリアル接続: 115200 baud / JSON"},
  {"DATEIEN", "FILES", "ファイル"},
  {"OEFFNEN", "OPEN", "開く"},
  {"LOESCHEN", "DELETE", "削除"},
  {"UMBENENNEN", "RENAME", "名前変更"},
  {"NEUER ORDNER", "NEW FOLDER", "新規フォルダ"},
  {"WIRKLICH LOESCHEN", "CONFIRM DELETE", "削除する"},
  {"ABBRECHEN", "CANCEL", "キャンセル"},
  {"%d Eintraege", "%d items", "%d 項目"},
  {"(leer)", "(empty)", "(空)"},
  {"Bild drehen", "Rotate screen", "画面の向き"},
  {"BILD NORMAL", "NORMAL", "通常"},
  {"BILD 180 GRAD", "180 DEG", "180度"},
  {"GELOESCHT", "DELETED", "削除しました"},
  {"FEHLER BEIM LOESCHEN", "DELETE FAILED", "削除に失敗"},
  {"ORDNER IST NICHT LEER", "FOLDER NOT EMPTY", "フォルダが空ではありません"},
  {"UMBENANNT", "RENAMED", "名前を変更しました"},
  {"FEHLER BEIM UMBENENNEN", "RENAME FAILED", "名前変更に失敗"},
  {"ORDNER ANGELEGT", "FOLDER CREATED", "フォルダを作成しました"},
  {"FEHLER BEIM ANLEGEN", "CREATE FAILED", "作成に失敗"},
  {"SPIELE AB", "PLAYING", "再生中"},
  {"DATEITYP NICHT UNTERSTUETZT", "FILE TYPE NOT SUPPORTED", "非対応のファイル形式"},
  {"FEHLER BEIM OEFFNEN", "OPEN FAILED", "開けません"},
  {"UHR", "CLOCK", "時計"},
  {"ZEITSYNCHRONISATION", "TEMPORAL SYNCHRONIZATION", "時間同期"},
  {"STERNZEIT", "STARDATE", "宇宙暦"},
  {"ROTER ALARM", "RED ALERT", "レッドアラート"},
  {"VOLLBILD", "FULLSCREEN", "全画面"},
  {"SCHONER AUS", "SAVER OFF", "画面保護 オフ"},
  {"SCHONER 1 MIN", "SAVER 1 MIN", "画面保護 1分"},
  {"SCHONER 5 MIN", "SAVER 5 MIN", "画面保護 5分"},
  {"SCHONER 15 MIN", "SAVER 15 MIN", "画面保護 15分"},
  {"START:", "START:", "起動:"},
  {"WECKER", "ALARM", "アラーム"},
  {"TIMER", "TIMER", "タイマー"},
  {"WECKER/TIMER", "ALARM/TIMER", "アラーム/タイマー"},
  {"AUS", "OFF", "オフ"},
  {"TAEGLICH", "DAILY", "毎日"},
  {"WERKTAGS", "WEEKDAYS", "平日"},
  {"START", "START", "開始"},
  {"PAUSE", "PAUSE", "一時停止"},
  {"RESET", "RESET", "リセット"},
  {"STOPP", "STOP", "停止"},
  {"TIMER ABGELAUFEN", "TIMER DONE", "タイマー終了"},
  {"ZEIT STELLEN", "SET TIME", "時刻合わせ"},
  {"ABGLEICH LAEUFT...", "SYNCING...", "同期中..."},
  {"ZEIT GESTELLT", "TIME SET", "時刻を設定しました"},
  {"ABGLEICH FEHLGESCHLAGEN", "SYNC FAILED", "同期に失敗しました"},
  {"ALLE", "ALL", "全部"},
  {"LINKS", "LEFT", "左"},
  {"MITTE", "CENTER", "中央"},
  {"RECHTS", "RIGHT", "右"},
  {"ANZEIGE UND KLANG", "DISPLAY AND SOUND", "表示と音"},
  {"SYSTEM", "SYSTEM", "システム"},
  {"INFO UND PC", "INFO AND PC", "情報とPC"},
  {"Aufwecken", "Wake up", "起動"},
  {"BEWEGUNG AN", "MOTION ON", "動きで起動"},
  {"BEWEGUNG AUS", "MOTION OFF", "動き無効"},
  {"BILD AUTO", "IMAGE AUTO", "自動回転"},
  {"INTERNET-RADIO", "INTERNET RADIO", "インターネットラジオ"},
  {"BEARBEITEN", "EDIT", "編集"},
  {"FERTIG", "DONE", "完了"},
  {"MUSIK", "MUSIC", "音楽"},
  {"GESPEICHERT", "SAVED", "保存済み"},
  {"SCAN-ERGEBNIS", "SCAN RESULT", "スキャン結果"},
  {"LOESCHEN", "DELETE", "削除"},
  {"KEINE GESPEICHERTEN NETZE", "NO SAVED NETWORKS", "保存済みネットワークなし"},
  {"WERKZEUGE", "TOOLS", "ツール"},
  {"MELDUNGEN", "MESSAGES", "通知"},
  {"MELDUNG", "MESSAGE", "通知"},
  {"ALLE LOESCHEN", "DELETE ALL", "すべて削除"},
  {"KEINE MELDUNGEN", "NO MESSAGES", "通知なし"},
  {"MELDUNGEN VOM HANDY", "MESSAGES FROM PHONE", "スマホの通知"},
  {"ZURUECK", "BACK", "戻る"},
  {"Lautsprecher", "Speakers", "スピーカー"},
  {"INTERN AN", "INTERNAL ON", "内蔵オン"},
  {"INTERN AUS", "INTERNAL OFF", "内蔵オフ"},
  {"INTERN AUTO", "INTERNAL AUTO", "内蔵自動"},
  {"KOPFHOERER: JA", "HEADPHONES: YES", "ヘッドホン: あり"},
  {"KOPFHOERER: NEIN", "HEADPHONES: NO", "ヘッドホン: なし"},
  {"DATEIEN AUF DER SD-KARTE", "FILES ON THE SD CARD", "SDカードのファイル"},
  {"BEFEHLSZEILE UND SYSTEMINFOS", "COMMAND LINE AND SYSTEM INFO", "コマンドラインとシステム情報"},
  {"SONAR", "SONAR", "ソナー"},
  {"WLAN-SONAR", "WIFI SONAR", "Wi-Fiソナー"},
  {"NETZE", "NETWORKS", "ネットワーク"},
  {"KEINE NETZE", "NO NETWORKS", "ネットワークなし"},
  {"ANT INTERN", "ANT INTERNAL", "内蔵ANT"},
  {"ANT EXTERN", "ANT EXTERNAL", "外部ANT"},
  {"ANT: INTERN", "ANT: INTERNAL", "ANT: 内蔵"},
  {"ANT: EXTERN", "ANT: EXTERNAL", "ANT: 外部"},
  {"PING AN", "PING ON", "PING オン"},
  {"PING AUS", "PING OFF", "PING オフ"},
  {"Antenne", "Antenna", "アンテナ"},
  {"WLAN INTERN", "WIFI INTERNAL", "Wi-Fi 内蔵アンテナ"},
  {"WLAN EXTERN (MMCX)", "WIFI EXTERNAL (MMCX)", "Wi-Fi 外部 (MMCX)"},
  {"NUR MIT ANTENNE AM ANSCHLUSS!", "ONLY WITH ANTENNA ATTACHED!", "アンテナ接続時のみ!"},
  {"TON: ALARM", "SOUND: ALARM", "音: アラーム"},
  {"TON: RADIO", "SOUND: RADIO", "音: ラジオ"},
  {"RADIO-WECKER STOPP", "STOP RADIO ALARM", "ラジオアラーム停止"},
  {"SENDER", "STATION", "局"},
  {"Toene", "Tones", "音"},
  {"TOENE WAEHLEN", "CHOOSE TONES", "音を選ぶ"},
  {"TOENE", "TONES", "音"},
  {"TUERKLINGEL", "DOORBELL", "ドアベル"},
  {"STANDARD", "DEFAULT", "標準"},
  {"VORHOEREN", "PREVIEW", "試聴"},
  {"UEBERNEHMEN", "APPLY", "決定"},
  {"TASTENTON", "KEY TONE", "キー音"},
  {"REITERWECHSEL", "TAB CHANGE", "ページ切替"},
  {"STARTTON", "STARTUP", "起動音"},
  {"NETZWERK", "NETWORK", "ネットワーク"},
  {"NETZWERK-CHECK", "NETWORK CHECK", "ネットワーク確認"},
  {"NEU PRUEFEN", "RECHECK", "再確認"},
  {"PRUEFE ...", "CHECKING ...", "確認中..."},
  {"ZIEL", "TARGET", "ターゲット"},
  {"ERINNERUNGEN", "REMINDERS", "リマインダー"},
  {"ERINNERUNG", "REMINDER", "リマインダー"},
  {"AKTUALISIEREN", "REFRESH", "更新"},
  {"STATION", "STATION", "駅"},
  {"STAND", "UPDATED", "更新時刻"},
  {"LADE ...", "LOADING ...", "読込中..."},
  {"WLAN-CHECK", "CHECK WIFI", "WiFi確認"},
  {"TERMINE UND AUFGABEN", "APPOINTMENTS, TASKS", "予定とタスク"},
  {"EINSCHLAFEN", "SLEEP TIMER", "スリープタイマー"},
  {"MUSIK AUS IN", "MUSIC OFF IN", "停止まで"},
  {"MINUTEN, DANN MUSIK AUS", "MINUTES, THEN MUSIC OFF", "分後に音楽停止"},
  {"EINMAL", "ONCE", "1回"},
  {"TAEGLICH", "DAILY", "毎日"},
  {"WERKTAGS", "WEEKDAYS", "平日"},
  {"TEXT EINGEBEN", "ENTER TEXT", "テキスト入力"},
  {"AKTIV", "ACTIVE", "有効"},
  {"-- LEER --", "-- EMPTY --", "-- 空 --"},
  {"FERTIG UM", "DONE AT", "完了時刻"},
  {"MORGEN", "TOMORROW", "明日"},
  {"PAUSIERT (MUSIK)", "PAUSED (MUSIC)", "一時停止(音楽)"},
  {"3D-DRUCKER", "3D PRINTER", "3Dプリンター"},
  {"DRUCKER", "PRINTER", "プリンター"},
  {"BAMBU A1", "BAMBU A1", "BAMBU A1"},
  {"SD-KARTE", "SD CARD", "SDカード"},
  {"BEFEHLE", "COMMANDS", "コマンド"},
  {"VOM HANDY", "FROM PHONE", "スマホから"},
  {"TERMINE", "APPOINTMENTS", "予定"},
  {"VORBEREITUNG", "PREPARING", "準備中"},
  {"DRUCKT", "PRINTING", "印刷中"},
  {"FEHLER", "ERROR", "エラー"},
  {"RESTZEIT", "TIME LEFT", "残り時間"},
  {"SCHICHT", "LAYER", "レイヤー"},
  {"DUESE", "NOZZLE", "ノズル"},
  {"BETT", "BED", "ベッド"},
  {"NICHT EINGERICHTET", "NOT SET UP", "未設定"},
  {"WLAN DEAKTIVIERT", "WIFI DISABLED", "WiFi無効"},
  {"KEINE VERBINDUNG", "NO CONNECTION", "接続なし"},
  {"VERBINDE ...", "CONNECTING ...", "接続中..."},
  {"KEINE DATEN", "NO DATA", "データなし"},
  {"SERIENNUMMER UND ZUGANGSCODE EINTRAGEN", "ENTER SERIAL NUMBER AND ACCESS CODE", "シリアル番号とアクセスコードを入力"},
  {"DRUCKERFEHLER", "PRINTER ERROR", "プリンターエラー"},
  {"LETZTE MELDUNG VOR", "LAST MESSAGE", "最終受信"},
  {"IP-ADRESSE", "IP ADDRESS", "IPアドレス"},
  {"SERIENNUMMER", "SERIAL NUMBER", "シリアル番号"},
  {"ZUGANGSCODE", "ACCESS CODE", "アクセスコード"},
  {"DRUCKER: IP-ADRESSE", "PRINTER: IP ADDRESS", "プリンター: IPアドレス"},
  {"DRUCKER: SERIENNUMMER", "PRINTER: SERIAL NUMBER", "プリンター: シリアル番号"},
  {"DRUCKER: ZUGANGSCODE", "PRINTER: ACCESS CODE", "プリンター: アクセスコード"},
};

const char* tr(const char* de) {
  if (lang == LANG_DE) return de;
  for (const Tr& e : TR_TAB) if (strcmp(e.de, de) == 0) return (lang == LANG_EN) ? e.en : e.ja;
  return de;
}



Page page = PAGE_HOME;

struct Btn { int x, y, w, h; const char* label; uint16_t color; int id; };
std::vector<Btn> buttons;

const int ID_AP0  = 700;    // 700..707  WLAN-Liste
const int ID_FMROW0 = 740;  // 740..746  Dateimanager-Zeilen
const int ID_GEO0 = 720;    // 720..724  Ortssuche-Treffer
const int KB_BACK = 900, KB_SHIFT = 901, KB_SYM = 902, KB_EYE = 903, KB_OK = 904, KB_CANCEL = 905;
const int KB_CHAR0 = 1000;  // 1000 + ASCII-Code
enum { KB_MODE_WIFI, KB_MODE_GEO, KB_MODE_TERM, KB_MODE_FMNEW, KB_MODE_FMREN, KB_MODE_RNAME, KB_MODE_RURL, KB_MODE_NETT, KB_MODE_REMTXT, KB_MODE_BBIP, KB_MODE_BBSN, KB_MODE_BBCODE, KB_MODE_BBNAME };

enum {
  ID_HOME = 1, ID_MEDIA, ID_WX, ID_TRI, ID_POWER, ID_AUDIO, ID_WIFI, ID_FILES, ID_TERM, ID_CLOCK, ID_RADIONAV, ID_TOOLS, ID_SYSTEM,
  ID_PREV, ID_PLAY, ID_NEXT, ID_VOLDN, ID_VOLUP,
  ID_LISTUP, ID_LISTDN, ID_BRIDN, ID_BRIUP, ID_WIFISCAN, ID_WXREFRESH, ID_SOUND,
  ID_SDRETRY, ID_WXLOC, ID_AMODE, ID_LOCNEW, ID_LOCBACK,
  ID_MUSICDN, ID_MUSICUP, ID_SYSVOL_DN, ID_SYSVOL_UP, ID_THEME_PREV, ID_THEME_NEXT,
  ID_PCSTATUS, ID_PCBACK, ID_SND_PREV, ID_SND_NEXT,
  ID_LANG_PREV, ID_LANG_NEXT, ID_TERMIN, ID_TERMUP, ID_TERMDN, ID_TERMCLR,
  ID_FMUP, ID_FMDN, ID_FMPARENT, ID_FMOPEN, ID_FMDEL, ID_FMREN, ID_FMNEW, ID_FMYES, ID_FMNO,
  ID_FVBACK, ID_FVUP, ID_FVDN, ID_ROT, ID_REDALERT, ID_CLOCKFULL, ID_CLOCKEXIT, ID_TIMESYNC,
  ID_ALARMPAGE, ID_AL_HP, ID_AL_HM, ID_AL_M5P, ID_AL_M5M, ID_AL_M1P, ID_AL_M1M, ID_AL_MODE,
  ID_TM_1, ID_TM_5, ID_TM_10, ID_TM_START, ID_TM_RESET, ID_SAVER, ID_MOTION, ID_RADIOPAGE, ID_RSTOP, ID_REDIT, ID_SPK, ID_SPKINV, ID_NOTIF, ID_NTCLEAR,
  ID_AL_SND, ID_AL_SELM, ID_AL_SELP, ID_SONAR, ID_SONARRUN, ID_SONARPING, ID_ANT,
  ID_SNDPAGE, ID_TLUP, ID_TLDN, ID_TPLAY, ID_TOK
};
const int ID_TS0 = 860;      // 860..866  Tonauswahl: Platz (Meldung, Tuerklingel, Timer, Tastenton, Reiterwechsel, Start, Roter Alarm)
const int ID_TL0 = 870;      // 870..877  Tonauswahl: Zeilen der Tonliste
const int TONE_ROWS = 8;
// ---------- Tasten-IDs (alle unter 700, damit sie sich nicht mit Tastatur/Listen mischen) ----------
const int ID_SL_15 = 610, ID_SL_30 = 611, ID_SL_60 = 612, ID_SL_OFF = 613;       // Einschlaf-Timer
const int ID_NETPAGE = 600, ID_REMPAGE = 601, ID_NET_RUN = 603;  // Werkzeuge-Kacheln, Netzwerk neu pruefen
const int ID_NET_T0 = 640;   // 640..643  Netzwerk: eigene Ziele
const int ID_REM0 = 650;     // 650..657  Erinnerungen: Zeilen
const int ID_RE_HP = 660, ID_RE_HM = 661, ID_RE_M5P = 662, ID_RE_M5M = 663, ID_RE_M1P = 664, ID_RE_M1M = 665;
const int ID_RE_TEXT = 666, ID_RE_REP = 667, ID_RE_ON = 668, ID_RE_DEL = 669, ID_RE_OK = 670, ID_RE_CANCEL = 671;
const int ID_BBPAGE = 690, ID_BB_IP = 691, ID_BB_SN = 692, ID_BB_CODE = 693, ID_BB_NAME = 694;   // 3D-Drucker
const int ID_NIGHTPAGE = 620, ID_NI_OFF = 621, ID_NI_ON = 622, ID_NI_AUTO = 623, ID_NI_FROM_M = 624, ID_NI_FROM_P = 625,
          ID_NI_TO_M = 626, ID_NI_TO_P = 627, ID_NI_BR_M = 628, ID_NI_BR_P = 629;   // Nachtmodus
char bbLabel[20] = "";             // eigene Beschriftung des Druckers

const int ID_NT0 = 830;      // 830..837  Meldungen in der Liste
const int ID_RADIO0 = 800;   // 800..819  Radio-Plaetze
const int ID_WS0 = 780;      // 780..784  gespeicherte WLANs: verbinden
const int ID_WD0 = 790;      // 790..794  gespeicherte WLANs: loeschen
const int ID_WSAVED = 785;   // Umschalter Scan-Ergebnis / gespeicherte Netze

// ---------- Media-Status ----------
std::vector<std::string> tracks;
int  selTrack   = 0;
int  listOffset = 0;
volatile int playingIdx = -1;
bool sdOk       = false;
fs::FS* sdfs    = nullptr;
char sdInfo[96] = "";
int  volume     = 150; // Kompatibilitaet: wird als Musiklautstaerke verwendet
int  musicVolume = 150;
int  systemVolume = 180;
int  themeIndex = 0;
int  screenFlip = 0;                // 0 = normal, 1 = 180 Grad
int  landscapeRot = 1, flippedRot = 3;
int  rotMode = 0;                    // 0 = normal, 1 = 180 Grad, 2 = AUTO (Lagesensor)
int  imuAxis = -1, imuSign = 1, imuFlip0 = 0;   // Kalibrierung der Auto-Drehung (-1 = noch nicht kalibriert)
NotifSt notif[NOTIF_N];               // letzte Meldungen vom Handy, neueste zuerst
int  notifCount = 0, notifUnread = 0;
volatile bool notifNew = false;       // neue Meldung eingetroffen -> Popup zeigen
bool notifShown = false;
uint32_t notifShownMs = 0;
int  spkMode = 0;                    // interne Lautsprecher: 0 = an, 1 = aus, 2 = automatisch (aus bei Kopfhoerern)
bool spkInv = false;                 // Erkennung der Kopfhoerer umkehren
bool wakeMotion = true;              // Bildschirmschoner bei Bewegung beenden
int  sysScroll = 0, sysMax = 0;      // Scroll-Stand des SYSTEM-Reiters
int  sysBtnBase = 0;                 // Anzahl Navigationstasten (davor liegen sie im Button-Vektor)
int  soundProfile = 0; // 0 LCARS, 1 sanft, 2 retro/alarm, 3 Original (SD-Dateien)
int  brightness = 200;
const int ROWS  = 7;
const int ROW_H = 54;

// ---------- MP3-Ausgabe: ESP8266Audio -> M5.Speaker ----------
class AudioOutputM5Speaker : public AudioOutput {
public:
  AudioOutputM5Speaker(m5::Speaker_Class* spk, uint8_t ch = 0) : _spk(spk), _ch(ch) {}
  bool begin() override { return true; }
  bool ConsumeSample(int16_t sample[2]) override {
    if (_idx < BUF_SIZE) {
      _buf[_cur][_idx++] = (int16_t)((int32_t)sample[0] * musicVolume / 255);
      _buf[_cur][_idx++] = (int16_t)((int32_t)sample[1] * musicVolume / 255);
      vis[vpos & 4095] = (int16_t)(((int)sample[0] + (int)sample[1]) / 2);
      vpos = vpos + 1;
      return true;
    }
    flush();
    return false;
  }
  void flush() override {
    if (_idx) {
      _spk->playRaw(_buf[_cur], _idx, hertz, true, 1, _ch);
      _cur = (_cur + 1) % 3;
      _idx = 0;
    }
  }
  bool stop() override { flush(); _spk->stop(_ch); return true; }
  int rate() const { return hertz; }

  int16_t vis[4096] = {0};          // Ringpuffer fürs Spektrum
  volatile uint32_t vpos = 0;
protected:
  m5::Speaker_Class* _spk;
  uint8_t _ch;
  static constexpr size_t BUF_SIZE = 1536;
  int16_t _buf[3][BUF_SIZE];
  size_t _idx = 0, _cur = 0;
};

AudioFileSourceFS*    mp3File = nullptr;
AudioGeneratorMP3*    mp3     = nullptr;
AudioOutputM5Speaker* mp3Out  = nullptr;
volatile int  audioCmd   = -2;     // -2 nichts, -1 stop, >=0 Titel starten
volatile bool trackEnded = false;
volatile bool playing    = false;

// Verschluesselte Verbindungen nacheinander: Drucker-Sitzung macht Platz, solange Wetter laedt
volatile int  bbYield = 0;
volatile bool bbSessionOpen = false;
struct BbYieldGuard {
  BbYieldGuard() { bbYield = bbYield + 1; for (int i = 0; i < 60 && bbSessionOpen; i++) delay(50); }
  ~BbYieldGuard() { if (bbYield > 0) bbYield = bbYield - 1; }
};

// ---------- Internet-Radio ----------
RadioSt radio[RADIO_N];
AudioFileSource* radioSrc = nullptr;      // HTTP-Stream
AudioFileSource* radioBuf = nullptr;      // Puffer davor (PSRAM)
volatile int  radioIdx   = -1;            // gewaehlter Platz (-1 = Radio aus)
volatile int  radioState = 0;             // 0 aus, 1 verbindet, 2 spielt, 3 Fehler
volatile int  radioRetry = 0;
volatile uint32_t radioRetryAt = 0;
char radioMsg[40]   = "";
char radioTitle[96] = "";
char radioLast[200] = "";                 // zuletzt gezeichneter Statustext
bool radioEdit      = false;
int  radioEditSlot  = 0;
char radioEditName[28] = "";
const uint32_t RADIO_BUF = 64 * 1024;

// ---------- Energie-Verlauf ----------
const int HIST_N = 120;
int  voltHist[HIST_N];
int  histCount = 0;

// ---------- Mikrofon ----------
const int MIC_N  = 512;
const int MIC_SR = 16000;
const int NB     = 24;             // Spektrum-Bänder
int16_t micBuf[3][MIC_N];
int   micIdx = 0;
bool  micOn  = false;
bool  micMode = false;     // false = Musik-Visualizer, true = Mikrofon
bool  newMic = false;
float bandVal[NB]  = {0};
float bandPeak[NB] = {0};
float micLevel = 0;

// ---------- Wecker & Timer ----------
uint8_t  alHour = 7, alMin = 0, alMode = 0;   // alMode: 0 = aus, 1 = taeglich, 2 = Mo-Fr
int      alLastDay = -1;                      // Tag, an dem der Wecker zuletzt geklingelt hat
uint8_t  alSound = 0;                         // Wecker-Signal: 0 = Roter Alarm, 1 = Radio-Sender
uint8_t  alRadio = 0;                         // Radio-Platz (0..19) fuer den Radio-Wecker
bool     alRadioOn = false;                   // Radio-Wecker klingelt gerade
uint32_t alRadioStart = 0, alErrSince = 0;
uint8_t  alTries = 0;                         // Verbindungsversuche des Radio-Weckers
int      alVolBackup = -1;                    // Musik-Lautstaerke vor dem Wecker (-1 = nicht veraendert)
uint8_t  antExt = 0;                          // WLAN-Antenne: 0 = intern, 1 = extern (MMCX-Buchse)
bool     sonarPing = true, sonarRun = true;   // WLAN-Sonar: Ping-Ton, Scan laeuft
uint32_t tmSetSec = 300;                      // zuletzt eingestellte Timerdauer (Sekunden)
uint32_t tmRemainMs = 300000;                 // Restzeit, solange der Timer nicht laeuft
uint32_t tmEndMs = 0;                         // millis() beim Ablauf, solange er laeuft
bool     tmRunning = false, tmRinging = false;
uint32_t tmLastBeep = 0;

// ---------- Bildschirmschoner, Neustartgrund, OTA ----------
uint8_t  ssMode = 0;                 // 0 = aus, 1 = 1 Min, 2 = 5 Min, 3 = 15 Min ohne Bedienung
bool     ssActive = false;           // Schoner laeuft (Vollbild-Uhr, abgedunkelt)
Page     ssPrev = PAGE_HOME;         // Seite, zu der nach dem Schoner zurueckgekehrt wird
uint32_t lastActivity = 0;           // letzte Beruehrung
uint32_t prevMinHeapKB = 0;          // niedrigster freier interner Speicher im vorigen Lauf
bool     otaStarted = false;

const char* resetReasonText() {
  esp_reset_reason_t r = esp_reset_reason();
  switch (r) {
    case ESP_RST_POWERON:  return "POWER ON";
    case ESP_RST_SW:       return "SOFTWARE";
    case ESP_RST_PANIC:    return "PANIC";
    case ESP_RST_INT_WDT:  return "WATCHDOG (INTERRUPT)";
    case ESP_RST_TASK_WDT: return "WATCHDOG (TASK)";
    case ESP_RST_WDT:      return "WATCHDOG (SYSTEM)";
    case ESP_RST_BROWNOUT: return "BROWNOUT";
    case ESP_RST_DEEPSLEEP:return "DEEP SLEEP";
    case ESP_RST_EXT:      return "EXTERN";
    default: {
      static char b[20];
      snprintf(b, sizeof(b), "CODE %d", (int)r);
      return b;
    }
  }
}

// Schoner beenden, Helligkeit zurueck (die Seite wird vom Aufrufer gewechselt)
void ssWake() {
  if (!ssActive) return;
  ssActive = false;
  M5.Display.setBrightness(brightness);
  lastActivity = millis();
}

// ---------- WLAN ----------
struct ApInfo { String ssid; int rssi; int ch; bool sec; };
std::vector<ApInfo> aps;
bool wifiScanned = false;

uint32_t lastTick = 0, lastDyn = 0, lastPow = 0;

