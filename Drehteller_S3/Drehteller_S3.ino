// Drehteller mit ESP32-S3 Super Mini, ULN2003 und 28BYJ-48
// GitHub uebersetzt jede Aenderung selbst, siehe .github/workflows/firmware.yml
// Board in der Arduino IDE: "ESP32S3 Dev Module", USB CDC On Boot: Enabled
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <Update.h>
#include <Preferences.h>
#include "soc/gpio_reg.h"
#include "motor.h"
#include "protokoll.h"
#include "seite.h"

// ---------- Anschluesse ----------
#define PIN_IN1 4
#define PIN_IN2 5
#define PIN_IN3 6
#define PIN_IN4 7
#define DREHSINN 1        // dreht er verkehrt herum: auf -1 stellen

// Eigenes WLAN, wenn das Heim-WLAN fehlt
static const char *AP_NAME = "Drehteller";
static const char *AP_PASSWORT = "drehteller";

static const int VERSION = 7;       // bei jeder neuen Fassung um 1 erhoehen
// Hier legt GitHub die fertig uebersetzten Fassungen ab
static const char *UPD_URL = "https://raw.githubusercontent.com/MitKIprogrammieren/drehteller/firmware/";

// Motor 4075,77 Halbschritte pro Umdrehung, Zahnraeder 14 zu 120
static const int32_t SCHRITTE_STANDARD = 34935;

WebServer server(80);
Preferences speicher;
hw_timer_t *uhrwerk = nullptr;
int32_t schritte = SCHRITTE_STANDARD;
int tempoSek = 70;
bool apModus = false, neustart = false;
uint32_t neustartUm = 0, apSeit = 0;

int32_t nullPos = 0;        // Stellung, die als 0 Grad gilt
int8_t wartRichtung = 0;  // Fahrt, die nach dem Anhalten beginnt
int32_t wartWeite = 0;
bool scanAn = false, scanPause = false;
int scanFotos = 0, scanFoto = 0;
int32_t scanStart = 0;
uint32_t scanPauseMs = 0, scanSeit = 0;
String updPasswort = "";        // wird auf der Bedienseite festgelegt
const char *netzFehler = "";    // letzter Fehler beim Update aus dem Internet
bool installieren = false;
int autoRichtung = 0;           // nach dem Einschalten: -1 links, 0 stehen, 1 rechts

float gradEsp = 0;              // Chiptemperatur, ungefaehr

void IRAM_ATTR spulen(uint8_t m) {
  const uint32_t alle = (1UL << PIN_IN1) | (1UL << PIN_IN2) | (1UL << PIN_IN3) | (1UL << PIN_IN4);
  uint32_t an = 0;
  if (m & 1) an |= 1UL << PIN_IN1;
  if (m & 2) an |= 1UL << PIN_IN2;
  if (m & 4) an |= 1UL << PIN_IN3;
  if (m & 8) an |= 1UL << PIN_IN4;
  REG_WRITE(GPIO_OUT_W1TC_REG, alle & ~an);
  REG_WRITE(GPIO_OUT_W1TS_REG, an);
}

void tempoSetzen(int s) { tempoSek = constrain(s, 40, 300); mTempo = schritte / tempoSek; }
void fahre(int8_t r, int32_t weite) { wartRichtung = r; wartWeite = weite; motorHalt(); }
void allesHalt() { scanAn = false; wartRichtung = 0; motorHalt(); }
int32_t fotoZiel(int i) { return scanStart + DREHSINN * (int32_t)((int64_t)schritte * i / scanFotos); }

void gut() { server.send(200, "text/plain", "ok"); }
void fehler(const char *t) { server.send(400, "text/plain; charset=utf-8", t); }

void apiStand() {
  char b[560];
  float w = DREHSINN * 360.0f * (mPos - nullPos) / schritte;
  bool lauf = !motorSteht() || wartRichtung != 0;
  snprintf(b, sizeof b,
    "{\"winkel\":%.1f,\"lauf\":%s,\"scan\":%s,\"foto\":%d,\"fotos\":%d,\"tempo\":%d,\"schritte\":%ld,\"netz\":\"%s\",\"version\":%d,\"updfehler\":\"%s\",\"pwda\":%s,\"auto\":%d,\"tesp\":%.0f,\"runden\":%.2f,\"log\":%lu}",
    w, lauf ? "true" : "false", scanAn ? "true" : "false", scanFoto + 1, scanFotos, tempoSek,
    (long)schritte, apModus ? "Eigenes WLAN" : "Heim-WLAN", VERSION,
    netzFehler, updPasswort.length() ? "true" : "false", autoRichtung,
    gradEsp, (double)zaehlSp.schritte / schritte, (unsigned long)logNr);
  server.send(200, "application/json", b);
}

void apiScan() {
  int n = server.arg("n").toInt();
  float p = server.arg("p").toFloat();
  if (n < 4 || n > 180) return fehler("Bitte 4 bis 180 Fotos eintragen.");
  if (p < 0.5f || p > 60) return fehler("Bitte 0,5 bis 60 Sekunden Pause eintragen.");
  if (!motorSteht()) return fehler("Bitte zuerst anhalten.");
  logge(L_SCAN, n);
  wartRichtung = 0; scanFotos = n; scanFoto = 0; scanStart = mPos;
  scanPauseMs = (uint32_t)(p * 1000); scanSeit = millis(); scanPause = true; scanAn = true;
  gut();
}

void apiWlan() {
  String s = server.arg("s"), p = server.arg("p");
  if (s.length() == 0 || s.length() > 32) return fehler("WLAN-Name fehlt oder ist zu lang.");
  if (p.length() > 0 && (p.length() < 8 || p.length() > 63)) return fehler("Das Passwort braucht 8 bis 63 Zeichen.");
  if (!motorSteht()) return fehler("Bitte zuerst anhalten.");
  speicher.putString("ssid", s); speicher.putString("pw", p);
  gut(); neustart = true; neustartUm = millis() + 1500;
}

void apiSchritte() {
  long n = server.arg("n").toInt();
  if (n < 30000 || n > 40000) return fehler("Bitte einen Wert von 30000 bis 40000 eintragen.");
  if (!motorSteht() || scanAn) return fehler("Bitte zuerst anhalten.");
  schritte = n; speicher.putInt("schritte", n); tempoSetzen(tempoSek); gut();
}

void motorAus() {                     // sofort aus, bevor der Speicher beschrieben wird
  allesHalt();
  timerStop(uhrwerk);
  mRichtung = 0; mV = 0; mRest = 0; mHalt = false;
  spulen(0);
}

// ---------- Update ueber die Webseite ----------
String updFehler = "";
bool updLaeuft = false, updFertig = false;

// Nur ein Programm fuer den ESP32-S3 annehmen, nicht die Dateien
// "bootloader", "partitions" oder "merged"
bool istProgramm(const uint8_t *b, size_t n) {
  return n >= 36 && b[0] == 0xE9 && b[12] == 9 && b[13] == 0 &&
         b[32] == 0x32 && b[33] == 0x54 && b[34] == 0xCD && b[35] == 0xAB;
}

void updAbbruch(const char *t) {
  updFehler = t;
  if (updLaeuft) { Update.abort(); updLaeuft = false; }
  timerStart(uhrwerk);                // altes Programm laeuft weiter
}

void updateDaten() {
  HTTPUpload &u = server.upload();
  if (u.status == UPLOAD_FILE_START) {
    updFehler = ""; updLaeuft = false; updFertig = false;
    if (!updPasswort.length()) { updFehler = "Bitte zuerst ein Update-Passwort festlegen."; return; }
    if (!server.authenticate("update", updPasswort.c_str())) { updFehler = "Das Update-Passwort stimmt nicht."; return; }
    if (installieren) { updFehler = "Es wird schon ein Update installiert."; return; }
    motorAus();
  } else if (u.status == UPLOAD_FILE_WRITE) {
    if (updFehler.length()) return;
    if (!updLaeuft) {
      if (!istProgramm(u.buf, u.currentSize)) return updAbbruch("Das ist kein Programm für den ESP32-S3. Nimm die Datei, die auf .ino.bin endet.");
      if (!Update.begin(UPDATE_SIZE_UNKNOWN)) return updAbbruch("Kein Platz für das Update.");
      updLaeuft = true;
    }
    if (Update.write(u.buf, u.currentSize) != u.currentSize) updAbbruch("Schreiben fehlgeschlagen.");
  } else if (u.status == UPLOAD_FILE_END) {
    if (updFehler.length()) return;
    if (!updLaeuft) return updAbbruch("Die Datei ist leer.");
    if (!Update.end(true)) return updAbbruch("Die Datei ist beschädigt.");
    updLaeuft = false; updFertig = true;
  } else if (u.status == UPLOAD_FILE_ABORTED) {
    if (!updFehler.length()) updAbbruch("Übertragung abgebrochen.");
  }
}

void updateAntwort() {
  if (updFertig) {
    updFertig = false; gut();
    neustart = true; neustartUm = millis() + 1500;
  } else fehler(updFehler.length() ? updFehler.c_str() : "Keine Datei erhalten.");
}

// Neues Passwort: beim ersten Mal frei, danach nur mit dem alten
void apiPasswort() {
  String neu = server.arg("neu");
  if (updPasswort.length() && !server.authenticate("update", updPasswort.c_str())) return fehler("Das bisherige Passwort stimmt nicht.");
  if (neu.length() < 8 || neu.length() > 40) return fehler("Das neue Passwort braucht 8 bis 40 Zeichen.");
  updPasswort = neu; speicher.putString("updpw", neu); gut();
}

// ---------- Update aus dem Internet ----------
// Zertifikate der bekannten Stellen, im ESP32-Paket enthalten. So kommt das
// Programm nachweislich von GitHub.
extern const uint8_t zertStart[] asm("_binary_x509_crt_bundle_start");
extern const uint8_t zertEnde[] asm("_binary_x509_crt_bundle_end");

String jsonWert(const String &j, const char *name) {
  int i = j.indexOf(String("\"") + name + "\":");
  if (i < 0) return "";
  i += strlen(name) + 3;
  while (i < (int)j.length() && (j[i] == ' ' || j[i] == '"')) i++;
  int k = i;
  while (k < (int)j.length() && j[k] != '"' && j[k] != ',' && j[k] != '}') k++;
  return j.substring(i, k);
}

bool oeffne(HTTPClient &h, WiFiClientSecure &c, const char *datei) {
  c.setCACertBundle(zertStart, zertEnde - zertStart);
  h.setConnectTimeout(8000); h.setTimeout(8000);
  if (!h.begin(c, String(UPD_URL) + datei)) return false;
  return h.GET() == HTTP_CODE_OK;
}

bool versionHolen(int &version, String &md5, int &groesse) {
  if (WiFi.status() != WL_CONNECTED) return false;
  WiFiClientSecure c; HTTPClient h;
  if (!oeffne(h, c, "version.json")) { h.end(); return false; }
  String j = h.getString(); h.end();
  version = jsonWert(j, "version").toInt();
  groesse = jsonWert(j, "groesse").toInt();
  md5 = jsonWert(j, "md5");
  return version > 0 && groesse > 0 && md5.length() == 32;
}

void apiSuche() {
  if (apModus) return fehler("Dafür muss der Drehteller im Heim-WLAN sein.");
  int v = 0, g = 0; String m;
  if (!versionHolen(v, m, g)) return fehler("GitHub ist gerade nicht erreichbar. Bitte später noch einmal versuchen.");
  char b[60];
  snprintf(b, sizeof b, "{\"neu\":%d,\"hier\":%d}", v, VERSION);
  server.send(200, "application/json", b);
}

void apiInstall() {
  if (apModus) return fehler("Dafür muss der Drehteller im Heim-WLAN sein.");
  if (!motorSteht() || scanAn || wartRichtung != 0) return fehler("Bitte zuerst anhalten.");
  netzFehler = ""; installieren = true; gut();   // beginnt gleich in loop()
}

const char *netzUpdate() {
  int v = 0, g = 0; String m;
  if (!versionHolen(v, m, g)) return "GitHub ist gerade nicht erreichbar.";
  if (v <= VERSION) return "Es gibt keine neuere Version.";
  WiFiClientSecure c; HTTPClient h;
  if (!oeffne(h, c, "drehteller.bin")) { h.end(); return "Die neue Version ließ sich nicht laden."; }
  if (h.getSize() != g) { h.end(); return "Die neue Version ist noch nicht vollständig da. Bitte in 5 Minuten erneut versuchen."; }
  if (!Update.begin(g)) { h.end(); return "Kein Platz für das Update."; }
  Update.setMD5(m.c_str());
  static uint8_t puffer[2048];
  auto *strom = h.getStreamPtr();
  int da = 0; uint32_t zuletzt = millis();
  while (da < g) {
    size_t n = strom->available();
    if (!n) {
      if (millis() - zuletzt > 10000) { Update.abort(); h.end(); return "Übertragung abgebrochen."; }
      delay(5); continue;
    }
    // Beim ersten Block genug sammeln, um das Programm zu erkennen
    if (da == 0 && n < 36 && millis() - zuletzt < 10000) { delay(5); continue; }
    n = strom->readBytes(puffer, n > sizeof puffer ? sizeof puffer : n);
    if (da == 0 && !istProgramm(puffer, n)) { Update.abort(); h.end(); return "Die neue Version ist beschädigt."; }
    if (Update.write(puffer, n) != n) { Update.abort(); h.end(); return "Schreiben fehlgeschlagen."; }
    da += n; zuletzt = millis();
  }
  h.end();
  if (!Update.end()) return "Die neue Version ist beschädigt.";
  return nullptr;
}

// Dauerlauf: nach dem Einschalten von allein drehen, mit dem jetzigen Tempo
void apiAuto() {
  int r = constrain((int)server.arg("r").toInt(), -1, 1);
  if (!motorSteht() || scanAn || wartRichtung != 0) return fehler("Bitte zuerst anhalten.");
  autoRichtung = r; speicher.putInt("auto", r); speicher.putInt("autotempo", tempoSek);
  if (r != 0) { fahre(r * DREHSINN, -1); logge(L_DREHT, r, tempoSek); }
  gut();
}

// ---------- Protokoll ----------
void netzWache() {
  static uint32_t geprueft = 0, wegSeit = 0;
  static bool weg = false, gemeldet = false;
  if (apModus || millis() - geprueft < 1000) return;
  geprueft = millis();
  logUhrPruefen();
  if (WiFi.status() != WL_CONNECTED) {
    if (!weg) { weg = true; wegSeit = millis(); }
    if (!gemeldet && millis() - wegSeit > 10000) { gemeldet = true; logge(L_WLAN_WEG); }
  } else if (weg) {
    if (gemeldet) logge(L_WLAN_DA, (millis() - wegSeit) / 1000);
    weg = gemeldet = false;
  }
}

void netzStarten() {
  String s = speicher.getString("ssid", ""), p = speicher.getString("pw", "");
  if (s.length()) {
    WiFi.mode(WIFI_STA); WiFi.setHostname("drehteller"); WiFi.setAutoReconnect(true);
    WiFi.begin(s.c_str(), p.c_str());
    Serial.print("Suche Heim-WLAN");
    for (int i = 0; i < 40 && WiFi.status() != WL_CONNECTED; i++) { delay(500); Serial.print("."); }
    Serial.println();
  }
  if (WiFi.status() == WL_CONNECTED) {
    WiFi.setSleep(false);
    configTime(0, 0, "pool.ntp.org", "fritz.box");
    Serial.print("Bereit: http://"); Serial.println(WiFi.localIP());
  } else {
    apModus = true; apSeit = millis();
    if (s.length()) logge(L_EIGENES_WLAN);
    WiFi.mode(WIFI_AP); WiFi.softAP(AP_NAME, AP_PASSWORT);
    Serial.print("Eigenes WLAN \"Drehteller\", Adresse: http://"); Serial.println(WiFi.softAPIP());
  }
  if (MDNS.begin("drehteller")) MDNS.addService("http", "tcp", 80);
}

void setup() {
  Serial.begin(115200);
  const int pins[4] = {PIN_IN1, PIN_IN2, PIN_IN3, PIN_IN4};
  for (int i = 0; i < 4; i++) { pinMode(pins[i], OUTPUT); digitalWrite(pins[i], LOW); }
  speicher.begin("drehteller", false);
  logBeginn(speicher);
  zaehlBeginn(speicher);
  schritte = speicher.getInt("schritte", SCHRITTE_STANDARD);
  updPasswort = speicher.getString("updpw", "");
  tempoSetzen(speicher.getInt("autotempo", 70));
  autoRichtung = speicher.getInt("auto", 0);

#if ESP_ARDUINO_VERSION_MAJOR >= 3
  uhrwerk = timerBegin(1000000);
  timerAttachInterrupt(uhrwerk, &takt);
  timerAlarm(uhrwerk, 1000000 / TAKT_HZ, true, 0);
#else
  uhrwerk = timerBegin(0, 80, true);
  timerAttachInterrupt(uhrwerk, &takt, true);
  timerAlarmWrite(uhrwerk, 1000000 / TAKT_HZ, true);
  timerAlarmEnable(uhrwerk);
#endif

  if (autoRichtung != 0) { motorStart(autoRichtung * DREHSINN, -1); logge(L_DREHT, autoRichtung, tempoSek); }  // dreht schon, waehrend das WLAN gesucht wird

  netzStarten();
  server.on("/", HTTP_GET, []() { server.send_P(200, "text/html; charset=utf-8", SEITE); });
  server.on("/api/stand", HTTP_GET, apiStand);
  server.on("/api/dreh", HTTP_POST, []() {
    int r = server.arg("r").toInt() < 0 ? -1 : 1;
    scanAn = false; fahre(r * DREHSINN, -1); logge(L_DREHT, r, tempoSek); gut(); });
  server.on("/api/stop", HTTP_POST, []() {
    if (!motorSteht() || scanAn || wartRichtung != 0) logge(L_HALT);
    allesHalt(); gut(); });
  server.on("/api/tempo", HTTP_POST, []() { tempoSetzen(server.arg("s").toInt()); gut(); });
  server.on("/api/winkel", HTTP_POST, []() {
    float g = constrain(server.arg("g").toFloat(), -360.0f, 360.0f);
    scanAn = false; fahre((g < 0 ? -1 : 1) * DREHSINN, (int32_t)(fabsf(g) * schritte / 360.0f + 0.5f)); gut(); });
  server.on("/api/scan", HTTP_POST, apiScan);
  server.on("/api/null", HTTP_POST, []() {
    if (!motorSteht() || scanAn) return fehler("Bitte zuerst anhalten.");
    nullPos = mPos; gut(); });
  server.on("/api/wlan", HTTP_POST, apiWlan);
  server.on("/api/schritte", HTTP_POST, apiSchritte);
  server.on("/api/auto", HTTP_POST, apiAuto);
  server.on("/api/log", HTTP_GET, []() { server.send(200, "application/json", logJson()); });
  server.on("/api/rundennull", HTTP_POST, []() { zaehlen(mWeg); zaehlSetzen(0); gut(); });
  server.on("/api/logleer", HTTP_POST, []() { logLeeren(); gut(); });
  server.on("/api/suche", HTTP_POST, apiSuche);
  server.on("/api/install", HTTP_POST, apiInstall);
  server.on("/api/passwort", HTTP_POST, apiPasswort);
  server.on("/api/update", HTTP_POST, updateAntwort, updateDaten);
  server.begin();
}

void ablauf() {
  if (!motorSteht()) return;
  if (wartRichtung != 0) {            // wartende Fahrt beginnen
    int8_t r = wartRichtung; wartRichtung = 0;
    motorStart(r, wartWeite);
    return;
  }
  if (!scanAn) return;
  if (!scanPause) { scanPause = true; scanSeit = millis(); return; }  // gerade angekommen
  if (millis() - scanSeit < scanPauseMs) return;
  if (scanFoto + 1 >= scanFotos) {    // letztes Foto fertig: Runde schliessen
    scanAn = false; logge(L_SCAN_FERTIG, scanFotos);
    fahre(DREHSINN, abs(fotoZiel(scanFotos) - mPos));
    return;
  }
  scanFoto++; scanPause = false;
  fahre(DREHSINN, abs(fotoZiel(scanFoto) - mPos));
}

void loop() {
  server.handleClient();
  if (installieren) {
    motorAus();
    netzFehler = netzUpdate();
    installieren = false;
    if (netzFehler) timerStart(uhrwerk);      // altes Programm laeuft weiter
    else { netzFehler = ""; neustart = true; neustartUm = millis() + 500; }
  }
  static uint32_t gemessen = 0;
  if (!gemessen || millis() - gemessen >= 5000) { gemessen = millis(); gradEsp = temperatureRead(); }
  zaehlen(mWeg);
  netzWache();
  ablauf();
  if (motorSteht() && !scanAn && wartRichtung == 0) { logSichern(speicher); zaehlSichern(speicher); }
  if (neustart && (int32_t)(millis() - neustartUm) >= 0) ESP.restart();
  // War der Router nur langsam: nach 5 Minuten ohne Besucher neu versuchen
  if (apModus && speicher.isKey("ssid") && (motorSteht() || autoRichtung != 0) && !scanAn && wartRichtung == 0) {
    if (WiFi.softAPgetStationNum() > 0) apSeit = millis();
    else if (millis() - apSeit > 300000UL) ESP.restart();
  }
  delay(1);
}
