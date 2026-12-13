
#include <Arduino.h>
#include <ArduinoLog.h>
#include <WiFi.h>
#include <WiFiUdp.h>
#include <time.h>

#define SYSLOG_LEVEL_NONE     -1
#define SYSLOG_LEVEL_EMERGENCY 0
#define SYSLOG_LEVEL_ALERT     1
#define SYSLOG_LEVEL_CRITICAL  2
#define SYSLOG_LEVEL_ERROR     3
#define SYSLOG_LEVEL_WARNING   4
#define SYSLOG_LEVEL_NOTICE    5
#define SYSLOG_LEVEL_INFO      6
#define SYSLOG_LEVEL_DEBUG     7
#define SYSLOG_LEVEL_ALL       7

class Syslog : public WiFiUDP {
  char _syslogServer[64];
  uint16_t _syslogPort;
  int8_t _level;
  char _hostname[64];

  public:
    Syslog():
      _syslogServer(""),
      _syslogPort(0),
      _level(0)
    {}
    
    //void begin(const char* SyslogServer, uint8_t SyslogPort);
    
    void begin(const char* SyslogServer, uint16_t SyslogPort, int level, const char* hostname = NULL) {
      strncpy(_syslogServer, SyslogServer, sizeof(_syslogServer));
      _syslogPort = SyslogPort;
      _level = level;
      strncpy(_hostname, "test", sizeof(_hostname));
      if(hostname) {
        strncpy(_hostname, hostname, sizeof(_hostname));
      } else {
        strncpy(_hostname, WiFi.getHostname(), sizeof(_hostname));
      }
      WiFiUDP::begin(WiFi.localIP());
    }

    void setSyslogServer(const char* SyslogServer) {
      strncpy(_syslogServer, SyslogServer, sizeof(_syslogServer));
    }

    void setSyslogPort(uint16_t SyslogPort) {
      _syslogPort = SyslogPort;
    }

    void setLevel(int level) {
      _level = level;
    }

    void setHostname(const char* hostname) {
      if(hostname)
        strncpy(_hostname, hostname, sizeof(_hostname));
    }

    template <class T, typename... Args> void emergency(T msg, Args... args){
      printLog(SYSLOG_LEVEL_EMERGENCY, msg, args...);
    }
    template <class T, typename... Args> void emerg(T msg, Args... args){
      printLog(SYSLOG_LEVEL_EMERGENCY, msg, args...);
    }
    template <class T, typename... Args> void alert(T msg, Args... args){
      printLog(SYSLOG_LEVEL_ALERT, msg, args...);
    }
    template <class T, typename... Args> void critical(T msg, Args... args){
      printLog(SYSLOG_LEVEL_CRITICAL, msg, args...);
    }
    template <class T, typename... Args> void crit(T msg, Args... args){
      printLog(SYSLOG_LEVEL_CRITICAL, msg, args...);
    }
    template <class T, typename... Args> void error(T msg, Args... args){
      printLog(SYSLOG_LEVEL_ERROR, msg, args...);
    }
    template <class T, typename... Args> void warning(T msg, Args... args){
      printLog(SYSLOG_LEVEL_WARNING, msg, args...);
    }
    template <class T, typename... Args> void warn(T msg, Args... args){
      printLog(SYSLOG_LEVEL_WARNING, msg, args...);
    }
    template <class T, typename... Args> void notice(T msg, Args... args){
      printLog(SYSLOG_LEVEL_NOTICE, msg, args...);
    }
    template <class T, typename... Args> void informational(T msg, Args... args){
      printLog(SYSLOG_LEVEL_INFO, msg, args...);
    }
    template <class T, typename... Args> void inform(T msg, Args... args){
      printLog(SYSLOG_LEVEL_INFO, msg, args...);
    }
    template <class T, typename... Args> void info(T msg, Args... args){
      printLog(SYSLOG_LEVEL_INFO, msg, args...);
    }
    template <class T, typename... Args> void debug(T msg, Args... args){
      printLog(SYSLOG_LEVEL_DEBUG, msg, args...);
    }

  protected:
    void printFormat(const char format, va_list *args) { 
      if (format == '\0') return;

      if (format == '%') {
        print(format);
        return;
      }

      if( format == 's' ) {
        register char *s = (char *)va_arg( *args, int );
        print(s);
        return;
      }

      if( format == 'S' ) {
        register __FlashStringHelper *s = (__FlashStringHelper *)va_arg( *args, int );
        print(s);
        return;
      }
  
      if( format == 'd' || format == 'i') {
        print(va_arg( *args, int ),DEC);
        return;
      }

      if( format == 'D' || format == 'F') {
        print(va_arg( *args, double ));
        return;
      }

      if( format == 'x' ) {
        print(va_arg( *args, int ),HEX);
        return;
      }

      if( format == 'X' ) {
        print("0x");
        print(va_arg( *args, int ),HEX);
        return;
      }

      if( format == 'b' ) {
        print(va_arg( *args, int ),BIN);
        return;
      }

      if( format == 'B' ) {
        print("0b");
        print(va_arg( *args, int ),BIN);
        return;
      }

      if( format == 'l' ) {
        print(va_arg( *args, long ),DEC);
        return;
      }

      if( format == 'c' ) {
        print((char) va_arg( *args, int ));
        return;
      }

      if( format == 't' ) {
        if (va_arg( *args, int ) == 1) {
          print("T");
        } else {
          print("F");
        }
        return;
      }

      if( format == 'T' ) {
        if (va_arg( *args, int ) == 1) {
          print(F("true"));
        } else {
          print(F("false"));
        }
        return;
      } 
    }
    
    void myprint(const __FlashStringHelper *format, va_list args) {
      PGM_P p = reinterpret_cast<PGM_P>(format);
      char c = pgm_read_byte(p++);
      for(;c != 0; c = pgm_read_byte(p++)){
        if (c == '%') {
          c = pgm_read_byte(p++);
          printFormat(c, &args);
        } else {
          print(c);
        }
      }
    }

    void myprint(const char *format, va_list args) {
      char buf[256];
      for (; *format != 0; ++format) {
        if (*format == '%') {
          ++format;
          printFormat(*format, &args);
        } else {
          print(*format);
        }
      }
    }
 
    template <class T> void printLog(int level, T msg, ...){
      if (level <= _level) {
        char str[64];
        char strftime_buf[64];
        time_t now;
        struct tm timeinfo;
        time(&now);
        localtime_r(&now, &timeinfo);
        beginPacket(_syslogServer, _syslogPort);
        strftime(strftime_buf, sizeof(strftime_buf), "%b %d %H:%M:%S", &timeinfo);
        snprintf(str, sizeof(str), "<%d>%s %s espdebug[0]: ", level, strftime_buf, _hostname);
        //WiFiUDP::write((const uint8_t*)str, strlen(str));
        print(str);
        va_list args;
        va_start(args, msg);
        myprint(msg,args);
        endPacket();
      }
    }
  
};
