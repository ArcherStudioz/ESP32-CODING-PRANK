#pragma once
#include <Arduino.h>
#include <WiFi.h>

struct Cfg {
  String apSsid, apPass;
  String u1s, u1p, u2s, u2p;
  String adminPass;
  int mins[5];
  int pmax, slotTo, vol;
  bool sndOn;
  int spkMs, spkHz;
  String sIns, sCoin, sDone, sEnd;
};

struct Sess {
  bool used;
  uint32_t ip;
  int32_t secs;
  bool online, paused;
  uint8_t pauses;
  uint16_t coinSeq;
  uint8_t lastCoin;
  uint32_t seen;
};

struct Pend { bool used; uint16_t id; uint16_t origId; IPAddress cip; uint16_t cport; uint32_t t; };
