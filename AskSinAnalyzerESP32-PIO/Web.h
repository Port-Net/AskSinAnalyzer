//- -----------------------------------------------------------------------------------------------------------------------
// AskSinAnalyzer
// 2019-06-01 jp112sdl Creative Commons - http://creativecommons.org/licenses/by-nc-sa/3.0/de/
// 2019-06-01 psi-4ward Creative Commons - http://creativecommons.org/licenses/by-nc-sa/3.0/de/
//- -----------------------------------------------------------------------------------------------------------------------
//AsyncTCP Commit [ff5c8b2]01db9cf9cea0d62e42d6c1a62dbd4b53d 22.06.2019

#ifndef __WEB__H_
#define __WEB__H_

#include "Web_HTML.h"

AsyncWebServer webServer(80);
AsyncWebSocket ws("/ws");
#define MAX_WSCLIENTS 3
AsyncWebSocketClient * wsClients[MAX_WSCLIENTS] = {NULL};

void writeLogEntryToWebSocket(const _LogTable &lt) {
  for (AsyncWebSocketClient * wsClient : wsClients)  {
    if (wsClient != NULL) {
      String json = "{";
      json += "\"lognumber\": " + String(lt.lognumber) + ", ";
      json += "\"tstamp\": " + String(lt.time) + ", "; // time must be UTC
      json += "\"rssi\": " + String(lt.rssi) + ", ";
      String from = String(lt.from, 16);
      from.trim();
      json += "\"from\": \"" + from + "\", ";
      String to = String(lt.to, 16);
      to.trim();
      json += "\"to\": \"" + to + "\", ";
      json += "\"len\": " + String(lt.len) + ", ";
      json += "\"cnt\": " + String(lt.cnt) + ", ";
      String t = getTyp(lt.typ);
      t.trim();
      json += "\"typ\": \"" + t + "\", ";
      String fl = getFlags(lt.flags);
      fl.trim();
      json += "\"flags\": \"" + fl + "\", ";
      String msg = String(lt.msg);
      msg.trim();
      json += "\"msg\": \"" + msg + "\"";
      json += "}";
      wsClient->text(json);
    }
  }
}

void onWsEvent(AsyncWebSocket * server, AsyncWebSocketClient * client, AwsEventType type, void * arg, uint8_t *data, size_t len) {
  if (type == WS_EVT_CONNECT) {
    bool clientAdded = false;
    for (uint8_t i = 0; i < MAX_WSCLIENTS; i++) {
      if (wsClients[i] == NULL) {
        wsClients[i] = client;

        /*for (uint16_t l = 0; l < logLength; l++) {
          if ((int32_t)LogTable[l].lognumber > lognum && l < MAX_LOG_ENTRIES) {
            writeLogEntryToWebSocket(LogTable[logLength - l - 1]);
          }
          if (l == MAX_LOG_ENTRIES) break;
          }*/

        clientAdded = true;
        DPRINT(F("- wsClient Connect: ID ")); DDEC(client->id()); DPRINT(F(" from ")); DPRINTLN(client->remoteIP());
        break;
      }
    }
    if (!clientAdded) {
      client->close();
      DPRINTLN(F("- wsClient Connect: NO FREE SLOTS"));
    }
  } else if (type == WS_EVT_DISCONNECT) {
    for (uint8_t i = 0; i < MAX_WSCLIENTS; i++) {
      if (wsClients[i] != NULL && wsClients[i]->id() == client->id()) {
        wsClients[i] = NULL;
        DPRINT("- wsClient Disconnect ID "); DDECLN(client->id());
        break;
      }
    }
  } else if (type == WS_EVT_ERROR) {
    DPRINT(F("-wsClient Error ")); DPRINTLN((char*)data);
  } else if (type == WS_EVT_DATA) {
    AwsFrameInfo * info = (AwsFrameInfo*)arg;
    if (info->final && info->index == 0 && info->len == len) {
      DPRINT(F("WS_EVT_DATA: "));
      DPRINTLN((char*)data);
    }
  }
}

void setConfig(AsyncWebServerRequest *request) {
  DPRINTLN(F("- setConfig"));
  if (request->hasParam("ccuip", true)) {
    const AsyncWebParameter* p = request->getParam("ccuip", true);
    p->value().toCharArray(HomeMaticConfig.ccuIP, CCUSIZE, 0);
    DPRINT(F("  - ccuip: ")); DPRINTLN(HomeMaticConfig.ccuIP);
  }

  if (request->hasParam("backend", true)) {
    const AsyncWebParameter* p = request->getParam("backend", true);

    uint8_t val = atoi(p->value().c_str());
    if (val == BT_CCU || val ==  BT_OTHER) {
      HomeMaticConfig.backendType = val;
      DPRINT(F("  - backend: ")); DPRINTLN(HomeMaticConfig.backendType);
    } else {
      DPRINT(F("  - backend OUT OF RANGE : ")); DDEC(val);
    }
  }
 
  if (request->hasParam("ccuhttps", true)) {
    const AsyncWebParameter* p = request->getParam("ccuhttps", true);
    uint8_t val = atoi(p->value().c_str());
    if (val == 0 || val == 1) 
      HomeMaticConfig.CCUuseHTTPS = val;
    else
      DPRINT(F("  - CCUuseHTTPS OUT OF RANGE : ")); DDEC(val);
      
    DPRINT(F("  - ccuhttps: ")); DPRINTLN(HomeMaticConfig.CCUuseHTTPS);
  }

  if (request->hasParam("backendurl", true)) {
    const AsyncWebParameter* p = request->getParam("backendurl", true);
    p->value().toCharArray(HomeMaticConfig.backendUrl, VARIABLESIZE, 0);
    DPRINT(F("  - backend url: ")); DPRINTLN(HomeMaticConfig.backendUrl);
  }

  if (request->hasParam("ntp", true)) {
    const AsyncWebParameter* p = request->getParam("ntp", true);
    p->value().toCharArray(NetConfig.ntp, VARIABLESIZE, 0);
    DPRINT(F("  - ntp: ")); DPRINTLN(NetConfig.ntp);
  }

  if (request->hasParam("hostname", true)) {
    const AsyncWebParameter* p = request->getParam("hostname", true);
    if (p->value().length() > 0) p->value().toCharArray(NetConfig.hostname, 32, 0); // max. 31 chars
    DPRINT(F("  - hostname: ")); DPRINTLN(NetConfig.hostname);
  }

  if (request->hasParam("ip", true)) {
    const AsyncWebParameter* p = request->getParam("ip", true);
    p->value().toCharArray(NetConfig.ip, IPSIZE, 0);
    DPRINT(F("  - ip: ")); DPRINTLN(NetConfig.ip);
  }

  if (request->hasParam("netmask", true)) {
    const AsyncWebParameter* p = request->getParam("netmask", true);
    p->value().toCharArray(NetConfig.netmask, IPSIZE, 0);
    DPRINT(F("  - netmask: ")); DPRINTLN(NetConfig.netmask);
  }

  if (request->hasParam("gw", true)) {
    const AsyncWebParameter* p = request->getParam("gw", true);
    p->value().toCharArray(NetConfig.gw, IPSIZE, 0);
    DPRINT(F("  - gw: ")); DPRINTLN(NetConfig.gw);
  }

  if (request->hasParam("rssi_hbw", true)) {
    const AsyncWebParameter* p = request->getParam("rssi_hbw", true);
    uint8_t val = atoi(p->value().c_str());
    if (val > 0 && val <  64) {
      RSSIConfig.histogramBarWidth = val;
      DPRINT(F("  - rssi_hbw: ")); DPRINTLN(RSSIConfig.histogramBarWidth);
    } else {
      DPRINT(F("  - rssi_hbw OUT OF RANGE (0-63) : ")); DDEC(val);
    }
  }

  if (request->hasParam("rssi_alarmthreshold", true)) {
    if (HomeMaticConfig.backendType == BT_CCU) {
      const AsyncWebParameter* p = request->getParam("rssi_alarmthreshold", true);
      int8_t val = atoi(p->value().c_str());
      RSSIConfig.alarmThreshold = val;
      DPRINT(F("  - rssi_altrshld: ")); DPRINTLN(RSSIConfig.alarmThreshold);
    }
  }

  if (request->hasParam("rssi_alarmcount", true)) {
    if (HomeMaticConfig.backendType == BT_CCU) {
      const AsyncWebParameter* p = request->getParam("rssi_alarmcount", true);
      uint8_t val = atoi(p->value().c_str());
      RSSIConfig.alarmCount = val;
      DPRINT(F("  - rssi_alcnt: ")); DPRINTLN(RSSIConfig.alarmCount);
    }
  }

  DPRINTLN(F("- setConfig END"));

  bool ok = saveSystemConfig();

  String page = ok ? F("saveSystemConfig OK\n") : F("saveSystemConfig NOT OK\n");

  request->send(200, "text/plain", page);
}

#ifdef USE_SD
void listSD (AsyncWebServerRequest *request) {
  DPRINTLN(F("::: Web.h /listSD"));
  String json = "{";
  json += directoryContentFromSDAsJSON();
  json += "}";
  DPRINT(F("::: /listSD JSON: ")); DPRINTLN(json);
  request->send(200, "application/json", json);
}
#endif

void getConfig (AsyncWebServerRequest *request) {
  DPRINTLN(F("::: Web.h /getConfig"));
  bool staticipconfig = String(NetConfig.ip) != "0.0.0.0";
  String json = "{";
  json += "\"staticipconfig\":" + String(staticipconfig);
  json += ",";
  json += "\"ip\":\"" +  String(WiFi.localIP().toString()) + "\"";
  json += ",";
  json += "\"ntp\":\"" +  String(NetConfig.ntp) + "\"";
  json += ",";
  json += "\"hostname\":\"" +  String(NetConfig.hostname) + "\"";
  json += ",";
  json += "\"netmask\":\"" + String(WiFi.subnetMask().toString()) + "\"";
  json += ",";
  json += "\"gw\":\"" + String(WiFi.gatewayIP().toString()) + "\"";
  json += ",";
  json += "\"macaddress\":\"" + String(WiFi.macAddress()) + "\"";
  json += ",";
  json += "\"ccuip\":\"" + String(HomeMaticConfig.ccuIP) + "\"";
  json += ",";
  json += "\"ccuhttps\":" + String(HomeMaticConfig.CCUuseHTTPS);
  json += ",";
  json += "\"backend\":" + String(HomeMaticConfig.backendType);
  json += ",";
  json += "\"backendurl\":\"" + String(HomeMaticConfig.backendUrl) + "\"";
  json += ",";
  json += "\"resolve\":" + String(RESOLVE_ADDRESS);
  json += ",";
  json += "\"sdcardavailable\":" + String(sdAvailable);
  json += ",";
  #ifdef USE_SD
  json += "\"sdcardsizemb\":" + String(getSDCardSizeMB());
  json += ",";
  json += "\"sdcardtotalspacemb\":\"" + String(getSDCardTotalSpaceMB()) + "\"";
  json += ",";
  json += "\"sdcardusedspacemb\":\"" + String(getSDCardUsedSpaceMB()) + "\"";
  json += ",";
  #endif
  json += "\"spiffssizekb\":" + String(getSPIFFSSizeKB());
  json += ",";
  json += "\"spiffsusedkb\":" + String(getSPIFFSUsedKB());
  json += ",";
  json += "\"boottime\":" + String(bootTime); // time must be UTC
  json += ",";
  json += "\"display\":" + String(HAS_DISPLAY);
  json += ",";
  json += "\"rssi_hbw\":" + String(RSSIConfig.histogramBarWidth);
  json += ",";
  json += "\"rssi_alarmcount\":" + String(RSSIConfig.alarmCount);
  json += ",";
  json += "\"rssi_alarmthreshold\":" + String(RSSIConfig.alarmThreshold);
  json += ",";
  json += "\"version_upper\":" + String(VERSION_UPPER);
  json += ",";
  json += "\"version_lower\":" + String(VERSION_LOWER);
  // Grund des letzten Neustarts; nach einem Absturz Ursache, Task und Backtrace (siehe recordPanic)
  json += ",\"resetreason\":" + String((int)esp_reset_reason());
  json += ",\"uptime_s\":" + String(millis() / 1000);
  #if defined(USE_DISPLAY) && defined(USE_TOUCH)
  json += ",\"touch\":[" + String(touchX) + "," + String(touchY) + "]";
  #endif
  // only memory usable for data: the ESP.get...Heap() functions also count free IRAM
  json += ",\"freeheap\":" + String(heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
  json += ",\"minfreeheap\":" + String(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
  json += ",\"maxallocheap\":" + String(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
  if (panicPrevValid) {
    json += ",\"panic_reason\":\"" + String(panicPrevReason) + "\"";
    json += ",\"panic_task\":\"" + String(panicPrevTask) + "\"";
    json += ",\"panic_core\":" + String(panicPrevCore);
    json += ",\"panic_addr\":\"0x" + String(panicPrevAddr, HEX) + "\"";
    json += ",\"panic_bt\":\"";
    for (uint8_t i = 0; i < PANIC_BT_DEPTH && panicPrevBt[i]; i++) json += (i ? " 0x" : "0x") + String(panicPrevBt[i], HEX);
    json += "\"";
  }
  #ifdef USE_SD
  json += ",";
  json += directoryContentFromSDAsJSON();
  #endif
  json += "}";
  DPRINT(F("::: /getConfig JSON: ")); DPRINTLN(json);
  request->send(200, "application/json", json);
}

void getAskSinAnalyzerDevListJSON (AsyncWebServerRequest *request) {
  DPRINTLN(F("::: Web.h /getAskSinAnalyzerDevListJSON"));
  auto js = std::make_shared<String>(fetchAskSinAnalyzerDevList());
  if (js->length() > 0 && *js != "null" && *js != "ERROR") {
    String charset = (HomeMaticConfig.backendType == BT_CCU) ? "iso-8859-1" : "utf-8";
    createJSONDevList(*js);  //refresh local DevList
    //send DevList to Web without another copy
    request->send(request->beginResponse("application/json;charset=" + charset, js->length(), [js](uint8_t *buffer, size_t maxLen, size_t index) -> size_t {
      size_t n = std::min(maxLen, js->length() - index);
      memcpy(buffer, js->c_str() + index, n);
      return n;
    }));
  } else {
    DPRINTLN(F("-> E: no DevList"));
    request->send(422, "text/plain", "Fehler beim Abruf der SV");
  }
}

// Sends open + entries + close in pieces. As a whole these answers do not fit into the RAM reliably.
// nextEntry fills in the next entry and returns false if there is none left.
void sendList(AsyncWebServerRequest * request, const char *contentType, const char *open, const char *separator, const char *close,
              std::function<bool(String &entry)> nextEntry) {
  String pending = open;
  size_t sent = 0; // bytes of pending
  bool first = true;
  bool finished = false;
  request->send(request->beginChunkedResponse(contentType, [=](uint8_t *buffer, size_t maxLen, size_t) mutable -> size_t {
    size_t len = 0;
    while (len < maxLen) {
      if (sent == pending.length()) {
        if (finished) break;
        sent = 0;
        String entry;
        if (nextEntry(entry)) {
          pending = first ? "" : separator;
          pending += entry;
          first = false;
        } else {
          pending = close;
          finished = true;
        }
        continue;
      }
      size_t n = std::min(maxLen - len, pending.length() - sent);
      memcpy(buffer + len, pending.c_str() + sent, n);
      len += n;
      sent += n;
    }
    return len;
  }));
}

// Walks through a table from the newest to the oldest entry, also if entries are added meanwhile.
template <class TABLE, class ACCEPT, class FORMAT>
std::function<bool(String &)> tableEntries(TABLE &table, ACCEPT accept, FORMAT format) {
  uint32_t start = table.total();
  int next = 0;
  return [=, &table](String &out) mutable -> bool {
    while (true) {
      int index = next + (int)(table.total() - start);
      if (index >= table.count()) return false;
      next++;
      auto entry = table[index];
      if (!accept(entry)) continue;
      out = format(entry);
      return true;
    }
  };
}

void getRSSILog(AsyncWebServerRequest * request) {
  sendList(request, "application/json", "[", ",", "]",
    tableEntries(RSSILogTable, [](const _RSSILogTable &) { return true; }, createJSONFromRSSILogTableEntry));
}

void getDcLog(AsyncWebServerRequest * request) {
  uint32_t device = 0xffffffff;
  if (request->hasParam("device")) device = hexToDec(request->getParam("device")->value());
  sendList(request, "application/json", "[", ",", "]",
    tableEntries(DcTable, [device](const _DcTable &e) { return device == 0xffffffff || e.from == device; }, createJSONFromDcTableEntry));
}

void getDc(AsyncWebServerRequest * request) {
  AsyncResponseStream *response = request->beginResponseStream("application/json");
  uint32_t device = 0xffffffff;
  if (request->hasParam("device")) {
    //const AsyncWebParameter* p = request->getParam("device", true);
    const AsyncWebParameter* p = request->getParam("device");
    device = hexToDec(p->value());
  }
  response->print("[");
  int dcct = 0;
  for (int l = 0; l < _min(DcTable.count(), MAX_DC_ENTRIES); l++) {
    if((device != 0xffffffff) && (DcTable[l].from != device)) continue;
    dcct += DcTable[l].len;
  }
  response->print(dcct * 0.00225);

  response->print("]");
  request->send(response);
}

void getDcDevices(AsyncWebServerRequest * request) {
  AsyncResponseStream *response = request->beginResponseStream("application/json");
  response->print("[");
  bool first_line = true;
  if (request->hasParam("device")) {
    const AsyncWebParameter* p = request->getParam("device");
    uint32_t dev = hexToDec(p->value());
    std::map<uint32_t,uint32_t> dcct;
    std::map<uint32_t,uint32_t> pkt;
    for(int l = 0; l < DcTable.count(); ++l) {
      if(DcTable[l].from != dev) continue;
      dcct[DcTable[l].to] += DcTable[l].len;
      pkt[DcTable[l].to] += 1;
    }
    for(std::map<uint32_t,uint32_t>::const_iterator it = dcct.begin(); it != dcct.end(); ++it) {
      int dev_ = it->first;
      int dcct_ = it->second;
      int pkt_ = pkt[dev_];
      if(first_line) {
        first_line = false;
      } else {
        response->print(",");
      }
      String json = "{";
      json += "\"device\": \"" + String(dev_, 16) + "\", ";
      json += "\"serial\": \"" + getSerialFromAddress(dev_) + "\", ";
      json += "\"name\": \"" + devicemap[dev_].name + "\", ";
      json += "\"packets\": " + String(pkt_) + ", ";
      json += "\"bytes\": " + String(dcct_) + ", ";
      json += "\"dc\": " + String(dcct_ * 0.00225);
      json += "}";
      response->print(json);
      yield();
    }
  } else {
    for (std::map<int, device_data_t>::const_iterator it = devicemap.begin(); it != devicemap.end(); ++it) {
      int dev = it->first;
      int dcct = 0;
      int pkt = 0;
      for(int l = 0; l < DcTable.count(); ++l) {
        if(DcTable[l].from != dev) continue;
        dcct += DcTable[l].len;
        pkt++;
      }
      if(!pkt) continue;
      if(first_line) {
        first_line = false;
      } else {
        response->print(",");
      }
      String json = "{";
      json += "\"device\": \"" + String(dev, 16) + "\", ";
      json += "\"serial\": \"" + getSerialFromAddress(dev) + "\", ";
      json += "\"name\": \"" + devicemap[dev].name + "\", ";
      json += "\"packets\": " + String(pkt) + ", ";
      json += "\"bytes\": " + String(dcct) + ", ";
      json += "\"dc\": " + String(dcct * 0.00225);
      json += "}";
      response->print(json);
      //response->print("{\"a\": 0}");
  //    response->print("{\"device\": %d, \"packets\": %d, \"bytes\": %d, \"dc\": %f}", dev, pkt, dcct, dcct * 0.00225);
      //response->printf("{\"device\": %d, \"packets\": %d, \"bytes\": %d, \"dc\": %f}", dev, pkt, dcct, dcct * 0.00225);
      yield();
    }
  }
  response->print("]");
  request->send(response);
}

void getLogByLogNumber (AsyncWebServerRequest * request) {
  bool formatIsCSV = false;
  if (request->hasParam("format")) formatIsCSV = (request->getParam("format")->value() == "csv");

  int32_t lognum = 0;
  if (request->hasParam("lognum")) lognum = request->getParam("lognum")->value().toInt();

  auto newer = [lognum](const _LogTable &e) { return (int32_t)e.lognumber > lognum; };

  if (formatIsCSV) {
    if (lognum == -1) {
      AsyncWebServerResponse *response;
      if (maxSessionFiles > 1) {
        DPRINT("Merging all logfiles to tempfile [");
        unsigned long startMillis = millis();
        File temp = SPIFFS.open("/temp.log", FILE_WRITE);
        const uint8_t len = 255;
        uint8_t buf[256] = {0};
        msgBufferProcessing = false;
        for (uint8_t i = 0; i < maxSessionFiles; i++) {
          DPRINT("+");
          if (SPIFFS.exists(getSessionFileName(i))) {
            File file = SPIFFS.open(getSessionFileName(i).c_str(), FILE_READ);
            while (file.available()) {
              size_t available = file.available();
              file.read(buf, (available > len) ? len : available);
              temp.write(buf, (available > len) ? len : available);
            }
            file.close();
          }
          DPRINT("-");
        }
        temp.close();

        DPRINT("] done. duration (ms): "); DDECLN(millis() - startMillis);
        msgBufferProcessing = true;
        response = request->beginResponse(SPIFFS, "/temp.log", "text/comma-separated-values");
      } else {
        response = request->beginResponse(SPIFFS, "/0.log", "text/comma-separated-values");
      }
      request->send(response);

    } else {
      sendList(request, "text/comma-separated-values", "", "", "",
        tableEntries(LogTable, newer, [](const _LogTable &e) { return createCSVFromLogTableEntry(e, false) + "\r\n"; }));
    }
  } else {
    sendList(request, "application/json", "[", ",", "]", tableEntries(LogTable, newer, createJSONFromLogTableEntry));
  }
}

void indexHtml(AsyncWebServerRequest * request) {
  String page = FPSTR(HTTP_INDEX);

  String branch = "master";

  if (request->hasParam("branch")) branch = (request->getParam("branch")->value());

  page.replace("{branch}", branch);

  DPRINT(F("Serving indexHtml using branch \"")); DPRINT(branch); DPRINTLN(F("\""));

  request->send(200, "text/html", page);
}

void setBootConfigMode(AsyncWebServerRequest * request) {
  bootConfigMode(true);
  DPRINTLN(F("Boot to ConfigMode requested. Restarting..."));
  request->send(200, "text/plain", F("enableBootConfigMode - Rebooting"));
  delay(500);
  ESP.restart();
}

void checkUpdate(String url) {
  if (updating == true) {
    updating = false;
    DPRINTLN(F("Check for Updates..."));

    digitalWrite(AP_MODE_LED_PIN, HIGH);
    httpUpdate.rebootOnUpdate(false);
    WiFiClient client;
    WiFiClientSecure secureClient;
    secureClient.setInsecure();
    t_httpUpdate_return ret = httpUpdate.update(url.startsWith("https:") ? (NetworkClient&)secureClient : client, url);

    switch (ret) {
      case HTTP_UPDATE_FAILED:
        DPRINT(F("HTTP_UPDATE_FAILED Error")); DDEC(httpUpdate.getLastError()); DPRINT(F(":")); DPRINTLN(httpUpdate.getLastErrorString());
        DPRINTLN(F(""));
        break;

      case HTTP_UPDATE_NO_UPDATES:
        DPRINTLN(F("HTTP_UPDATE_NO_UPDATES"));
        break;

      case HTTP_UPDATE_OK:
        DPRINTLN(F("HTTP_UPDATE_OK. Rebooting..."));
        delay(200);
        ESP.restart();
        break;
    }
    digitalWrite(AP_MODE_LED_PIN, LOW);

  }
}

void handleHttpUpdate(AsyncWebServerRequest * request) {
  String url = "";
  if (request->hasParam("url")) url = request->getParam("url")->value();

  String page = "Processing update from " + url + "\nPlease be patient - ESP32 will reboot automatically";
  request->send(200, "text/plain", page);

  if (url.length() > 10) {
    updateUrl = url;
    updating = true;
  }
}

void formatSPIFFS(AsyncWebServerRequest * request) {
  String text = F("Formatting SPIFFS. WiFi will be disconnected!\n");
  formatfs = true;
  request->send(200, "text/plain", text);
}

void initWebServer() {
  webServer.on("/reboot", HTTP_POST, [](AsyncWebServerRequest * request) {
    request->send(200, "text/plain", "rebooting");
    delay(100);
    ESP.restart();
  });

  webServer.on("/getConfig", HTTP_GET, [](AsyncWebServerRequest * request) {
    getConfig(request);
  });

#ifdef USE_SD
  webServer.on("/listSD", HTTP_GET, [](AsyncWebServerRequest * request) {
    listSD(request);
  });
#endif

  webServer.on("/setConfig", HTTP_POST, [](AsyncWebServerRequest * request) {
    setConfig(request);
  });

  webServer.on("/formatspiffs", HTTP_POST, [](AsyncWebServerRequest * request) {
    formatSPIFFS(request);
  });

  webServer.on("/rebootInConfigMode", HTTP_POST, [](AsyncWebServerRequest * request) {
    setBootConfigMode(request);
  });

  webServer.on("/getAskSinAnalyzerDevListJSON", HTTP_GET, [](AsyncWebServerRequest * request) {
    getAskSinAnalyzerDevListJSON(request);
  });

  webServer.on("/getLogByLogNumber", HTTP_GET, [](AsyncWebServerRequest * request) {
    getLogByLogNumber(request);
  });

  webServer.on("/getRSSILog", HTTP_GET, [](AsyncWebServerRequest * request) {
    getRSSILog(request);
  });

  webServer.on("/getDcLog", HTTP_GET, [](AsyncWebServerRequest * request) {
    getDcLog(request);
  });

  webServer.on("/getDc", HTTP_GET, [](AsyncWebServerRequest * request) {
    getDc(request);
  });

  webServer.on("/getDcDevices", HTTP_GET, [](AsyncWebServerRequest * request) {
    getDcDevices(request);
  });

  webServer.on("/httpupdate", HTTP_GET, [](AsyncWebServerRequest * request) {
    handleHttpUpdate(request);
  });

  webServer.on("/deletecsv", HTTP_POST, [](AsyncWebServerRequest * request) {
    bool backup = false;
    if (request->hasParam("backup")) {
      const AsyncWebParameter* p = request->getParam("backup");
      backup = (p->value() == "1");
    }
    deleteCSV(CSV_FILENAME().c_str(), backup);
    request->send(200, "text/plain", "csv deleted, " + (String)((backup == true) ? "with" : "without") + " backup");
  });

  webServer.on("/downloadcsv", HTTP_GET, [](AsyncWebServerRequest * request) {
    AsyncWebServerResponse *response;
    if (sdAvailable && SD.exists(CSV_FILENAME())) {
      DPRINTLN(F("Downloading CSV from SD Card"));
      response = request->beginResponse(SD, CSV_FILENAME().c_str(), String());
      response->addHeader("Server", "AskSinAnalyzer");
      request->send(response);
    } else {
      DPRINTLN(F("SD Card or CSV file not available"));
      request->send(204, "text/plain", "SD Card or CSV file not available");
    }
  });

  webServer.on("/download", HTTP_GET, [](AsyncWebServerRequest * request) {
    if (request->hasArg("filename")) {
      String fileName =  request->arg("filename");
      if (!fileName.startsWith("/"))
        fileName = "/" + fileName;
      if (SD.exists(fileName)) {
        AsyncWebServerResponse *response = request->beginResponse(SD, fileName, String());
        response->addHeader("Server", "AskSinAnalyzer");
        request->send(response);
      } else {
        request->send(404, "text/plain", "file " + fileName + " not found");
      }
    }
  });

  webServer.onNotFound([](AsyncWebServerRequest * request) {
    indexHtml(request);
  });

  DefaultHeaders::Instance().addHeader("Access-Control-Allow-Origin", "*");
  ws.onEvent(onWsEvent);
  webServer.addHandler(&ws);
  webServer.begin();
  MDNS.addService("http", "tcp", 80);
}

bool initmDNS() {
  return MDNS.begin(NetConfig.hostname);
}
#endif
