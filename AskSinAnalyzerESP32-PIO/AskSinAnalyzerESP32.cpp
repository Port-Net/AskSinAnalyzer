//- -----------------------------------------------------------------------------------------------------------------------
// AskSinAnalyzer
// 2016-10-31 papa Creative Commons - http://creativecommons.org/licenses/by-nc-sa/3.0/de/
// 2019-06-01 jp112sdl Creative Commons - http://creativecommons.org/licenses/by-nc-sa/3.0/de/
// 2019-06-01 stan23 Creative Commons - http://creativecommons.org/licenses/by-nc-sa/3.0/de/
// 2019-06-01 psi-4ward Creative Commons - http://creativecommons.org/licenses/by-nc-sa/3.0/de/
//- -----------------------------------------------------------------------------------------------------------------------
#include <Arduino.h>

//#define USE_DISPLAY
const String CCU_SV_DEVLIST = "AskSinAnalyzerDevList";  //name of the used system variable on the CCU containing the device list
const String CCU_SV_ALARM   = "AskSinAnalyzerAlarm";  //name of the used system variable on the CCU for alarms
// #define NDEBUG //No DEBUG -> no output
#define VDEBUG //Verbose DEBUG -> more output

//#include <sstream>
//#include <iomanip>
#include <map>
#include "soc/soc.h"
#include "soc/rtc_cntl_reg.h"
#include "Debug.h"
#include <Preferences.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <ESPAsyncWebServer.h>
#include <HTTPUpdate.h>
#include <ESPmDNS.h>
#include <ArduinoOTA.h>
#include <TimeLib.h>
#include <ArduinoJson.h>
#include <WiFiUdp.h>
#include <Syslog.h>
#include <FS.h>
#include <SPIFFS.h>
#include <SD.h>
#include <Wire.h>
#ifdef USE_DISPLAY
#define HAS_DISPLAY 1
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include <U8g2_for_Adafruit_GFX.h>
#include <XPT2046_Touchscreen.h>
#else
#define HAS_DISPLAY 0
#endif
#include "RingBuffer.h"
#include <esp_heap_caps.h>
#include <esp_memory_utils.h>
#include <memory>

#define VERSION_UPPER "3"
#define VERSION_LOWER "8"

//Pin definitions for external switches
#define START_WIFIMANAGER_PIN    32 //LOW = on boot: start wifimanager, on run: switch between tft screens
#ifndef USE_TOUCH
#define SHOW_DISPLAY_LINES_PIN   13 //LOW = show lines between rows
#define SHOW_DISPLAY_DETAILS_PIN 12 //LOW = show detailed information on display, HIGH = show only main infos
#define RSSI_PEAK_HOLD_MODE_PIN   4 //LOW = show peak line only for noisefloor, HIGH = show also for hm(ip) messages
#define ONLINE_MODE_PIN          14 //LOW = enable WIFI
#endif
//Pin definition for LED
#define AP_MODE_LED_PIN          33

//cc#define SD_CS                    27

//Pin definitions for serial connection to AskSinSniffer
#define EXTSERIALTX_PIN          17
#define EXTSERIALRX_PIN          16
#define EXTSERIALBAUDRATE        57600

#ifdef USE_DISPLAY
#define TFT_LED                  15
#define TFT_CS                    5
#define TFT_RST                  22
#define TFT_DC                    4
Adafruit_ILI9341 tft = Adafruit_ILI9341(TFT_CS, TFT_DC, TFT_RST);
U8G2_FOR_ADAFRUIT_GFX u8g;

#define DISPLAY_LOG_LINE_HEIGHT  15
#define DISPLAY_LOG_OFFSET_TOP   27
enum Screens { TELEGRAM_LIST, RSSI_TEXT, RSSI_GRAPHIC, INFO, AP_SCREEN };
uint8_t currentScreen = TELEGRAM_LIST;
bool screenChanged = true;
uint16_t currentCircleColor = ILI9341_RED;
#ifdef USE_TOUCH
#define TOUCH_CS                 14
XPT2046_Touchscreen ts(TOUCH_CS);
// Last touch in display pixels, also in /getConfig to check the alignment of the touch panel
int16_t touchX = -1;
int16_t touchY = -1;
#endif
#endif

#define CSV_HEADER                  "num;time;rssi;fromaddress;from;toaddress;to;len;cnt;typ;flags;msg;"

#define IPSIZE                16
#define VARIABLESIZE          255
#define CCUSIZE               64 // IP or hostname
#define DEFAULT_NTP_SERVER    "pool.ntp.org"
#define DEFAULT_HOSTNAME      "AskSinAnalyzer"

#define RSSI_PEAK_HOLD_MILLIS 30000 //30 seconds peak hold on rssi text screen

struct _NetConfig {
  char ip[IPSIZE]             = "0.0.0.0";
  char netmask[IPSIZE]        = "0.0.0.0";
  char gw[IPSIZE]             = "0.0.0.0";
  char hostname[VARIABLESIZE] = DEFAULT_HOSTNAME;
  char ntp[VARIABLESIZE]      = DEFAULT_NTP_SERVER;
} NetConfig;

enum BackendTypes { BT_CCU, BT_OTHER };
struct _HomeMaticConfig {
  char ccuIP[CCUSIZE]           = "";
  uint8_t backendType           = BT_CCU;
  bool CCUuseHTTPS              = false;
  char backendUrl[VARIABLESIZE] = "";
} HomeMaticConfig;

struct _RSSIConfig {
  uint8_t histogramBarWidth = 5;
  int8_t  alarmThreshold    = 0;
  uint8_t alarmCount        = 0;
} RSSIConfig;

struct _DisplayConfig {
  bool showDisplayDetails = false;
  bool showDisplayLines = false;
} DisplayConfig;

#define MAX_LOG_ENTRIES      51
#define MAX_DC_ENTRIES      3000
#define MAX_RSSILOG_ENTRIES 255
#define SIZE_ADDRESS       (6+1)    // address has 6 chars
#define SIZE_SERIAL        (10+1)   // serial has 10 chars
#define SIZE_TYPE            32
#define SIZE_FLAGS           32
#define SIZE_MSG             128

struct _LogTable {
  uint32_t lognumber                  = 0;
  uint32_t time                       = 0; // not time_t: 64 bit since IDF 5
  uint32_t from                       = 0;
  uint32_t to                         = 0;
  int      rssi                       = -255;
  uint8_t  len                        = 0;
  uint8_t  cnt                        = 0;
  uint8_t  typ                        = 0x00;
  uint8_t  flags                      = 0x00;
  char     msg        [SIZE_MSG];
};
RingStack<_LogTable,MAX_LOG_ENTRIES> LogTable;

struct _DcTable {
  uint32_t time                       = 0; // not time_t: 64 bit since IDF 5
  uint32_t from                       = 0;
  uint32_t to                         = 0;
  uint8_t  len                        = 0;
};

// Same as RingStack, but in the part of the IRAM that the program does not use. That memory can only be accessed in whole
// 32 bit words, so it is lost for everything else, and the normal RAM is scarce with core 4. An entry is packed into
// three words; volatile keeps the compiler from reading single bytes. Falls back to normal RAM.
class DcRing {
  volatile uint32_t* _words = nullptr;
  int      _newest = 0;
  int      _count  = 0;
  uint32_t _total  = 0;

public:
  bool begin () {
    if (!_words) _words = (volatile uint32_t*)heap_caps_malloc(MAX_DC_ENTRIES * 3 * sizeof(uint32_t), MALLOC_CAP_32BIT);
    return _words != nullptr;
  }
  bool inIram () const { return esp_ptr_in_iram((const void*)_words); }
  int count () const { return _count; }
  uint32_t total () const { return _total; }

  void add (const _DcTable& entry) {
    int newest = (_newest + MAX_DC_ENTRIES - 1) % MAX_DC_ENTRIES;
    volatile uint32_t* w = _words + newest * 3;
    w[0] = entry.time;
    w[1] = (entry.from << 8) | entry.len;
    w[2] = entry.to;
    _newest = newest;
    if (_count < MAX_DC_ENTRIES) _count++;
    _total++;
  }
  void pop () { if (_count) _count--; }

  // 0 = newest
  _DcTable operator [] (int index) const {
    _DcTable entry;
    if (index < 0 || index >= _count) return entry;
    volatile uint32_t* w = _words + ((_newest + index) % MAX_DC_ENTRIES) * 3;
    uint32_t fromLen = w[1];
    entry.time = w[0];
    entry.from = fromLen >> 8;
    entry.len  = fromLen & 0xff;
    entry.to   = w[2];
    return entry;
  }
} DcTable;

uint16_t   logLengthDisplay           = 0;

enum RssiTypes { RSSITYPE_NONE, RSSITYPE_HMRF, RSSITYPE_HMIP };
struct _RSSILogTable {
  uint32_t time                       = 0; // not time_t: 64 bit since IDF 5
  int      rssi                       = -255;
  uint32_t from                       = 0;
  uint8_t  type                       = RSSITYPE_NONE;
};
RingStack<_RSSILogTable,MAX_RSSILOG_ENTRIES> RSSILogTable;
bool       rssiValueAdded                 = false;
bool       rssiAlarmTriggered             = false;

struct _SerialBuffer {
  String   Msg            = "";
  uint32_t t              = 0;
} SerialBuffer[255];
uint8_t  msgBufferCount = 0;

JsonArray devices;

uint32_t allCount              = 0;
unsigned long lastDebugMillis  = 0;
bool     updating              = false;
bool     formatfs              = false;
bool     isOnline              = false;
bool     timeOK                = false;
bool     SPIFFSAvailable       = false;
bool     sdAvailable           = false;
bool     startWifiManager      = false;
bool     ONLINE_MODE           = false;
bool     RESOLVE_ADDRESS       = true;
bool     msgBufferProcessing   = true;
uint8_t  DISPLAY_LOG_LINES     = 15;
time_t   bootTime              = 0;
//String   updateUrl             = "https://raw.githubusercontent.com/jp112sdl/AskSinAnalyzer/master/ota/AskSinAnalyzerESP32.bin";
String   updateUrl             = "http://homecenter.int.port-net.de/ota/AskSinAnalyzerESP32.bin";

Syslog Logger;

// Absturz-Rekorder: der Panic-Handler legt Ursache, Task und Backtrace im RTC-Speicher ab,
// der einen Software-Neustart uebersteht. /getConfig liefert sie nach dem Neustart aus
// (panic_*); die Adressen lassen sich mit xtensa-esp32-elf-addr2line und firmware.elf aufloesen.
#include <esp_system.h>
#define PANIC_MAGIC 0x5A5A4321UL
#define PANIC_BT_DEPTH 16
RTC_NOINIT_ATTR uint32_t panicMagic;
RTC_NOINIT_ATTR int32_t  panicCore;
RTC_NOINIT_ATTR uint32_t panicAddr;
RTC_NOINIT_ATTR char     panicReason[48];
RTC_NOINIT_ATTR char     panicTask[16];
RTC_NOINIT_ATTR uint32_t panicBt[PANIC_BT_DEPTH];
bool     panicPrevValid = false;
int32_t  panicPrevCore = -1;
uint32_t panicPrevAddr = 0;
char     panicPrevReason[48] = "";
char     panicPrevTask[16] = "";
uint32_t panicPrevBt[PANIC_BT_DEPTH] = {0};

void IRAM_ATTR recordPanic(arduino_panic_info_t *info, void *) {
  panicMagic = 0;
  panicCore = info->core;
  panicAddr = (uint32_t)info->pc;
  uint8_t i = 0;
  if (info->reason) for (; i < sizeof(panicReason) - 1 && info->reason[i]; i++) panicReason[i] = info->reason[i];
  panicReason[i] = 0;
  panicTask[0] = 0;
  TaskHandle_t t = xTaskGetCurrentTaskHandleForCore(info->core);
  if (t) {
    const char *n = pcTaskGetName(t);
    for (i = 0; n && i < sizeof(panicTask) - 1 && n[i]; i++) panicTask[i] = n[i];
    panicTask[i] = 0;
  }
  for (i = 0; i < PANIC_BT_DEPTH; i++) panicBt[i] = i < info->backtrace_len ? info->backtrace[i] : 0;
  panicMagic = PANIC_MAGIC;
}

void loadPanicRecord() {
  if (panicMagic == PANIC_MAGIC && esp_reset_reason() == ESP_RST_PANIC) {
    panicPrevValid = true;
    panicPrevCore = panicCore;
    panicPrevAddr = panicAddr;
    panicReason[sizeof(panicReason) - 1] = 0; strncpy(panicPrevReason, panicReason, sizeof(panicPrevReason) - 1);
    panicTask[sizeof(panicTask) - 1] = 0;     strncpy(panicPrevTask, panicTask, sizeof(panicPrevTask) - 1);
    memcpy(panicPrevBt, panicBt, sizeof(panicPrevBt));
  }
  panicMagic = 0;
  set_arduino_panic_handler(recordPanic, NULL);
}

#include "Config.h"
#include "NTP.h"
#include "Helper.h"
#include "Display.h"
#include "File.h"
#include "Web.h"
#include "WManager.h"
#include "SerialIn.h"



// Everything that needs the WiFi. Called once, as soon as it is connected and the setup portal is closed.
void startServices() {
  servicesStarted = true;
  isOnline = true;
  bool mdns_ok = initmDNS();
  DPRINT(F("- INIT MDNS DONE. STATUS: ")); DPRINTLN(mdns_ok == true ? "OK" : "FAIL");
  timeOK = doNTPinit();
  bootTime = timeOK ? now() : 0;
  DPRINT(F("- INIT NTP DONE.          NTP IS "));   DPRINTLN(timeOK ? "AVAILABLE (" + getDatum(now()) + " " + getUhrzeit(now()) + ")" : "NOT AVAILABLE");

  ArduinoOTA.setHostname(NetConfig.hostname);
  ArduinoOTA.onStart([]() {
    String type;
    if (ArduinoOTA.getCommand() == U_FLASH)
      type = "sketch";
    else // U_SPIFFS
      type = "filesystem";
    // NOTE: if updating SPIFFS this would be the place to unmount SPIFFS using SPIFFS.end()
    Serial.println("Debug: Start updating " + type);
  });
  ArduinoOTA.onEnd([]() {
    Serial.println("\nDebug: End");
  });
  ArduinoOTA.onProgress([](unsigned int progress, unsigned int total) {
    Serial.printf("Debug: Progress: %u%%\r", (progress / (total / 100)));
  });
  ArduinoOTA.onError([](ota_error_t error) {
    Serial.printf("Debug: Error[%u]: ", error);
    if (error == OTA_AUTH_ERROR) Serial.println("Auth Failed");
    else if (error == OTA_BEGIN_ERROR) Serial.println("Begin Failed");
    else if (error == OTA_CONNECT_ERROR) Serial.println("Connect Failed");
    else if (error == OTA_RECEIVE_ERROR) Serial.println("Receive Failed");
    else if (error == OTA_END_ERROR) Serial.println("End Failed");
  }); 
  ArduinoOTA.begin();
  DPRINTLN(F("- INIT OTA DONE."));

  initWebServer();
  DPRINTLN(F("- INIT WEBSERVER DONE."));
  createJSONDevList(fetchAskSinAnalyzerDevList());
  Logger.begin("192.168.1.210", 514, SYSLOG_LEVEL_ALL);
  Logger.setLevel(SYSLOG_LEVEL_ALL);
  DPRINTLN(F("DONE"));
}

void setup() {
  bool tablesOk = DcTable.begin() && LogTable.begin() && RSSILogTable.begin(); // biggest first
  wifiSetup.checkBootCount(); // before everything slow: 3 quick power-ons open the setup portal
  loadPanicRecord();
  WRITE_PERI_REG(RTC_CNTL_BROWN_OUT_REG, 0); // disable brownout detection
  DINIT(115200, F("\nASKSINANALYZER ESP32 " VERSION_UPPER "." VERSION_LOWER " (" __DATE__ " " __TIME__ ")\n--------------------------------"));
  DPRINT(F("- DcTable is in ")); DPRINTLN(DcTable.inIram() ? "IRAM" : "DRAM");
  if (!tablesOk) {
    DPRINTLN(F("Not enough memory for the log tables. Restarting."));
    delay(5000);
    ESP.restart();
  }
  //ccpinMode(SD_CS, OUTPUT);
  Serial1.setRxBufferSize(2048); // only works before begin()
  Serial1.begin(EXTSERIALBAUDRATE, SERIAL_8N1, EXTSERIALRX_PIN, EXTSERIALTX_PIN);

  pinMode(START_WIFIMANAGER_PIN, INPUT_PULLUP);
  #ifndef USE_TOUCH
  pinMode(SHOW_DISPLAY_LINES_PIN, INPUT_PULLUP);
  pinMode(SHOW_DISPLAY_DETAILS_PIN, INPUT_PULLUP);
  pinMode(RSSI_PEAK_HOLD_MODE_PIN, INPUT_PULLUP);
  pinMode(ONLINE_MODE_PIN, INPUT_PULLDOWN);
  ONLINE_MODE = digitalRead(ONLINE_MODE_PIN) == LOW;
  #else
  ONLINE_MODE = true;
  #endif
  pinMode(AP_MODE_LED_PIN, OUTPUT);

  DPRINT(F("- INIT ONLINE_MODE (")); DPRINTLN(ONLINE_MODE == true ? "Enabled)" : "Disabled)");

#ifdef USE_SD
  sdAvailable = SdInit();
  DPRINT(F("- INIT SD CARD DONE. SD CARD IS ")); DPRINTLN(sdAvailable ? "AVAILABLE" : "NOT AVAILABLE");
#endif

  SPIFFSAvailable = initSPIFFS();
  DPRINT(F("- INIT SPIFFS  DONE. SPIFFS  IS ")); DPRINTLN(SPIFFSAvailable ? "AVAILABLE" : "NOT AVAILABLE");
  initSessionLogOnSPIFFS();

#ifdef USE_DISPLAY
  initTFT();
  ts.begin();
  ts.setRotation(1); // the panel is mounted upside down compared to the display (rotation 3)
#endif

  if (ONLINE_MODE) {
    loadSystemConfig();

    DPRINTLN(F("- Config-Modus durch bootConfigMode aktivieren? "));
    if (bootConfigMode() == true) {
      bootConfigMode(false);
      startWifiManager = true;
      DPRINTLN(F(" -> bootConfigMode aktiviert, starte Config-Modus"));
    } else {
      DPRINTLN(F(" -> bootConfigMode existiert NICHT"));
    }

    startWifiManager |= (digitalRead(START_WIFIMANAGER_PIN) == LOW);
    RESOLVE_ADDRESS = (isNotEmpty(HomeMaticConfig.ccuIP) || isNotEmpty(HomeMaticConfig.backendUrl));
    DPRINT(F("- RESOLVE_ADDRESS is")); DPRINT(RESOLVE_ADDRESS ? " " : " NOT "); DPRINTLN(F("active!"));
    
    isOnline = doWifiConnect();
    DPRINT(F("- INIT WIFI CONNECT DONE. WIFI IS ")); DPRINTLN(isOnline ? "AVAILABLE" : "NOT AVAILABLE");
    if (isOnline) startServices();
  }

#ifdef USE_DISPLAY
  drawStatusCircle(ILI9341_GREEN);
#endif
  DPRINTLN(F("- INIT COMPLETE.\n--------------------------------"));
}

void loop() {

  //if(isOnline) {
    ArduinoOTA.handle();
  //}
  if (millis() - lastDebugMillis > 2000) {
    lastDebugMillis = millis();
    //DPRINT(F("Free Heap Size: ")); DDECLN(ESP.getFreeHeap());
  }

  if (ONLINE_MODE) {
    handleWifi();
    checkUpdate(updateUrl);
  }

  if (msgBufferProcessing == true && updating == false) {
    if (formatfs) {
      DPRINT(F("Formatting SPIFFS... "));
      formatfs = false;
      disableLoopWDT();
      WiFi.disconnect();
      SPIFFS.format();
      initSessionLogOnSPIFFS();
      enableLoopWDT();
      DPRINTLN(F("DONE"));
    }

    receiveMessages();

    if (msgBufferCount > 0) {
      for (uint8_t b = 0; b < msgBufferCount; b++) {
        bool isTelegram = fillLogTable(SerialBuffer[b], b);
        if (isTelegram && logLengthDisplay < DISPLAY_LOG_LINES) logLengthDisplay++;
      }
      msgBufferCount = 0;
    }

#ifdef USE_DISPLAY

    static uint32_t last_allCount = 0;

    static bool last_pinstate = HIGH;
    static bool wastouched = false;
    static unsigned long lastTouchMillis = 0;

    //check for button press and set screen
    if (ts.touched()) {
      lastTouchMillis = millis();
      if (!wastouched) {
        wastouched = true;
        TS_Point p = ts.getPoint();
        touchX = constrain(map(p.x, 200, 3900, 0, tft.width()), 0, tft.width() - 1);
        touchY = constrain(map(p.y, 200, 3900, 0, tft.height()), 0, tft.height() - 1);
        DPRINT(F("Touch at ")); DPRINT(touchX); DPRINT(F(":")); DPRINTLN(touchY);
        uint8_t oldScreen = currentScreen;
        switch (currentScreen) {
          case TELEGRAM_LIST:
            currentScreen = RSSI_TEXT;
            break;
          case RSSI_TEXT:
            currentScreen = RSSI_GRAPHIC;
            break;
          case RSSI_GRAPHIC:
            currentScreen = ONLINE_MODE ? INFO : TELEGRAM_LIST;
            break;
          case INFO:
            if (touchY >= INFO_BUTTON_TOP - 2) tapInfoButton(touchY);
            else currentScreen = TELEGRAM_LIST;
            break;
          case AP_SCREEN:
            // the QR code stays until the portal closes
            if (touchY >= AP_BUTTON_TOP - 6) {
              DPRINTLN(F("Setup cancelled on the display. Restarting."));
              ESP.restart();
            }
            break;
        }
        if (currentScreen != oldScreen) screenChanged = true;
      }
    } else if (millis() - lastTouchMillis > 80) { //debounce
      wastouched = false;
    }
    if (digitalRead(START_WIFIMANAGER_PIN) == LOW && last_pinstate == HIGH) {
      delay(100); //debounce
      last_pinstate = LOW;
      DPRINT(F("SWITCH SCREEN TO "));
      switch (currentScreen) {
        case TELEGRAM_LIST:
          currentScreen = RSSI_TEXT;
          DPRINTLN(F("RSSI_TEXT"));
          break;
        case RSSI_TEXT:
          currentScreen = RSSI_GRAPHIC;
          DPRINTLN(F("RSSI_GRAPHIC"));
          break;
        case RSSI_GRAPHIC:
          currentScreen = ONLINE_MODE ? INFO : TELEGRAM_LIST;
          DPRINTLN(F(ONLINE_MODE ? "INFO" : "TELEGRAM_LIST"));
          break;
        case INFO:
        case AP_SCREEN:
          currentScreen = TELEGRAM_LIST;
          DPRINTLN(F("TELEGRAM_LIST"));
          break;
      }
      screenChanged = true;
    } else if (digitalRead(START_WIFIMANAGER_PIN) == HIGH) {
      last_pinstate = HIGH;
    }

    //show selected screen
    switch (currentScreen) {
      case TELEGRAM_LIST:
        if (screenChanged) refreshDisplayLog(true);
        if (allCount != last_allCount) {
          refreshDisplayLog(false);
        }
        break;
      case RSSI_TEXT:
        showRSSI_TEXTDisplay(screenChanged);
        break;
      case RSSI_GRAPHIC:
        showRSSI_GRAPHICDisplay(screenChanged);
        break;
      case INFO:
        showInfoDisplay(screenChanged);
        break;
      case AP_SCREEN:
        if (screenChanged) showAPModeDisplay();
        break;
    }

    screenChanged = false;
    last_allCount = allCount;
#endif
  }
}
