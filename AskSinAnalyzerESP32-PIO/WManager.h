//- -----------------------------------------------------------------------------------------------------------------------
// AskSinAnalyzer
// 2019-06-01 jp112sdl Creative Commons - http://creativecommons.org/licenses/by-nc-sa/3.0/de/
//- -----------------------------------------------------------------------------------------------------------------------
// WiFi via the WifiSetup library (https://github.com/Port-Net/WifiSetup).
//
// WifiSetup serves its setup portal on port 80, like our own web server. Therefore the portal may only open while our
// services are not running: after a restart. If the WiFi is lost at runtime, we restart before WifiSetup opens it.

#ifndef WIFIFUNCTIONS_H_
#define WIFIFUNCTIONS_H_

#include <wifi_setup.h>
#include <bootloader_random.h>
#include <esp_random.h>

// Restart the ESP32 if WiFi stays down this long (WiFi.reconnect() can hang forever)
#define WIFI_OFFLINE_RESTART_MS   300000UL
#define WIFI_RECONNECT_MS          15000UL

#if WIFI_SETUP_STA_LOST_TIMEOUT <= WIFI_OFFLINE_RESTART_MS
#error "WIFI_SETUP_STA_LOST_TIMEOUT must be longer than WIFI_OFFLINE_RESTART_MS, see platformio.ini"
#endif

#define WIFI_AP_PASSWORD "appw"

bool servicesStarted = false;

void startServices();

void printWifiStatus() {
  DPRINT(" - SSID: ");       DPRINTLN(WiFi.SSID());
  DPRINT(" - IP Address: "); DPRINTLN(WiFi.localIP());
  DPRINT(" - RSSI: ");       DPRINT(WiFi.RSSI()); DPRINTLN(" dBm");
  DPRINT(" - Hostname: ");   DPRINTLN(WiFi.getHostname());
}

// Random password for the setup AP, only created if none is stored yet. Shown on the display and on the serial port.
String newApPassword() {
  Preferences prefs;
  prefs.begin("wifisetup", false);
  bool stored = prefs.getString(WIFI_AP_PASSWORD, "").length() >= 8;
  prefs.end();
  if (stored) return "";

  static const char chars[] = "abcdefghjkmnpqrstuvwxyz23456789"; // without i, l, o, 0, 1
  String password;
  bootloader_random_enable();   // the radio is still off, without this esp_random() is not random
  while (password.length() < 12) password += chars[esp_random() % (sizeof(chars) - 1)];
  bootloader_random_disable();
  return password;
}

// Static IP from the web UI. It belongs to one WiFi: after a change of the WiFi we go back to DHCP, otherwise the
// device could not be reached in the new network.
void configureIp(const String& ssid) {
  Preferences prefs;
  prefs.begin(CONFIG, false);
  String lastSsid = prefs.getString(CONFIG_LAST_SSID, "");
  if (lastSsid != ssid) prefs.putString(CONFIG_LAST_SSID, ssid);
  prefs.end();

  IPAddress ip, gw, netmask;
  if (!ip.fromString(NetConfig.ip) || ip == IPAddress(0, 0, 0, 0)) return;
  if (lastSsid != "" && lastSsid != ssid) {
    DPRINTLN(F(" - WiFi changed, static IP is dropped, using DHCP"));
    strcpy(NetConfig.ip, "0.0.0.0");
    strcpy(NetConfig.netmask, "0.0.0.0");
    strcpy(NetConfig.gw, "0.0.0.0");
    saveSystemConfig();
    return;
  }
  if (gw.fromString(NetConfig.gw) && netmask.fromString(NetConfig.netmask)) {
    WiFi.config(ip, gw, netmask, gw);
  }
}

// Returns true if the WiFi is connected, false if the setup portal is open.
bool doWifiConnect() {
  DPRINTLN(F("- INIT WIFI CONNECT."));

  // Credentials of firmware <= 3.8 (WiFiManager). Only used as long as WifiSetup has not stored its own. They are not
  // deleted, so the old firmware can still be flashed back.
  Preferences oldPreferences;
  oldPreferences.begin("wifi", false);
  String oldSsid = oldPreferences.getString("ssid", "");
  String oldPassword = oldPreferences.getString("password", "");
  oldPreferences.end();
  if (oldSsid == "none") oldSsid = "";

  wifiSetup.addParam(WIFI_AP_PASSWORD, "Passwort des Einrichtungs-WLANs (min. 8 Zeichen)", newApPassword().c_str(), 63,
                     WifiSetupParamType::PASSWORD);
  const WifiConfig& cfg = wifiSetup.loadConfig({oldSsid, oldPassword, NetConfig.hostname});
  wifiSetup.setApPassword(wifiSetup.param(WIFI_AP_PASSWORD).c_str());
  strlcpy(NetConfig.hostname, cfg.hostname.c_str(), sizeof(NetConfig.hostname));

#ifdef USE_DISPLAY
  drawStatusCircle(ILI9341_YELLOW);
#endif
  WiFi.persistent(false);
  WiFi.setHostname(NetConfig.hostname);
  configureIp(cfg.ssid);
  wifiSetup.start();
  WiFi.setSleep(false);
  if (startWifiManager) wifiSetup.forcePortal();

  while (WiFi.status() != WL_CONNECTED && !wifiSetup.portalActive()) {
    wifiSetup.loop();
    delay(10);
  }
  wifiSetup.loop();
  if (wifiSetup.portalActive()) return false;
  printWifiStatus();
  return true;
}

// Call from loop()
void handleWifi() {
  static bool portalWasActive = false;
  static bool portalWasUsed = false;
  static unsigned long lastWifiOkMillis = 0;
  static unsigned long lastReconnectMillis = 0;

  wifiSetup.loop();

  bool portalActive = wifiSetup.portalActive();
  if (portalActive != portalWasActive) {
    portalWasActive = portalActive;
    digitalWrite(AP_MODE_LED_PIN, portalActive ? HIGH : LOW);
    if (portalActive) {
      DPRINT(F("- Setup AP: ")); DPRINT(NetConfig.hostname); DPRINT(F("-Setup, Password: ")); DPRINTLN(wifiSetup.param(WIFI_AP_PASSWORD));
    }
#ifdef USE_DISPLAY
    currentScreen = portalActive ? AP_SCREEN : TELEGRAM_LIST;
    screenChanged = true;
#endif
  }
  if (portalActive) {
    portalWasUsed |= WiFi.softAPgetStationNum() > 0;
    return;
  }
  if (portalWasUsed) {
    // closed connections of the portal still block port 80 for our web server
    DPRINTLN(F("Setup portal closed. Restarting."));
    ESP.restart();
  }

  if (WiFi.status() == WL_CONNECTED) {
    lastWifiOkMillis = millis();
    if (!servicesStarted) {
      printWifiStatus();
      startServices();
    }
  } else if (servicesStarted) {
    if (millis() - lastWifiOkMillis > WIFI_OFFLINE_RESTART_MS) {
      DPRINTLN(F("Wifi down for too long. Restarting."));
      ESP.restart();
    }
    if (millis() - lastWifiOkMillis > WIFI_RECONNECT_MS && millis() - lastReconnectMillis > WIFI_RECONNECT_MS) {
      DPRINTLN(F("Wifi disconnected. Reconnect initiated."));
      wifiSetup.reconnect();
      lastReconnectMillis = millis();
    }
  }
}

#endif
