// =====================================================
//  Touch
// =====================================================
void handleButton(int id) {
  if (id >= KB_CHAR0) { kbAddChar((char)(id - KB_CHAR0)); return; }
  if (id >= KB_BACK && id <= KB_CANCEL) { kbSpecial(id); return; }
  if (id >= 600 && id < 700 && extrasButton(id)) return;
  if (id >= ID_AP0 && id < ID_AP0 + 8) { apTap(id - ID_AP0); return; }
  if (id >= ID_RADIO0 && id < ID_RADIO0 + RADIO_N) { radioSlotTap(id - ID_RADIO0); return; }
  if (id >= ID_NT0 && id < ID_NT0 + NOTIF_N) {
    int i = id - ID_NT0;
    if (i < notifCount) { drawNotifBanner(notif[i]); notifShown = true; notifShownMs = millis(); }
    return;
  }
  if (id >= ID_WS0 && id < ID_WS0 + WIFI_MAXN) {
    int i = id - ID_WS0;
    if (i < wcount) { connectWifi(String(wcred[i].ssid), String(wcred[i].pass)); drawWifiStatus(); }
    return;
  }
  if (id >= ID_WD0 && id < ID_WD0 + WIFI_MAXN) { wifiForget(id - ID_WD0); drawWifiList(); return; }
  if (id >= ID_GEO0 && id < ID_GEO0 + 5) { geoPick(id - ID_GEO0); return; }
  if (id >= ID_FMROW0 && id < ID_FMROW0 + FM_ROWS) { fmRowTap(id - ID_FMROW0); return; }
  if (id >= ID_AL_HP && id <= ID_TM_RESET) { alarmButton(id); return; }
  if ((id >= ID_TS0 && id < ID_TS0 + TONE_SLOTS) || (id >= ID_TL0 && id < ID_TL0 + TONE_ROWS) ||
      id == ID_TLUP || id == ID_TLDN || id == ID_TPLAY || id == ID_TOK) { soundsButton(id); return; }
  if (id == ID_AL_SND || id == ID_AL_SELM || id == ID_AL_SELP) { alarmButton(id); return; }
  if (micMode && (id == ID_PLAY || id == ID_NEXT || id == ID_PREV)) return;
  switch (id) {
    case ID_HOME:   switchPage(PAGE_HOME);      break;
    case ID_CLOCK:  switchPage(PAGE_CLOCK);     break;
    case ID_RADIONAV: radioEdit = false; switchPage(PAGE_RADIO); break;
    case ID_TOOLS:  switchPage(PAGE_TOOLS);     break;
    case ID_CLOCKFULL: switchPage(PAGE_CLOCKFULL); break;
    case ID_CLOCKEXIT:
      if (ssActive) { ssWake(); switchPage(ssPrev); }
      else switchPage(PAGE_CLOCK);
      break;
    case ID_SAVER:
      ssMode = (ssMode + 1) % 4;
      saveUiPrefs();
      redraw();
      break;
    case ID_ALARMPAGE: switchPage(PAGE_ALARM);  break;
    case ID_TIMESYNC:
      timeRequest = true; timeState = 1; timeStateMs = millis();
      if (page == PAGE_CLOCK) { clkLastSec = -1; drawClock(); }
      break;
    case ID_REDALERT: RedAlert::start();        break;
    case ID_MEDIA:  switchPage(PAGE_MEDIA);     break;
    case ID_TRI:    switchPage(PAGE_TRICORDER); break;
    case ID_POWER:  switchPage(PAGE_POWER);     break;
    case ID_AUDIO:  switchPage(PAGE_AUDIO);     break;
    case ID_WIFI:   switchPage(PAGE_WIFI);      break;
    case ID_SYSTEM: switchPage(PAGE_SYSTEM);    break;

    case ID_WX:     switchPage(PAGE_WEATHER);   break;
    case ID_TERM:   switchPage(PAGE_TERMINAL);  break;
    case ID_FILES:  fmLoad(); switchPage(PAGE_FILES); break;
    case ID_FMUP:   if (fmOffset > 0) { fmOffset--; drawFmBody(); } break;
    case ID_FMDN:   if (fmOffset + FM_ROWS < (int)fmList.size()) { fmOffset++; drawFmBody(); } break;
    case ID_FMPARENT:
      if (fmPath != "/") {
        int sl = fmPath.lastIndexOf('/');
        fmPath = (sl <= 0) ? String("/") : fmPath.substring(0, sl);
        fmLoad();
        fmMsg[0] = 0;
        drawFmBody();
      }
      break;
    case ID_FMOPEN: fmMsg[0] = 0; fmOpenSel(); break;
    case ID_FMDEL:
      if (fmSel >= 0 && fmSel < (int)fmList.size()) { fmConfirm = true; fmMsg[0] = 0; drawFmBody(); }
      else pendingError = true;
      break;
    case ID_FMYES:  fmDoDelete(); break;
    case ID_FMNO:   fmConfirm = false; drawFmBody(); break;
    case ID_FMREN:
      if (fmSel >= 0 && fmSel < (int)fmList.size()) kbOpen(KB_MODE_FMREN, tr("UMBENENNEN"), fmList[fmSel].name, false, PAGE_FILES);
      else pendingError = true;
      break;
    case ID_FMNEW:  kbOpen(KB_MODE_FMNEW, tr("NEUER ORDNER"), "", false, PAGE_FILES); break;
    case ID_FVBACK: page = PAGE_FILES; redraw(); break;
    case ID_FVUP:   fvScroll = max(0, fvScroll - 10); drawFileView(); break;
    case ID_FVDN:   fvScroll += 10; drawFileView(); break;
    case ID_ROT:
      rotMode = (rotMode + 1) % 3;
      if (rotMode == 0) screenFlip = 0;
      else if (rotMode == 1) screenFlip = 1;
      else imuAxis = -1;                    // AUTO: wird beim naechsten aufrechten Halten neu kalibriert
      saveUiPrefs(); applyRotation(); redraw(); break;
    case ID_RADIOPAGE: radioEdit = false; switchPage(PAGE_RADIO); break;
    case ID_RSTOP:  stopPlayback(); redraw(); break;
    case ID_REDIT:  radioEdit = !radioEdit; redraw(); break;
    case ID_NOTIF:  switchPage(PAGE_NOTIFY); break;
    case ID_NTCLEAR: notifCount = 0; notifUnread = 0; memset(notif, 0, sizeof(notif)); redraw(); break;
    case ID_SPK:    spkMode = (spkMode + 1) % 3; saveUiPrefs(); spkApply(); redraw(); break;
    case ID_SPKINV: spkInv = !spkInv; saveUiPrefs(); spkApply(); redraw(); break;
    case ID_ANT:    antExt = antExt ? 0 : 1; saveUiPrefs(); antApply(); redraw(); break;
    case ID_SONAR:  switchPage(PAGE_SONAR); break;
    case ID_SNDPAGE: toneOpen(); break;
    case ID_SONARRUN:  sonarRun = !sonarRun; redraw(); break;
    case ID_SONARPING: sonarPing = !sonarPing; saveUiPrefs(); redraw(); break;
    case ID_MOTION: wakeMotion = !wakeMotion; saveUiPrefs(); redraw(); break;
    case ID_PCSTATUS: switchPage(PAGE_PC); break;
    case ID_PCBACK: switchPage(PAGE_SYSTEM); break;

    case ID_TERMIN:  kbOpen(KB_MODE_TERM, tr("TERMINAL"), "", false, PAGE_TERMINAL); break;
    case ID_TERMUP:  termScroll += 6; drawTerminal(); break;
    case ID_TERMDN:  termScroll = max(0, termScroll - 6); drawTerminal(); break;
    case ID_TERMCLR: termBuf.clear(); termScroll = 0; termAdd("terminal cleared"); drawTerminal(); break;
    case ID_LANG_PREV: setLanguage((lang + 2) % 3); redraw(); break;
    case ID_LANG_NEXT: setLanguage((lang + 1) % 3); redraw(); break;

    case ID_WIFISCAN: doWifiScan(); break;
    case ID_WSAVED:   wifiSavedView = !wifiSavedView; redraw(); break;

    case ID_SDRETRY:
      sdOk = sdInit();
      if (sdOk) scanTracks(); else pendingError = true;
      drawMediaList();
      drawNowPlaying();
      break;
    case ID_WXLOC:
    case ID_LOCNEW:
      kbOpen(KB_MODE_GEO, tr("ORT SUCHEN (z.B. Bern)"), "", false, PAGE_WEATHER);
      break;
    case ID_LOCBACK:
      page = PAGE_WEATHER;
      redraw();
      break;
    case ID_AMODE:
      if (!micMode) { micStart(); micMode = true; }
      else          { micStop();  micMode = false; }
      drawAudio();
      break;

    case ID_WXREFRESH:
      wxManual = true;
      wxRequest = true;
      setWx(tr("AKTUALISIERE ..."));
      break;
    case ID_SOUND:
      soundOn = !soundOn;
      redraw();
      break;
    case ID_MUSICUP: musicVolume = min(255, musicVolume + 15); volume = musicVolume; saveUiPrefs(); if (page == PAGE_SYSTEM) redraw(); else refreshMediaUI(); break;
    case ID_MUSICDN: musicVolume = max(0, musicVolume - 15); volume = musicVolume; saveUiPrefs(); if (page == PAGE_SYSTEM) redraw(); else refreshMediaUI(); break;
    case ID_SYSVOL_UP: systemVolume = min(255, systemVolume + 15); saveUiPrefs(); redraw(); break;
    case ID_SYSVOL_DN: systemVolume = max(0, systemVolume - 15); saveUiPrefs(); redraw(); break;
    case ID_THEME_PREV: themeIndex = (themeIndex + 2) % 3; applyTheme(); saveUiPrefs(); redraw(); break;
    case ID_THEME_NEXT: themeIndex = (themeIndex + 1) % 3; applyTheme(); saveUiPrefs(); redraw(); break;
    case ID_SND_PREV: soundProfile = (soundProfile + 3) % 4; saveUiPrefs(); redraw(); break;
    case ID_SND_NEXT: soundProfile = (soundProfile + 1) % 4; saveUiPrefs(); redraw(); break;

    case ID_PLAY:
      if (playingIdx >= 0) stopPlayback();
      else if (!startPlayback(selTrack)) pendingError = true;
      refreshMediaUI();
      break;
    case ID_NEXT:
      if (!tracks.empty()) {
        startPlayback((selTrack + 1) % tracks.size());
        if (selTrack >= listOffset + ROWS) listOffset = selTrack - ROWS + 1;
        if (selTrack < listOffset) listOffset = 0;
        refreshMediaUI();
      }
      break;
    case ID_PREV:
      if (!tracks.empty()) {
        startPlayback((selTrack + tracks.size() - 1) % tracks.size());
        if (selTrack < listOffset) listOffset = selTrack;
        if (selTrack >= listOffset + ROWS) listOffset = selTrack - ROWS + 1;
        refreshMediaUI();
      }
      break;
    case ID_VOLUP:
      volume = min(255, volume + 15); musicVolume = volume; saveUiPrefs();
      if (page == PAGE_MEDIA) drawNowPlaying(); else if (page == PAGE_AUDIO) drawAudio(); else redraw();
      break;
    case ID_VOLDN:
      volume = max(0, volume - 15); musicVolume = volume; saveUiPrefs();
      if (page == PAGE_MEDIA) drawNowPlaying(); else if (page == PAGE_AUDIO) drawAudio(); else redraw();
      break;
    case ID_LISTUP:
      if (listOffset > 0) { listOffset--; drawMediaList(); }
      break;
    case ID_LISTDN:
      if (listOffset + ROWS < (int)tracks.size()) { listOffset++; drawMediaList(); }
      break;
    case ID_BRIUP:
      brightness = min(255, brightness + 25); M5.Display.setBrightness(effBright()); redraw();
      break;
    case ID_BRIDN:
      brightness = max(20, brightness - 25); M5.Display.setBrightness(effBright()); redraw();
      break;
  }
}

void handleTouch(int x, int y) {
  for (auto& b : buttons) {
    if (x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h) {
      int id = b.id;
      bool isNav = (id <= ID_SYSTEM);
      pendingError = false;
      handleButton(id);
      if (pendingError) sfxError();
      else if (isNav)   sfxPage();
      else              sfxTap();
      return;
    }
  }
  if (page == PAGE_MEDIA && x >= CONT_X && x < W - 190 &&
      y >= CONT_Y && y < CONT_Y + ROWS * ROW_H) {
    int idx = listOffset + (y - CONT_Y) / ROW_H;
    if (idx < (int)tracks.size()) {
      selTrack = idx;
      startPlayback(idx);
      refreshMediaUI();
      sfxTap();
    }
  }
}

