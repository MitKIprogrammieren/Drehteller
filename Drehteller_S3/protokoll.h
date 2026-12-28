#pragma once
// Protokoll der letzten Ereignisse. Es liegt im RTC-Speicher und uebersteht
// Neustarts. In den Flash kommt es nur, wenn der Motor steht, denn beim
// Schreiben setzt der Motortakt kurz aus.
#include <Arduino.h>
#include <Preferences.h>
#include <time.h>

enum LogArt : uint8_t {
  L_START = 1, L_DREHT, L_HALT, L_SCAN, L_SCAN_FERTIG,
  L_WLAN_WEG, L_WLAN_DA, L_EIGENES_WLAN
};

struct LogEintrag { uint32_t zeit, betrieb; int32_t a, b; uint16_t start; uint8_t art, frei; };
static const int LOG_MAX = 60;
struct LogSpeicher { uint32_t kennung; uint16_t anzahl, kopf; LogEintrag e[LOG_MAX]; uint32_t summe; };

RTC_NOINIT_ATTR LogSpeicher logSp;
static const uint32_t LOG_KENNUNG = 0x44543037;   // bei anderem Aufbau aendern
uint16_t logStart = 1;
uint32_t logNr = 0;                 // steigt bei jeder Aenderung, fuer die Webseite
bool logOffen = false, logUhr = false;
uint32_t logGesichert = 0;

// Umdrehungszaehler in Halbschritten, gleiche Regeln wie beim Protokoll
struct ZaehlSpeicher { uint32_t kennung, pruef; uint64_t schritte; };
RTC_NOINIT_ATTR ZaehlSpeicher zaehlSp;
uint32_t zaehlGelesen = 0, zaehlGesichert = 0;
bool zaehlOffen = false;
uint32_t zaehlSumme() { return (uint32_t)zaehlSp.schritte ^ (uint32_t)(zaehlSp.schritte >> 32) ^ 0x5A17C0DEUL; }
void zaehlSetzen(uint64_t n) {
  zaehlSp.schritte = n; zaehlSp.kennung = LOG_KENNUNG; zaehlSp.pruef = zaehlSumme(); zaehlOffen = true;
}
void zaehlBeginn(Preferences &sp) {
  if (zaehlSp.kennung != LOG_KENNUNG || zaehlSp.pruef != zaehlSumme()) zaehlSetzen(sp.getULong64("weg", 0));
}
void zaehlen(uint32_t weg) {
  if (weg == zaehlGelesen) return;
  zaehlSetzen(zaehlSp.schritte + (uint32_t)(weg - zaehlGelesen)); zaehlGelesen = weg;
}
void zaehlSichern(Preferences &sp) {  // nur aufrufen, wenn der Motor steht
  if (!zaehlOffen || millis() - zaehlGesichert < 10000) return;
  zaehlGesichert = millis(); zaehlOffen = false; sp.putULong64("weg", zaehlSp.schritte);
}

uint32_t logSumme() {
  const uint8_t *p = (const uint8_t *)&logSp;
  uint32_t h = 2166136261UL;
  for (size_t i = 0; i < offsetof(LogSpeicher, summe); i++) h = (h ^ p[i]) * 16777619UL;
  return h;
}
bool logHeil() {
  return logSp.kennung == LOG_KENNUNG && logSp.anzahl <= LOG_MAX && logSp.kopf < LOG_MAX && logSp.summe == logSumme();
}
LogEintrag &logVon(int alter) { return logSp.e[(logSp.kopf + LOG_MAX - 1 - alter) % LOG_MAX]; }  // 0 = neuester
void logFertig() { logSp.summe = logSumme(); logNr++; logOffen = true; }

void logLeeren() { memset(&logSp, 0, sizeof logSp); logSp.kennung = LOG_KENNUNG; logFertig(); }

void logge(LogArt art, int32_t a = 0, int32_t b = 0) {
  LogEintrag &e = logSp.e[logSp.kopf];
  e.zeit = logUhr ? (uint32_t)time(nullptr) : 0;
  e.betrieb = millis() / 1000; e.a = a; e.b = b; e.start = logStart; e.art = art; e.frei = 0;
  logSp.kopf = (logSp.kopf + 1) % LOG_MAX;
  if (logSp.anzahl < LOG_MAX) logSp.anzahl++;
  logFertig();
}

void logBeginn(Preferences &sp) {
  if (!logHeil()) {
    size_t n = sp.isKey("log") ? sp.getBytes("log", &logSp, sizeof logSp) : 0;
    if (n != sizeof logSp || !logHeil()) logLeeren();
  }
  if (logSp.anzahl) logStart = logVon(0).start + 1;
  logge(L_START, (int32_t)esp_reset_reason());
}

// Sobald die Uhrzeit da ist, bekommen auch die Eintraege seit dem Start eine
void logUhrPruefen() {
  if (logUhr) return;
  uint32_t t = (uint32_t)time(nullptr);
  if (t < 1700000000UL) return;
  logUhr = true;
  uint32_t jetzt = millis() / 1000;
  for (int i = 0; i < logSp.anzahl; i++) {
    LogEintrag &e = logVon(i);
    if (e.start == logStart && e.zeit == 0) e.zeit = t - (jetzt - e.betrieb);
  }
  logFertig();
}

void logSichern(Preferences &sp) {  // nur aufrufen, wenn der Motor steht
  if (!logOffen || millis() - logGesichert < 10000) return;
  logGesichert = millis(); logOffen = false;
  sp.putBytes("log", &logSp, sizeof logSp);
}

String logJson() {
  String s; s.reserve(logSp.anzahl * 60 + 8); s = "[";
  char b[96];
  for (int i = 0; i < logSp.anzahl; i++) {
    LogEintrag &e = logVon(i);
    snprintf(b, sizeof b, "%s[%lu,%lu,%u,%ld,%ld]", i ? "," : "", (unsigned long)e.zeit,
             (unsigned long)e.betrieb, e.art, (long)e.a, (long)e.b);
    s += b;
  }
  return s + "]";
}
