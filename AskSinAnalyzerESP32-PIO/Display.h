//- -----------------------------------------------------------------------------------------------------------------------
// AskSinAnalyzer
// 2019-06-01 jp112sdl Creative Commons - http://creativecommons.org/licenses/by-nc-sa/3.0/de/
//- -----------------------------------------------------------------------------------------------------------------------


#ifndef DISPLAY_H_
#define DISPLAY_H_

#ifdef USE_DISPLAY
#include <wifi_setup.h>
#include <qrcode.h> // from ESP-IDF
uint8_t LOG_BLOCK_SIZE = 1;

void drawStatusCircle(uint16_t color) {
#ifdef USE_DISPLAY
  if (isOnline)
    tft.fillCircle(5, 5, 5, color);
  else
    tft.drawCircle(5, 5, 5, color);
#endif
  currentCircleColor = color;
}

void drawRowLines() {
  if (DisplayConfig.showDisplayLines == true) {
    tft.drawLine(0, 14, tft.width(), 14, ILI9341_WHITE);
    for (uint8_t c = 0; c < DISPLAY_LOG_LINES; c++) {
      int y = DISPLAY_LOG_OFFSET_TOP + (DISPLAY_LOG_LINE_HEIGHT * LOG_BLOCK_SIZE * (c + 1)) - DISPLAY_LOG_LINE_HEIGHT + 2;
      tft.drawLine(0, y, tft.width(), y, ILI9341_WHITE);
    }
  }
}

void initTFT() {
  DPRINTLN(F("- INIT TFT."));
  pinMode(TFT_LED, OUTPUT);
  digitalWrite(TFT_LED, LOW);
  #ifndef USE_TOUCH
  DisplayConfig.showDisplayDetails =  digitalRead(SHOW_DISPLAY_DETAILS_PIN) == LOW;
  DisplayConfig.showDisplayLines = digitalRead(SHOW_DISPLAY_LINES_PIN) == LOW;
  #endif

  DPRINT(F(" - showDisplayDetails = ")); DPRINTLN(DisplayConfig.showDisplayDetails ? "Enabled" : "Disabled");
  DPRINT(F(" - showDisplayLines   = ")); DPRINTLN(DisplayConfig.showDisplayLines ? "Enabled" : "Disabled");

  LOG_BLOCK_SIZE = (DisplayConfig.showDisplayDetails == true ? 3 : 1);
  DISPLAY_LOG_LINES /= LOG_BLOCK_SIZE;
  tft.begin();
  tft.fillScreen(ILI9341_BLACK);
  u8g.begin(tft);
  tft.setRotation(3);
  u8g.setFontMode(1);
  u8g.setFontDirection(0);
  u8g.setForegroundColor(ILI9341_WHITE);
  u8g.setBackgroundColor(ILI9341_BLACK);
  DPRINTLN(F("- INIT TFT DONE."));
}

void refreshDisplayLog(bool firstrun) {
  if (firstrun) {
    tft.fillRect(0, 0, tft.width(), tft.height(), ILI9341_BLACK);
    //u8g.setFont(u8g2_font_9x15B_mr);
    u8g.setFont(u8g2_font_7x13B_mr);
    u8g.setCursor(0, 10);
    u8g.print("   FROM          TO        RSSI LEN CNT   DC");
    u8g.setCursor(78, 10);
    u8g.setForegroundColor(ILI9341_WHITE);
    drawRowLines();
    drawStatusCircle(currentCircleColor);
  }
  for (uint8_t c = 0; c < logLengthDisplay; c++) {
    u8g.setCursor(0, DISPLAY_LOG_OFFSET_TOP + (DISPLAY_LOG_LINE_HEIGHT * LOG_BLOCK_SIZE * c));
    //u8g.setFont(u8g2_font_9x15_mr);
    u8g.setFont(u8g2_font_7x13_mr);
    u8g.setForegroundColor(getTyp(LogTable[c].typ).startsWith("HMIP") ? ILI9341_CYAN : ILI9341_WHITE);

    String from = getSerialFromAddress(LogTable[c].from);
    if (from.startsWith("BidCoS-RF") || from.startsWith("HmIP-RF")) from = " -ZENTRALE- ";
    if(from.length() < 12) from = " " + from + " ";
    u8g.print(from);
    u8g.print(" ");

    String to = getSerialFromAddress(LogTable[c].to);
    if (to == "0000000000") to = "   -ALLE-   ";
    else if (to.startsWith("BidCoS-RF") || to.startsWith("HmIP-RF")) to = " -ZENTRALE- ";
    if(to.length() < 12) to = " " + to + " ";
    u8g.print(to);
    u8g.print(" ");

    u8g.setForegroundColor(ILI9341_WHITE);

    String rssiStr = LogTable[c].rssi < -99 ? String(LogTable[c].rssi) : String(LogTable[c].rssi) + " ";
    u8g.setForegroundColor(ILI9341_GREEN);
    if (LogTable[c].rssi < -60 && LogTable[c].rssi >= -80) u8g.setForegroundColor(ILI9341_YELLOW);
    if (LogTable[c].rssi < -80 && LogTable[c].rssi >= -100) u8g.setForegroundColor(ILI9341_ORANGE);
    if (LogTable[c].rssi < -100) u8g.setForegroundColor(ILI9341_RED);
    u8g.print(" " + rssiStr);
    u8g.setForegroundColor(ILI9341_WHITE);
    String lenStr = String(LogTable[c].len);
    if (LogTable[c].len < 10) lenStr = "  " + lenStr;
    if (LogTable[c].len >= 10 && LogTable[c].len < 100) lenStr = " " + lenStr;

    String cntStr = String(LogTable[c].cnt);
    if (LogTable[c].cnt < 10) cntStr = "  " + cntStr;
    if (LogTable[c].cnt >= 10 && LogTable[c].cnt < 100) cntStr = " " + cntStr;

    u8g.print(" " + lenStr + " " + cntStr);

    String dcStr = String(getDc(LogTable[c].from));
    if (dcStr.length() < 5) dcStr = " " + dcStr;
    if(DcTable.count() == allCount) {
      u8g.setForegroundColor(ILI9341_DARKGREY);
    }
    u8g.print(" " + dcStr);

    if (DisplayConfig.showDisplayDetails == true) {
      u8g.setCursor(0, DISPLAY_LOG_OFFSET_TOP + DISPLAY_LOG_LINE_HEIGHT + (DISPLAY_LOG_LINE_HEIGHT * LOG_BLOCK_SIZE * c));
      u8g.setForegroundColor(ILI9341_DARKGREY);
      u8g.print("   TYP: ");
      u8g.setForegroundColor(ILI9341_CYAN);
      u8g.print(getTyp(LogTable[c].typ));
      u8g.setCursor(0, DISPLAY_LOG_OFFSET_TOP + (2 * DISPLAY_LOG_LINE_HEIGHT) + (DISPLAY_LOG_LINE_HEIGHT * LOG_BLOCK_SIZE * c));
      u8g.setForegroundColor(ILI9341_DARKGREY);
      u8g.print(" FLAGS: ");
      u8g.setForegroundColor(ILI9341_OLIVE);
      u8g.print(getFlags(LogTable[c].flags));
    }
    if (DisplayConfig.showDisplayLines == true) {
      int y = DISPLAY_LOG_OFFSET_TOP + (DISPLAY_LOG_LINE_HEIGHT * LOG_BLOCK_SIZE * (c + 1)) - DISPLAY_LOG_LINE_HEIGHT + 2;
      tft.drawLine(0, y, tft.width(), y, ILI9341_WHITE);
    }
  }

  u8g.setForegroundColor(ILI9341_WHITE);
  u8g.setFont(u8g2_font_7x13_mr);
  String allCntStr = String(allCount);
  int16_t allCntStrLen = u8g.getUTF8Width(allCntStr.c_str());
  //u8g.setCursor(88 - allCntStrLen / 2, 10);
  u8g.setCursor(68 - allCntStrLen / 2, 10);
  u8g.print("(#" + allCntStr + ")");
}


#define COLOR_HEADER       0x1A2C  // dark blue
#define COLOR_BUTTON       0x1C9F  // blue
#define COLOR_LABEL        0x9CF3  // grey
#define COLOR_CANCEL       0x5ACB  // middle grey
#define COLOR_LINE         0x2965  // dark grey
// Buttons lie below each other: which side of the touch panel is left is not known for sure
#define INFO_BUTTON_TOP    172  // "WLAN einrichten"
#define INFO_BUTTON2_TOP   207  // "Neustart"
#define INFO_BUTTON_HEIGHT  31
#define INFO_LOCK_MS      1000  // tapping through the pages must not press a button
#define AP_BUTTON_LEFT     172
#define AP_BUTTON_TOP      158

unsigned long infoShownMillis = 0;

void drawButton(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color, const char* text) {
  tft.fillRoundRect(x, y, w, h, 8, color);
  u8g.setFont(u8g2_font_helvB14_tf);
  u8g.setForegroundColor(ILI9341_WHITE);
  u8g.setBackgroundColor(color);
  u8g.setCursor(x + (w - u8g.getUTF8Width(text)) / 2, y + h / 2 + 7);
  u8g.print(text);
  u8g.setBackgroundColor(ILI9341_BLACK);
}

void drawInfoButtons() {
  drawButton(8, INFO_BUTTON_TOP, tft.width() - 16, INFO_BUTTON_HEIGHT, COLOR_BUTTON, "WLAN einrichten");
  drawButton(8, INFO_BUTTON2_TOP, tft.width() - 16, INFO_BUTTON_HEIGHT, COLOR_CANCEL, "Neustart");
}

// Four bars, right end at x, bottom at y
void drawSignalBars(int16_t x, int16_t y, int rssi) {
  uint8_t bars = rssi >= 0 ? 0 : rssi >= -60 ? 4 : rssi >= -70 ? 3 : rssi >= -80 ? 2 : 1;
  for (uint8_t i = 0; i < 4; i++) {
    int16_t h = 5 + i * 5;
    tft.fillRect(x - (4 - i) * 8, y - h, 6, h, i < bars ? ILI9341_WHITE : COLOR_LABEL);
  }
}

void showInfoDisplay(bool firstrun) {
  static const char* const labels[] = { "WLAN", "Signal", "IP-Adresse", "Name", "MAC", "CCU", "Version" };
  const uint8_t rows = sizeof(labels) / sizeof(labels[0]);
  static String shown[rows];
  static unsigned long lastMillis = 0;

  if (firstrun) {
    infoShownMillis = millis();
    tft.fillScreen(ILI9341_BLACK);
    tft.fillRect(0, 0, tft.width(), 32, COLOR_HEADER);
    u8g.setFont(u8g2_font_helvB14_tf);
    u8g.setForegroundColor(ILI9341_WHITE);
    u8g.setBackgroundColor(COLOR_HEADER);
    u8g.setCursor(10, 23);
    u8g.print("WLAN und Gerät");
    u8g.setBackgroundColor(ILI9341_BLACK);
    u8g.setFont(u8g2_font_helvR12_tf);
    u8g.setForegroundColor(COLOR_LABEL);
    for (uint8_t i = 0; i < rows; i++) {
      shown[i] = "";
      u8g.setCursor(10, 50 + i * 19);
      u8g.print(labels[i]);
      if (i) tft.drawFastHLine(10, 35 + i * 19, tft.width() - 20, COLOR_LINE);
    }
    drawInfoButtons();
  }

  if (!firstrun && millis() - lastMillis < 2000) return;
  lastMillis = millis();

  bool connected = WiFi.status() == WL_CONNECTED;
  int rssi = connected ? WiFi.RSSI() : 0;
  String values[rows] = {
    connected ? WiFi.SSID() : String("nicht verbunden"),
    connected ? String(rssi) + " dBm" : String("-"),
    connected ? WiFi.localIP().toString() : String("-"),
    NetConfig.hostname,
    WiFi.macAddress(),
    HomeMaticConfig.ccuIP,
    VERSION_UPPER "." VERSION_LOWER " (" __DATE__ ")"
  };
  if (values[1] != shown[1]) {
    tft.fillRect(tft.width() - 44, 4, 36, 24, COLOR_HEADER);
    drawSignalBars(tft.width() - 10, 26, rssi);
  }
  u8g.setFont(u8g2_font_helvB12_tf);
  for (uint8_t i = 0; i < rows; i++) {
    if (values[i] == shown[i]) continue;
    shown[i] = values[i];
    String text = values[i];
    while (text.length() > 0 && u8g.getUTF8Width(text.c_str()) > tft.width() - 118) text.remove(text.length() - 1);
    tft.fillRect(108, 36 + i * 19, tft.width() - 108, 18, ILI9341_BLACK);
    u8g.setForegroundColor(i == 0 && !connected ? ILI9341_RED : ILI9341_WHITE);
    u8g.setCursor(108, 50 + i * 19);
    u8g.print(text);
  }
}

// The setup portal needs port 80, so it only opens after a restart
void tapInfoButton(int16_t y) {
  if (millis() - infoShownMillis < INFO_LOCK_MS) return;
  bool setup = y < INFO_BUTTON2_TOP - 2;
  DPRINT(F("Restart requested on the display, setup portal: ")); DPRINTLN(setup ? "yes" : "no");
  drawButton(8, setup ? INFO_BUTTON_TOP : INFO_BUTTON2_TOP, tft.width() - 16, INFO_BUTTON_HEIGHT, COLOR_CANCEL, "Startet neu ...");
  if (setup) bootConfigMode(true);
  ESP.restart();
}

uint16_t getRssiForegroundColor(uint8_t type) {
  uint16_t fgColor = ILI9341_YELLOW;
  if (type == RSSITYPE_HMRF) fgColor = ILI9341_GREEN;
  else if (type == RSSITYPE_HMIP) fgColor = ILI9341_CYAN;
  return fgColor;
}

void showRSSI_TEXTDisplay(bool firstrun) {
  const uint8_t bar_height             = 220;
  const uint8_t bar_start_x            = 34;
  const uint8_t bar_width              = 20;
  const int8_t  rssi_min               = -120;
  const int8_t  rssi_max               =  -20;
  static int8_t last_rssi              = 128;
  static int8_t peak                   = -128;
  static int8_t last_peak              = 0;
  static unsigned long peak_set_millis = 0;
  static uint16_t peakFgCol            = ILI9341_BLACK;


  if (firstrun) {
    last_rssi = 128;
    peak = -128;
    last_peak = 0;
    peak_set_millis = millis();

    tft.fillRect(0, 0, tft.width(), tft.height(), ILI9341_BLACK);

    u8g.setFont(u8g2_font_helvB24_tf);
    u8g.setForegroundColor(ILI9341_WHITE);
    u8g.setCursor(102, 32);
    u8g.print("RSSI - Level");

    u8g.setFont(u8g2_font_helvB08_tr);
    u8g.setForegroundColor(ILI9341_WHITE);
    u8g.setCursor(2, 230);
    u8g.print(rssi_min);
    u8g.setCursor(8, 20);
    u8g.print(rssi_max);

    u8g.setFont(u8g2_font_helvB24_tr);
    tft.drawRoundRect(95, 70, 200, 100, 4, ILI9341_LIGHTGREY);
    tft.drawRoundRect(30, 6, 28, 228, 4, ILI9341_LIGHTGREY);
    u8g.setForegroundColor(ILI9341_WHITE);
    u8g.setCursor(190, 134);
    u8g.print("dBm");

    //print Peak-Source label
    u8g.setFont(u8g2_font_helvB14_tf);
    u8g.setForegroundColor(ILI9341_WHITE);
    const char * peak_source_caption = "Peak Source:";
    u8g.setCursor(95 + (100 - (u8g.getUTF8Width(peak_source_caption) / 2)), 200);
    u8g.print(peak_source_caption);

    last_rssi = 1;
  }

  if (last_rssi != RSSILogTable[0].rssi) {
    u8g.setFont(u8g2_font_helvB24_tr);

    uint8_t minus_width = u8g.getUTF8Width("-");

    int8_t rssi = RSSILogTable[0].rssi;
    if (rssi < rssi_min) rssi = rssi_min;
    if (rssi > rssi_max) rssi = rssi_max;

    uint16_t fgCol = getRssiForegroundColor(RSSILogTable[0].type);

    u8g.setForegroundColor(ILI9341_BLACK);
    u8g.setCursor(131 - (last_rssi < -99 ? minus_width : 0), 134);
    u8g.print(last_rssi);

    u8g.setForegroundColor(fgCol);
    u8g.setCursor(131 - (RSSILogTable[0].rssi < -99 ? minus_width : 0) , 134);
    u8g.print(RSSILogTable[0].rssi);

    uint8_t h = map(rssi, rssi_min, rssi_max, 0, bar_height);
    tft.fillRect(bar_start_x, 10, bar_width, bar_height, ILI9341_BLACK);
    tft.fillRect(bar_start_x, bar_height - h + 4, bar_width, h, fgCol);

    //ccbool rssiPeakHoldNoiseFloorOnly =  digitalRead(RSSI_PEAK_HOLD_MODE_PIN) == LOW;
    bool rssiPeakHoldNoiseFloorOnly = false;

    if (rssiPeakHoldNoiseFloorOnly) {
      if (RSSILogTable[0].type == RSSITYPE_NONE) {
        peak = _max(peak, RSSILogTable[0].rssi);
      }
    } else {
      peak = _max(peak, RSSILogTable[0].rssi);
    }

    uint8_t peak_h = map(peak, rssi_min, rssi_max, 0, bar_height);

    if (last_peak != peak) {
      //print rssi peak cause

      u8g.setFont(u8g2_font_helvB14_tf);

      peakFgCol = getRssiForegroundColor(RSSILogTable[0].type);
      u8g.setForegroundColor(peakFgCol);

      uint8_t peak_source_left = 95 + (100 - (u8g.getUTF8Width(getSerialFromAddress(RSSILogTable[0].from).c_str()) / 2));
      u8g.setCursor(peak_source_left, 220);
      tft.fillRect(95, 200, tft.width() - 95, 25, ILI9341_BLACK);
      u8g.print(getSerialFromAddress(RSSILogTable[0].from));

      //print peak value right to the bar
      tft.fillRect(60, 10, 30, bar_height, ILI9341_BLACK);
      u8g.setFont(u8g2_font_helvB08_tr);
      u8g.setForegroundColor(peakFgCol);
      u8g.setCursor(60, bar_height - peak_h + 8);
      u8g.print(peak);
    }

    if (peak > last_peak) peak_set_millis = millis();

    if (peak > rssi_min) tft.drawLine(bar_start_x, bar_height - peak_h + 4, bar_start_x + bar_width - 1, bar_height - peak_h + 4, peakFgCol);

    if (millis() - peak_set_millis > RSSI_PEAK_HOLD_MILLIS) {
      peak = -128;
      peak_set_millis = millis();
    }

    last_rssi = RSSILogTable[0].rssi;
    last_peak = peak;
  }
}

void showRSSI_GRAPHICDisplay(bool firstrun) {
  const uint8_t bar_height        = 229;
  const uint8_t bar_start_x       = 32;
  const int8_t  rssi_min          = -120;
  const int8_t  rssi_max          = -20;
  static bool last_rssiValueAdded = true;
  static int8_t last_rssi         = 128;

  uint8_t bar_width = RSSIConfig.histogramBarWidth;
  static uint8_t last_bar_width = 0;

  if (last_bar_width != bar_width) firstrun = true;

  if (firstrun) {
    tft.fillRect(0, 0, tft.width(), tft.height(), ILI9341_BLACK);
    tft.drawLine(30, 1, 30, 240, ILI9341_WHITE);

    u8g.setFont(u8g2_font_6x10_tr);
    u8g.setForegroundColor(ILI9341_WHITE);
    u8g.setCursor(2, 226);
    u8g.print(rssi_min);
    u8g.setCursor(8, 10);
    u8g.print(rssi_max);

    for (uint8_t i = 0; i < 10; i++)
      tft.drawLine(26, i * 22 + 15, 30, i * 22 + 15, ILI9341_WHITE);

    tft.drawLine(0, 230, 320, 230, ILI9341_WHITE);
  }

  if (last_rssiValueAdded != rssiValueAdded) {
    for (uint8_t i = 0; i < (tft.width() - bar_start_x)  / (bar_width + 1); i++) {
      int8_t rssi = RSSILogTable[i].rssi;
      if (i >= RSSILogTable.count() || rssi < rssi_min) rssi = rssi_min;
      if (rssi > rssi_max) rssi = rssi_max;

      uint8_t h = map(rssi, rssi_min, rssi_max, 0, bar_height);

      tft.fillRect(bar_start_x + (i * (bar_width + 1)), 0, bar_width, bar_height, ILI9341_BLACK);
      tft.fillRect(bar_start_x + (i * (bar_width + 1)), bar_height - h, bar_width, h, getRssiForegroundColor(RSSILogTable[i].type));
    }

    u8g.setForegroundColor(ILI9341_BLACK);
    u8g.setCursor(2, 118);
    u8g.print(last_rssi);

    u8g.setForegroundColor(getRssiForegroundColor(RSSILogTable[0].type));
    u8g.setCursor(2, 118);
    u8g.print(RSSILogTable[0].rssi);

    last_rssi = RSSILogTable[0].rssi;
  }
  last_rssiValueAdded = rssiValueAdded;
  last_bar_width = bar_width;
}

// Escapes a value for the WiFi QR code
String qrEscape(const String &in) {
  String out;
  for (char c : in) {
    if (strchr("\\;,:\"", c)) out += '\\';
    out += c;
  }
  return out;
}

// White square at 5,42 with the code in the middle
void drawQrCode(esp_qrcode_handle_t code) {
  const int16_t area = 156;
  int size = esp_qrcode_get_size(code);
  int16_t dot = area / (size + 4);
  int16_t border = (area - dot * size) / 2;
  tft.fillRect(5, 42, area, area, ILI9341_WHITE);
  for (int y = 0; y < size; y++) {
    for (int x = 0; x < size; x++) {
      if (esp_qrcode_get_module(code, x, y)) tft.fillRect(5 + border + x * dot, 42 + border + y * dot, dot, dot, ILI9341_BLACK);
    }
  }
}

void showAPModeDisplay() {
  String ssid = wifiSetup.config().hostname + "-Setup";
  String password = wifiSetup.param("appw");

  tft.fillRect(0, 0, tft.width(), tft.height(), ILI9341_BLACK);
  u8g.setFont(u8g2_font_helvB24_tf);
  u8g.setForegroundColor(ILI9341_RED);
  u8g.setCursor(5, 32);
  u8g.print("AP-Modus");
  u8g.setForegroundColor(ILI9341_WHITE);

  // Scanning it joins the setup AP, then the phone opens the setup page itself. The text stays if the code fails.
  String wifi = "WIFI:T:WPA;S:" + qrEscape(ssid) + ";P:" + qrEscape(password) + ";;";
  esp_qrcode_config_t cfg = {};
  cfg.display_func = drawQrCode;
  cfg.max_qrcode_version = 10;
  cfg.qrcode_ecc_level = ESP_QRCODE_ECC_LOW;
  if (esp_qrcode_generate(&cfg, wifi.c_str()) != ESP_OK) DPRINTLN(F("QR code failed"));

  u8g.setFont(u8g2_font_7x13_mr);
  u8g.setCursor(172, 65);  u8g.print("QR-Code scannen,");
  u8g.setCursor(172, 82);  u8g.print("dann oeffnet sich");
  u8g.setCursor(172, 99);  u8g.print("die Einrichtung.");
  u8g.setCursor(172, 125); u8g.print("Falls nicht:");
  u8g.setCursor(172, 142); u8g.print(WifiSetupClass::portalUrl());
  drawButton(AP_BUTTON_LEFT, AP_BUTTON_TOP, tft.width() - AP_BUTTON_LEFT - 8, 38, COLOR_CANCEL, "Abbrechen");
  u8g.setFont(u8g2_font_7x13_mr);

  u8g.setCursor(5, 216);   u8g.print("WLAN:     " + ssid);
  u8g.setCursor(5, 233);   u8g.print("Passwort: " + password);
}
#endif
#endif
