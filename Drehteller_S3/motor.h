#pragma once
// Motorsteuerung fuer 28BYJ-48 an ULN2003.
// takt() wird 10000-mal pro Sekunde von einem Hardware-Timer aufgerufen.
// Dadurch laeuft der Motor unabhaengig von WLAN und Webseite.
#include <stdint.h>
#ifndef IRAM_ATTR
#define IRAM_ATTR
#endif
#ifndef DRAM_ATTR
#define DRAM_ATTR
#endif
void spulen(uint8_t muster);  // setzt IN1 bis IN4, Bit 0 = IN1

static const int32_t TAKT_HZ = 10000;
static const int32_t V_START = 150;   // Halbschritte/s beim Anfahren
static const int32_t RAMPE = 700;     // Halbschritte/s je Sekunde

volatile int32_t mPos = 0;            // Stellung in Halbschritten
volatile uint32_t mWeg = 0;           // alle Halbschritte seit dem Start, beide Richtungen
volatile int32_t mRest = 0;           // noch zu fahren, -1 = endlos
volatile int32_t mTempo = 500;        // Zieltempo in Halbschritten/s
volatile int8_t mRichtung = 0;        // 0 = steht
volatile bool mHalt = false;          // sanft anhalten
volatile int32_t mV = 0;              // Tempo in Tausendstel
static volatile int32_t mPhase = 0;

static DRAM_ATTR const uint8_t FOLGE[8] = {1, 3, 2, 6, 4, 12, 8, 9};

void IRAM_ATTR takt() {
  if (mRichtung == 0) return;
  int32_t v = mV;
  int32_t vs = v / 1000;
  int32_t bremsweg = (vs * vs - V_START * V_START) / (2 * RAMPE) + 1;
  bool bremsen = mHalt || (mRest >= 0 && mRest <= bremsweg);
  int32_t ziel = (bremsen ? V_START : mTempo) * 1000;
  const int32_t dv = RAMPE * 1000 / TAKT_HZ;
  if (v < ziel) { v += dv; if (v > ziel) v = ziel; }
  else if (v > ziel) { v -= dv; if (v < ziel) v = ziel; }
  mV = v;
  int32_t ph = mPhase + v;
  if (ph < TAKT_HZ * 1000) { mPhase = ph; return; }
  mPhase = ph - TAKT_HZ * 1000;
  if (mRest == 0 || (mHalt && v <= V_START * 1000)) {
    mRichtung = 0; mV = 0; mHalt = false; mRest = 0;
    spulen(0);                        // stromlos, damit nichts warm wird
    return;
  }
  mPos = mPos + mRichtung;
  mWeg = mWeg + 1;
  spulen(FOLGE[mPos & 7]);
  if (mRest > 0) mRest = mRest - 1;
}

inline bool motorSteht() { return mRichtung == 0; }

// Nur aufrufen, wenn der Motor steht. weite = -1: endlos
inline void motorStart(int8_t richtung, int32_t weite) {
  if (weite == 0 || richtung == 0) return;
  mRest = weite; mHalt = false; mPhase = 0; mV = V_START * 1000L;
  mRichtung = richtung;               // zuletzt, gibt den Takt frei
}
inline void motorHalt() { if (mRichtung != 0) mHalt = true; }
