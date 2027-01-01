//- -----------------------------------------------------------------------------------------------------------------------
// AskSinAnalyzer
// 2019-06-01 jp112sdl Creative Commons - http://creativecommons.org/licenses/by-nc-sa/3.0/de/
//- -----------------------------------------------------------------------------------------------------------------------

#ifndef HELPER_H_
#define HELPER_H_

/*String intToHexString(int input) {
  std::stringstream ss;
  ss << std::uppercase << std::hex << std::setfill('0') << input;
  std::string str = ss.str();
  for (uint8_t t = str.length() ; t < 6; t++) { str.insert(0,"0"); }

  char cstr[7];
  strcpy(cstr, str.c_str());
  return cstr;
  }*/

void drawStatusCircle(uint16_t c);

bool isNotEmpty(const char *string) {
  return *string;
}

void parseBytes(const char* str, char sep, byte* bytes, int maxBytes, int base) {
  for (int i = 0; i < maxBytes; i++) {
    bytes[i] = strtoul(str, NULL, base);
    str = strchr(str, sep);
    if (str == NULL || *str == '\0') {
      break;
    }
    str++;
  }
}

String getFlags(uint8_t flagsInt) {
  String flags = "";
  if (flagsInt & 0x01) flags += "WKUP ";
  if (flagsInt & 0x02) flags += "WKMEUP ";
  if (flagsInt & 0x04) flags += "BCAST ";
  if (flagsInt & 0x10) flags += "BURST ";
  if (flagsInt & 0x20) flags += "BIDI ";
  if (flagsInt & 0x40) flags += "RPTED ";
  if (flagsInt & 0x80) flags += "RPTEN ";
  if (flagsInt == 0x00) flags = "HMIP_UNKNOWN";
  uint8_t flagslen = flags.length();
  if (flags.length() < 30)
    for (uint8_t i = 0; i < (30 - flagslen); i++)
      flags += " ";

  return flags;
}

String getTyp(uint8_t in) {
  String typ = "";
  if (in == 0x00) typ = "DEVINFO";
  else if (in == 0x01) typ = "CONFIG";
  else if (in == 0x02) typ = "RESPONSE";
  else if (in == 0x03) typ = "RESPONSE_AES";
  else if (in == 0x04) typ = "KEY_EXCHANGE";
  else if (in == 0x10) typ = "INFO";
  else if (in == 0x11) typ = "ACTION";
  else if (in == 0x12) typ = "HAVE_DATA";
  else if (in == 0x3E) typ = "SWITCH_EVENT";
  else if (in == 0x3F) typ = "TIMESTAMP";
  else if (in == 0x40) typ = "REMOTE_EVENT";
  else if (in == 0x41) typ = "SENSOR_EVENT";
  else if (in == 0x53) typ = "SENSOR_DATA";
  else if (in == 0x58) typ = "CLIMATE_EVENT";
  else if (in == 0x5A) typ = "CLIMATECTRL_EVENT";
  else if (in == 0x5E) typ = "POWER_EVENT";
  else if (in == 0x5F) typ = "POWER_EVENT_CYCLIC";
  else if (in == 0x70) typ = "WEATHER";
  else if (in >= 0x80) typ = "HMIP_TYPE_" + String(in);

  else typ = String(in);
  uint8_t typlen = typ.length();
  if (typ.length() < 30)
    for (uint8_t i = 0; i < (30 - typlen); i++)
      typ += " ";

  return typ;
}

bool httpGet(String url) {
  HTTPClient http;
  http.begin(url);
  int httpCode = http.GET();
  if (httpCode != 200) {
#ifdef USE_DISPLAY
    drawStatusCircle(ILI9341_RED);
#endif
    DPRINT("HTTP Get for " + url + " failed with code "); DDECLN(httpCode);
    http.end();
    return false;
  }

#ifdef USE_DISPLAY
  drawStatusCircle(ILI9341_GREEN);
#endif
  DPRINTLN("HTTP Get for " + url + " success");

  http.end();
  return true;
}

void setAlarmOnCCU(bool alState, String alDescription) {
  if (isOnline && WiFi.status() == WL_CONNECTED) {
    DPRINTLN(F("- Setting RSSI Alarm on CCU!"));
#ifdef USE_DISPLAY
    drawStatusCircle(ILI9341_BLUE);
#endif
    //set Alarm description
    String URL_PREFIX = "http://" + String(HomeMaticConfig.ccuIP) + ":8181";
    if (HomeMaticConfig.CCUuseHTTPS == true) 
      URL_PREFIX = "https://" + String(HomeMaticConfig.ccuIP) + ":48181";
    
    if (httpGet(URL_PREFIX+"/a.exe?ret=dom.GetObject(%22" + CCU_SV_ALARM + "%22).DPInfo(%22" + alDescription + "%22)") == true)
      //set Alarm state
      httpGet(URL_PREFIX+"/a.exe?ret=dom.GetObject(%22" + CCU_SV_ALARM + "%22).State(" + String(alState ? "true" : "false") + ")");
  }
}

String fetchAskSinAnalyzerDevList() {
  if (!RESOLVE_ADDRESS) return "NO_RESOLVE";
  if (isOnline && WiFi.status() == WL_CONNECTED) {
    DPRINT(F("- Loading DevList from ")); DPRINT(HomeMaticConfig.backendType == BT_CCU ? "CCU " : "FHEM ");
#ifdef USE_DISPLAY
    drawStatusCircle(ILI9341_BLUE);
#endif
    HTTPClient http;
    String url = "";
    //http.setTimeout(HTTPTimeOut);
    switch (HomeMaticConfig.backendType) {
      case BT_CCU: {
        String URL_PREFIX = "http://" + String(HomeMaticConfig.ccuIP) + ":8181";
        if (HomeMaticConfig.CCUuseHTTPS == true) 
          URL_PREFIX = "https://" + String(HomeMaticConfig.ccuIP) + ":48181";
        url = URL_PREFIX+"/a.exe?ret=dom.GetObject(ID_SYSTEM_VARIABLES).Get(%22" + CCU_SV_DEVLIST + "%22).Value()";
        }
        break;

      case BT_OTHER:
        url = String(HomeMaticConfig.backendUrl);
        break;

      default:
        DPRINTLN(F(" - fetchAskSinAnalyzerDevList: Empty URL?"));
#ifdef USE_DISPLAY
        drawStatusCircle(ILI9341_RED);
#endif
        return "ERROR";
        break;

    }
    DPRINTLN("fetchAskSinAnalyzerDevList url: " + url);
    http.begin(url);
    int httpCode = http.GET();
    String payload = "ERROR";
    if (httpCode > 0) {
      payload = http.getString();
    }
    if (httpCode != 200) {
      DPRINT("HTTP failed with code "); DDECLN(httpCode);
    }
    http.end();

    if (HomeMaticConfig.backendType == BT_CCU) {
      // in place, a second copy may not fit into the RAM
      int start = payload.indexOf("<ret>");
      int end = payload.indexOf("</ret>", start < 0 ? 0 : start);
      if (start < 0 || end < 0) {
        DPRINTLN(F("Unexpected or empty answer from the CCU"));
        payload = "ERROR";
      } else {
        payload.remove(end);
        payload.remove(0, start + 5);
      }
    }
    payload.replace("&quot;", "\"");
    //DPRINTLN("result: " + payload);
#ifdef USE_DISPLAY
    drawStatusCircle(ILI9341_GREEN);
#endif
    return payload;
  }

  DPRINTLN(" - fetchAskSinAnalyzerDevList: ERROR");
#ifdef USE_DISPLAY
  drawStatusCircle(ILI9341_RED);
#endif
  return "ERROR";
}

unsigned int hexToDec(String hexString) {
  unsigned int decValue = 0;
  int nextInt;

  for (int i = 0; i < hexString.length(); i++) {

    nextInt = int(hexString.charAt(i));
    if (nextInt >= 48 && nextInt <= 57) nextInt = map(nextInt, 48, 57, 0, 9);
    if (nextInt >= 65 && nextInt <= 70) nextInt = map(nextInt, 65, 70, 10, 15);
    if (nextInt >= 97 && nextInt <= 102) nextInt = map(nextInt, 97, 102, 10, 15);
    nextInt = constrain(nextInt, 0, 15);

    decValue = (decValue * 16) + nextInt;
  }
  return decValue;
}

struct device_data_t {
  String serial;
  String name;
};
//const size_t listCapacity = JSON_ARRAY_SIZE(400) + JSON_OBJECT_SIZE(2) + 400 * JSON_OBJECT_SIZE(3) + 4 * 4620;
//DynamicJsonDocument JSONDevList(listCapacity);
//std::map<int, JsonObject> devicemap;
std::map<int, device_data_t> devicemap;
void createJSONDevList(const String &js) {
  JsonDocument JSONDevList;
  DeserializationError error = deserializeJson(JSONDevList, js);
  if (error) {
    DPRINT(F(" - JSON DeserializationError: ")); DPRINTLN(error.c_str());
  } else {
    devices = JSONDevList["devices"];
    DPRINT(F(" - Device List created with ")); DDEC(devices.size()); DPRINTLN(F(" entries"));
    devicemap.clear();
    for (uint16_t i = 0; i < devices.size(); i++) {
      JsonObject device = devices[i];
      struct device_data_t d;
      d.serial = device["serial"].as<String>();
      d.name = device["name"].as<String>();
      devicemap[ device["address"].as<unsigned int>() ] = d;
    }
  }
}

String getSerialFromAddress(int intAdr) {
  if (isOnline) {
    //DPRINT("getSerialFromAddress "); DPRINTLN(intAdr);
    //std::map<int, JsonObject>::const_iterator idx = devicemap.find(intAdr);
    std::map<int, device_data_t>::const_iterator idx = devicemap.find(intAdr);
    if (idx != devicemap.end()) {
      if(idx->second.serial.length() > 12) {
        return idx->second.serial.substring(2, 14);
      }
      return idx->second.serial;
    }
  }
  return String("      ") + String(intAdr, 16);
}

String getNameFromAddress(int intAdr) {
  if (isOnline) {
    //DPRINT("getSerialFromAddress "); DPRINTLN(intAdr);
    //std::map<int, JsonObject>::const_iterator idx = devicemap.find(intAdr);
    std::map<int, device_data_t>::const_iterator idx = devicemap.find(intAdr);
    if (idx != devicemap.end()) {
      return idx->second.name;
    }
  }
  return String(intAdr, 16);
}

bool checkRSSIAlarm(int8_t threshold, uint8_t cnt) {
  if (cnt >= RSSILogTable.count()) return false;
  
  for (uint8_t i = 0; i < cnt; i++) {
    if (RSSILogTable[i].rssi < threshold) {
      return false;
    }
  }
  
  return true;
}

void addRssiValueToRSSILogTable(int8_t rssi, time_t ts, uint8_t type, const uint32_t from) {
  RSSILogTable.shift();
  RSSILogTable[0].time = ts;
  RSSILogTable[0].rssi = rssi;
  RSSILogTable[0].type = type;
  RSSILogTable[0].from = from;
  //memcpy(RSSILogTable[0].fromSerial, fromSerial, SIZE_SERIAL);
  rssiValueAdded = !rssiValueAdded;

  static bool lastRssiAlarmTriggered = false;
  if (RSSIConfig.alarmCount > 0 && HomeMaticConfig.backendType == BT_CCU) {
    rssiAlarmTriggered = checkRSSIAlarm(RSSIConfig.alarmThreshold, min(RSSIConfig.alarmCount, (uint8_t)MAX_RSSILOG_ENTRIES));
    if (rssiAlarmTriggered != lastRssiAlarmTriggered) {
      DPRINT(F("RSSI Alarm changed to ")); DDECLN(rssiAlarmTriggered);
      if (rssiAlarmTriggered == true) setAlarmOnCCU(true, "RSSI%20is%20>%20" + String(RSSIConfig.alarmThreshold));
      lastRssiAlarmTriggered = rssiAlarmTriggered;
    }
  }
}

std::map<uint64_t, int> deviceDcMap;
void addValueToDcTable(time_t ts, const uint32_t from, const uint32_t to, const uint8_t len){
  _DcTable entry;
  entry.time = ts;
  entry.from = from;
  entry.to = to;
  entry.len = len;
  DcTable.add(entry);
  while(DcTable[DcTable.count() - 1].time < ts - 3600) {
    Serial.println("pop");
    DcTable.pop();
  }
  deviceDcMap.clear();
  for(int i = 0; i < DcTable.count(); ++i) {
    deviceDcMap[((uint64_t)DcTable[i].from << 24) + DcTable[i].to] += DcTable[i].len;
  }
}

float getDc(uint32_t device = 0xffffffff) {
  uint32_t bytes = 0;
  for(int l = 0; l < DcTable.count(); ++l) {
    if((device != 0xffffffff) && (DcTable[l].from != device)) continue;
    bytes += DcTable[l].len + 10;
  }
  return bytes * 0.00225;
}

String CSV_FILENAME() {
  String fname = "/";
  fname += timeOK ? getDateTimeForFilename(now()) : "log";
  fname +=".csv";
  return fname;
}

String createCSVFromLogTableEntry(const _LogTable &lt, bool lng) {
  String csvLine = "";
  String temp = "";
  csvLine += String(lt.lognumber);
  csvLine += ";";
  uint16_t toffset = summertime(now()) ? 7200 : 3600;
  csvLine += lng ? getDatum(lt.time + toffset) + " " + getUhrzeit(lt.time + toffset) : now();
  csvLine += ";";
  csvLine += String(lt.rssi);
  csvLine += ";";

  temp = String(lt.from, 16);
  temp.trim();
  csvLine += temp;
  csvLine += ";";

  if (lng) {
    temp = getSerialFromAddress(lt.from);
    temp.trim();
    csvLine += temp;
    csvLine += ";";
  }

  temp = String(lt.to, 16);
  temp.trim();
  csvLine += temp;
  csvLine += ";";

  if (lng) {
    temp = getSerialFromAddress(lt.to);
    temp.trim();
    csvLine += temp;
    csvLine += ";";
  }

  csvLine += String(lt.len);
  csvLine += ";";
  csvLine += String(lt.cnt);
  csvLine += ";";
  temp = getTyp(lt.typ);
  temp.trim();
  csvLine += temp;
  csvLine += ";";
  temp = getFlags(lt.flags);
  temp.trim();
  csvLine += temp;
  csvLine += ";";
  if (lng) {
    temp = lt.msg;
    temp.trim();
    csvLine += temp;
    csvLine += ";";
  }
  return csvLine;
}

String createJSONFromLogTableEntry(const _LogTable &lt) {
  String json = "{";
  json += "\"lognumber\": " + String(lt.lognumber) + ", ";
  json += "\"tstamp\": " + String(lt.time) + ", ";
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
  return json;
}

String createJSONFromRSSILogTableEntry(const _RSSILogTable &lt) {
  String json = "{";
  json += "\"tstamp\": " + String(lt.time) + ", ";
  json += "\"rssi\": " + String(lt.rssi) + ", ";
  json += "\"type\": " + String(lt.type);
  json += "}";
  return json;
}

String createJSONFromDcTableEntry(const _DcTable &lt) {
  String json = "{";
  json += "\"tstamp\": " + String(lt.time) + ", ";
  json += "\"from\": \"" + String(lt.from, 16) + "\", ";
  json += "\"to\": \"" + String(lt.to, 16) + "\", ";
  json += "\"len\": " + String(lt.len);
  json += "}";
  return json;
}

void dumpLogTableEntry(_LogTable &lt) {
  DPRINT(F(" - fromAddress : ")); DPRINTLN(String(lt.from, 16));
  DPRINT(F(" - fromSerial  : ")); DPRINTLN(getSerialFromAddress(lt.from));
  DPRINT(F(" - toAddress   : ")); DPRINTLN(String(lt.to, 16));
  DPRINT(F(" - toSerial    : ")); DPRINTLN(getSerialFromAddress(lt.to));
  DPRINT(F(" - rssi        : ")); DPRINTLN(lt.rssi);
  DPRINT(F(" - len         : ")); DPRINTLN(lt.len);
  DPRINT(F(" - cnt         : ")); DPRINTLN(lt.cnt);
  DPRINT(F(" - typ         : ")); DPRINTLN(getTyp(lt.typ));
  DPRINT(F(" - flags       : ")); DPRINTLN(getFlags(lt.flags));
  DPRINT(F(" - msg         : ")); DPRINTLN(lt.msg);
  DPRINT(F(" - time        : ")); DPRINTLN(getDatum(lt.time) + " " + getUhrzeit(lt.time));
}

#endif
