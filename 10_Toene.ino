// =====================================================
//  Seite TOENE: eigene Toene fuer Meldung, Tuerklingel und Timer waehlen
// =====================================================
static const char* toneSlotName(int i) {
  static const char* n[TONE_SLOTS] = {"MELDUNG", "TUERKLINGEL", "TIMER", "TASTENTON", "REITERWECHSEL", "STARTTON", "ROTER ALARM"};
  return tr(n[i]);
}

// Anzeigename der gespeicherten Auswahl eines Platzes
static String toneChoiceLabel(int slot) {
  const String& k = toneChoice[slot];
  if (!k.length()) return String(tr("STANDARD"));
  if (k[0] == 'b') {
    int i = k.substring(1).toInt();
    if (i >= 0 && i < TONE_BUILTIN) return String(TONE_NAMES[i]);
  }
  if (k.startsWith("f:")) return String("SD  ") + (k.c_str() + 2);
  return String(tr("STANDARD"));
}

void toneOpen() {
  toneListBuild();
  toneSlot = 0;
  toneCursor = toneIndexOf(toneChoice[toneSlot]);
  toneOffset = max(0, min(toneCursor, (int)toneListKey.size() - TONE_ROWS));
  toneSavedMsg = false;
  switchPage(PAGE_SOUNDS);
}

void drawSounds() {
  drawFrame(tr("TOENE"));
  drawHeaderStatus();

  // links: die sieben Plaetze
  static char slotLbl[TONE_SLOTS][32];
  for (int i = 0; i < TONE_SLOTS; i++) {
    int y = CONT_Y - 6 + i * 70;
    snprintf(slotLbl[i], sizeof(slotLbl[i]), "%s", toneSlotName(i));
    addBtn(CONT_X, y, 300, 44, slotLbl[i], i == toneSlot ? C_ORANGE : C_PURPLE, ID_TS0 + i);
    uiFont(M5.Display, 12, false);
    M5.Display.setTextColor(C_PEACH);
    M5.Display.setTextDatum(middle_left);
    String c = foldText(toneChoiceLabel(i).c_str());
    while (c.length() > 1 && M5.Display.textWidth(c) > 290) c = cutUtf8(c, (int)c.length() - 1);
    M5.Display.drawString(c, CONT_X + 10, y + 57);
  }

  // rechts: Tonliste
  static char rowLbl[TONE_ROWS][56];
  const int LX = CONT_X + 330, LW = 640, RH = 48, RG = 4, LY = CONT_Y - 6;
  int total = (int)toneListKey.size();
  for (int r = 0; r < TONE_ROWS; r++) {
    int idx = toneOffset + r;
    if (idx >= total) break;
    String lb = foldText(toneListLabel[idx].c_str());
    if (toneListKey[idx] == toneChoice[toneSlot]) lb = String("* ") + lb;
    lb = cutUtf8(lb, 50);
    snprintf(rowLbl[r], sizeof(rowLbl[r]), "%s", lb.c_str());
    uint16_t col = (idx == toneCursor) ? C_ORANGE : (toneListKey[idx] == toneChoice[toneSlot] ? C_BLUE : C_DIM);
    addBtn(LX, LY + r * (RH + RG), LW, RH, rowLbl[r], col, ID_TL0 + r);
  }
  addBtn(LX, 552, 150, 48, "^", C_PEACH, ID_TLUP);
  addBtn(LX + 166, 552, 150, 48, "v", C_PEACH, ID_TLDN);
  {
    char pg[24];
    snprintf(pg, sizeof(pg), "%d / %d", total ? toneCursor + 1 : 0, total);
    uiFont(M5.Display, 12, false);
    M5.Display.setTextColor(C_TEXT);
    M5.Display.setTextDatum(middle_left);
    M5.Display.drawString(pg, LX + 340, 576);
  }
  if (toneSavedMsg) {
    uiFont(M5.Display, 18, true);
    M5.Display.setTextColor(C_ORANGE);
    M5.Display.setTextDatum(middle_left);
    M5.Display.drawString(tr("GESPEICHERT"), LX + 440, 576);
  }

  // unten
  addBtn(CONT_X, 618, 300, 48, tr("VORHOEREN"), C_BLUE, ID_TPLAY);
  addBtn(CONT_X + 330, 618, 300, 48, tr("UEBERNEHMEN"), C_ORANGE, ID_TOK);
  addBtn(CONT_X + 660, 618, 300, 48, tr("ZURUECK"), C_PURPLE, ID_SYSTEM);
}

void soundsButton(int id) {
  int total = (int)toneListKey.size();
  bool msg = false;
  if (id >= ID_TS0 && id < ID_TS0 + TONE_SLOTS) {
    tonePreviewStop();
    toneSlot = id - ID_TS0;
    toneCursor = toneIndexOf(toneChoice[toneSlot]);
    toneOffset = max(0, min(toneCursor, total - TONE_ROWS));
  } else if (id >= ID_TL0 && id < ID_TL0 + TONE_ROWS) {
    int idx = toneOffset + (id - ID_TL0);
    if (idx < total) {
      toneCursor = idx;
      tonePreviewStart(toneSlot, toneListKey[idx]);  // Antippen = vorhoeren (nach kurzer Pause)
    }
  } else if (id == ID_TLUP) {
    tonePreviewStop();
    toneOffset = max(0, toneOffset - TONE_ROWS);
  } else if (id == ID_TLDN) {
    tonePreviewStop();
    if (toneOffset + TONE_ROWS < total) toneOffset = min(toneOffset + TONE_ROWS, max(0, total - TONE_ROWS));
  } else if (id == ID_TPLAY) {
    if (toneCursor < total) tonePreviewStart(toneSlot, toneListKey[toneCursor]);
    return;
  } else if (id == ID_TOK) {
    tonePreviewStop();
    if (toneCursor < total) {
      toneChoice[toneSlot] = toneListKey[toneCursor];
      saveUiPrefs();
      loadSlotTones();
      msg = true;
    }
  }
  toneSavedMsg = msg;
  drawSounds();
}
