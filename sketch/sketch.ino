// ============================================================================
//  Archer Piso WiFi  -  ESP32-C3 Super Mini coin-operated WiFi
//
//  WIRING (coin slot: 1 common wire + 1 signal wire per coin type)
//    GPIO0  = common  (driven LOW by the ESP32, acts like a ground for the coin contacts)
//    GPIO1  = 1 peso   signal (other side of the contact goes here)
//    GPIO2  = 5 peso   signal
//    GPIO3  = 10 peso  signal
//    GPIO4  = 15 peso  signal
//    GPIO5  = 20 peso  signal
//    GPIO6, GPIO7 = "insert coin" LEDs (HIGH while the coin slot is open)  -> LED + resistor to GND
//    GPIO8  = onboard blue LED (active LOW)
//    GPIO10 = tiny speaker (+ through ~100 ohm, other side to GND)  -> buzzer beep on DONE
//
//  A coin = the signal pin is pulled LOW (shorted to GPIO0) -> counted once.
// ============================================================================
#include <WiFi.h>
#include <WebServer.h>
#include <WiFiUdp.h>
#include <Preferences.h>
#include <esp_netif.h>
#include <esp_timer.h>
#include <esp_random.h>
#include <esp_wifi.h>
#include <esp_idf_version.h>
#include <LittleFS.h>
#include "web_pages.h"
#include "sound_data.h"
#include "types.h"
#if __has_include("esp_wifi_ap_get_sta_list.h")
#include "esp_wifi_ap_get_sta_list.h"
#define HAVE_STA_IP 1
#endif

// ---------------------------------------------------------------- pins
const int PIN_COMMON = 0;
const int COIN_PIN[5] = {1, 2, 3, 4, 5};
const int COIN_VAL[5] = {1, 5, 10, 15, 20};
const int LED_SLOT[2] = {6, 7};
const int LED_BLUE    = 8;          // Super Mini onboard LED (active LOW)
const int PIN_SPK     = 10;         // tiny speaker
const uint32_t COIN_DEBOUNCE_MS = 80;
const uint32_t COIN_GAP_MS = 300;   // after the light goes out, wait this long before the next coin counts
const size_t MAX_MP3 = 300000;      // biggest custom MP3 you can upload
bool fsOk = false;
uint32_t soundVer = 1;

// ---------------------------------------------------------------- network
const IPAddress AP_IP(10, 0, 0, 1);
const IPAddress AP_MASK(255, 255, 255, 0);

// ---------------------------------------------------------------- settings
Cfg cfg;

Preferences prefs;
uint32_t totalPesos = 0;

void loadCfg() {
  prefs.begin("piso", false);
  if (prefs.getInt("ver", 0) < 2) {          // new defaults (name + mp3 sounds) once
    prefs.remove("apSsid"); prefs.remove("sIns"); prefs.remove("sCoin"); prefs.remove("sDone"); prefs.remove("sEnd");
    prefs.putInt("ver", 2);
  }
  cfg.apSsid    = prefs.getString("apSsid", "Archer piso wifi");
  cfg.apPass    = prefs.getString("apPass", "");
  cfg.u1s       = prefs.getString("u1s", "Jms_5GHz");
  cfg.u1p       = prefs.getString("u1p", "Emilia@Jms2");
  cfg.u2s       = prefs.getString("u2s", "Jms_2.4GHz");
  cfg.u2p       = prefs.getString("u2p", "Emilia@Jms1");
  cfg.adminPass = prefs.getString("admin", "admin");
  const int defMin[5] = {5, 25, 50, 75, 100};
  for (int i = 0; i < 5; i++) cfg.mins[i] = prefs.getInt(("m" + String(i)).c_str(), defMin[i]);
  cfg.pmax   = prefs.getInt("pmax", 10);
  cfg.slotTo = prefs.getInt("slotTo", 60);
  cfg.vol    = prefs.getInt("vol", 80);
  cfg.sndOn  = prefs.getBool("sndOn", true);
  cfg.sIns   = prefs.getString("sIns", "mp3coin");
  cfg.sCoin  = prefs.getString("sCoin", "mp3coin");
  cfg.sDone  = prefs.getString("sDone", "mp3done");
  cfg.sEnd   = prefs.getString("sEnd", "alarm");
  cfg.spkMs  = prefs.getInt("spkMs", 1000);
  cfg.spkHz  = prefs.getInt("spkHz", 2500);
  totalPesos = prefs.getUInt("tot", 0);
}

void saveCfg() {
  prefs.putString("apSsid", cfg.apSsid);
  prefs.putString("apPass", cfg.apPass);
  prefs.putString("u1s", cfg.u1s);
  prefs.putString("u1p", cfg.u1p);
  prefs.putString("u2s", cfg.u2s);
  prefs.putString("u2p", cfg.u2p);
  prefs.putString("admin", cfg.adminPass);
  for (int i = 0; i < 5; i++) prefs.putInt(("m" + String(i)).c_str(), cfg.mins[i]);
  prefs.putInt("pmax", cfg.pmax);
  prefs.putInt("slotTo", cfg.slotTo);
  prefs.putInt("vol", cfg.vol);
  prefs.putBool("sndOn", cfg.sndOn);
  prefs.putString("sIns", cfg.sIns);
  prefs.putString("sCoin", cfg.sCoin);
  prefs.putString("sDone", cfg.sDone);
  prefs.putString("sEnd", cfg.sEnd);
  prefs.putInt("spkMs", cfg.spkMs);
  prefs.putInt("spkHz", cfg.spkHz);
}

// ---------------------------------------------------------------- helpers
String jb(bool v) { return v ? "true" : "false"; }
String jesc(const String &s) {
  String o;
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c == '"' || c == '\\') { o += '\\'; o += c; }
    else if (c == '\n' || c == '\r') o += ' ';
    else o += c;
  }
  return o;
}

// ---------------------------------------------------------------- blue LED (non-blocking blink)
int blinkLeft = 0;
bool blueOn = false;
uint32_t blueT = 0;
uint32_t ledIdleSince = 0;
const uint32_t BLINK_ON = 150, BLINK_OFF = 150;

void blink(int n) { blinkLeft += n; }

void ledTask() {
  uint32_t now = millis();
  if (blinkLeft > 0) {
    if (!blueOn && now - blueT >= BLINK_OFF) {
      blueOn = true; blueT = now; digitalWrite(LED_BLUE, LOW);        // on
    } else if (blueOn && now - blueT >= BLINK_ON) {
      blueOn = false; blueT = now; digitalWrite(LED_BLUE, HIGH);      // off
      blinkLeft--;
      if (blinkLeft == 0) ledIdleSince = now;
    }
  } else if (blueOn) {
    blueOn = false; digitalWrite(LED_BLUE, HIGH);
  }
}

bool ledBusy() { return blinkLeft > 0 || blueOn; }

// ---------------------------------------------------------------- speaker (buzzer-style beep)
bool spkOn = false;
uint32_t spkOffAt = 0;
void spkBeep() {
  if (cfg.spkMs <= 0) return;
  ledcWriteTone(PIN_SPK, cfg.spkHz);
  spkOn = true; spkOffAt = millis() + (uint32_t)cfg.spkMs;
}
void spkTask() {
  if (spkOn && (int32_t)(millis() - spkOffAt) >= 0) { ledcWriteTone(PIN_SPK, 0); spkOn = false; }
}

// ---------------------------------------------------------------- sessions
const int MAXS = 24;
Sess sess[MAXS];

bool isClientIp(const IPAddress &ip) { return ip[0] == 10 && ip[1] == 0 && ip[2] == 0 && ip[3] != 1 && ip[3] != 0; }

Sess *findSess(uint32_t key) {
  for (int i = 0; i < MAXS; i++) if (sess[i].used && sess[i].ip == key) return &sess[i];
  return nullptr;
}
Sess *getSess(const IPAddress &ip, bool create) {
  if (!isClientIp(ip)) return nullptr;
  uint32_t key = (uint32_t)ip;
  Sess *s = findSess(key);
  if (s) { s->seen = millis(); return s; }
  if (!create) return nullptr;
  for (int i = 0; i < MAXS; i++) {
    if (!sess[i].used) {
      memset(&sess[i], 0, sizeof(Sess));
      sess[i].used = true; sess[i].ip = key; sess[i].seen = millis();
      return &sess[i];
    }
  }
  return nullptr;
}
bool authorized(uint32_t key) {
  Sess *s = findSess(key);
  return s && s->online && !s->paused && s->secs > 0;
}

// ---------------------------------------------------------------- kick (disconnect) a client so NAT flows stop
void kickIp(uint32_t key) {
#if defined(HAVE_STA_IP)
  wifi_sta_list_t wl;
  wifi_sta_mac_ip_list_t ml;
  if (esp_wifi_ap_get_sta_list(&wl) != ESP_OK) return;
  if (esp_wifi_ap_get_sta_list_with_ip(&wl, &ml) != ESP_OK) return;
  for (int i = 0; i < ml.num; i++) {
    if (ml.sta[i].ip.addr == key) {
      uint16_t aid = 0;
      if (esp_wifi_ap_get_sta_aid(ml.sta[i].mac, &aid) == ESP_OK) esp_wifi_deauth_sta(aid);
    }
  }
#endif
}

// ---------------------------------------------------------------- coin slot
bool slotActive = false;
uint32_t slotIp = 0;
uint32_t slotLast = 0;
int slotPesos = 0;

void slotLeds(bool on) {
  for (int i = 0; i < 2; i++) digitalWrite(LED_SLOT[i], on ? HIGH : LOW);
}

void slotOpen(uint32_t ip) {
  slotActive = true; slotIp = ip; slotLast = millis(); slotPesos = 0;
  slotLeds(true);
  blink(1);                       // blue LED: 1 blink when "Insert coin" is selected
}

// finish = true -> customer pressed DONE (or timeout): give internet access
bool slotClose(bool finish) {
  bool granted = false;
  Sess *s = findSess(slotIp);
  if (finish && s && s->secs > 0) {
    s->online = true; s->paused = false;
    blink(3);                     // blue LED: 3 blinks, access granted
    spkBeep();                    // speaker: buzzer beep (1 sec)
    granted = true;
  }
  slotActive = false; slotIp = 0; slotPesos = 0;
  slotLeds(false);
  return granted;
}

portMUX_TYPE coinMux = portMUX_INITIALIZER_UNLOCKED;
volatile uint16_t coinPending[5];
volatile uint32_t coinLastMs[5];

void IRAM_ATTR coinISR(void *arg) {
  int i = (int)(intptr_t)arg;
  uint32_t now = (uint32_t)(esp_timer_get_time() / 1000ULL);
  if (now - coinLastMs[i] > COIN_DEBOUNCE_MS) { coinLastMs[i] = now; coinPending[i]++; }
}

bool onCoin(int i) {
  if (!slotActive) return false;          // coins only count while "Insert coin" is open
  Sess *s = findSess(slotIp);
  if (!s) return false;
  s->secs += cfg.mins[i] * 60;
  int p = s->pauses + 1;                  // every coin adds 1 pause
  s->pauses = (uint8_t)min(p, cfg.pmax);
  s->coinSeq++;
  s->lastCoin = COIN_VAL[i];
  slotPesos += COIN_VAL[i];
  slotLast = millis();
  totalPesos += COIN_VAL[i];
  prefs.putUInt("tot", totalPesos);
  blink(1);                               // blue LED: 1 blink per coin
  return true;
}

void coinTask() {
  for (int i = 0; i < 5; i++) {
    uint16_t n;
    portENTER_CRITICAL(&coinMux); n = coinPending[i]; coinPending[i] = 0; portEXIT_CRITICAL(&coinMux);
    if (n == 0) continue;
    // one coin at a time: wait until the light is out, ignore anything dropped while it is lit
    if (ledBusy() || millis() - ledIdleSince < COIN_GAP_MS) continue;
    onCoin(i);
  }
  if (slotActive && millis() - slotLast > (uint32_t)cfg.slotTo * 1000UL) slotClose(true);
}

// ---------------------------------------------------------------- 1 second tick
uint32_t lastTick = 0;
void tickTask() {
  uint32_t now = millis();
  if (now - lastTick < 1000) return;
  lastTick = now;
  for (int i = 0; i < MAXS; i++) {
    Sess &s = sess[i];
    if (!s.used) continue;
    if (s.online && !s.paused) {
      if (--s.secs <= 0) { s.secs = 0; s.online = false; s.pauses = 0; kickIp(s.ip); }
    }
    // forget idle empty sessions
    if (!s.online && !s.paused && s.secs == 0 && !(slotActive && slotIp == s.ip) && now - s.seen > 600000UL) s.used = false;
  }
}

// ---------------------------------------------------------------- upstream WiFi manager
enum { ST_IDLE, ST_SCAN, ST_CONNECT };
int staState = ST_IDLE;
uint32_t staT = 0;

const char *staStateName() {
  if (WiFi.status() == WL_CONNECTED) return "connected";
  if (staState == ST_SCAN) return "scanning...";
  if (staState == ST_CONNECT) return "connecting...";
  return "searching...";
}

void staTask() {
  if (WiFi.status() == WL_CONNECTED) { staState = ST_IDLE; return; }
  uint32_t now = millis();
  if (staState == ST_IDLE) {
    if (now - staT > 3000) {
      WiFi.scanNetworks(true, false);       // async scan
      staState = ST_SCAN; staT = now;
    }
  } else if (staState == ST_SCAN) {
    int n = WiFi.scanComplete();
    if (n == WIFI_SCAN_RUNNING) {
      if (now - staT > 15000) { WiFi.scanDelete(); staState = ST_IDLE; staT = now; }
      return;
    }
    String ssid, pass;
    if (n > 0) {
      bool f1 = false, f2 = false;
      for (int i = 0; i < n; i++) {
        String s = WiFi.SSID(i);
        if (cfg.u1s.length() && s == cfg.u1s) f1 = true;
        if (cfg.u2s.length() && s == cfg.u2s) f2 = true;
      }
      if (f1) { ssid = cfg.u1s; pass = cfg.u1p; }
      else if (f2) { ssid = cfg.u2s; pass = cfg.u2p; }
    }
    WiFi.scanDelete();
    if (ssid.length()) {
      Serial.printf("[STA] found '%s', connecting\n", ssid.c_str());
      WiFi.begin(ssid.c_str(), pass.c_str());
      staState = ST_CONNECT; staT = now;
    } else {
      Serial.println("[STA] wifi not found, will scan again");
      staState = ST_IDLE; staT = now;       // repeat scan
    }
  } else if (staState == ST_CONNECT) {
    if (now - staT > 15000) {
      WiFi.disconnect(false, false);
      staState = ST_IDLE; staT = now;
    }
  }
}

// ---------------------------------------------------------------- DNS (captive portal + forwarding)
WiFiUDP dnsSrv, dnsUp;
Pend pend[16];

IPAddress upstreamDns() {
  IPAddress d = WiFi.dnsIP(0);
  if (d == IPAddress((uint32_t)0)) d = IPAddress(8, 8, 8, 8);
  return d;
}

void dnsLoop() {
  static uint8_t buf[512], out[540];
  int sz;
  while ((sz = dnsSrv.parsePacket()) > 0) {
    int n = dnsSrv.read(buf, sizeof(buf));
    IPAddress cip = dnsSrv.remoteIP();
    uint16_t cport = dnsSrv.remotePort();
    if (n < 17) continue;
    if (authorized((uint32_t)cip) && WiFi.status() == WL_CONNECTED) {
      // forward to the real DNS
      int slot = -1;
      uint32_t now = millis();
      for (int i = 0; i < 16; i++) if (!pend[i].used || now - pend[i].t > 4000) { slot = i; break; }
      if (slot < 0) continue;
      uint16_t nid = (uint16_t)((esp_random() & 0xFFF0) | slot);
      pend[slot] = {true, nid, (uint16_t)((buf[0] << 8) | buf[1]), cip, cport, now};
      buf[0] = nid >> 8; buf[1] = nid & 0xFF;
      dnsUp.beginPacket(upstreamDns(), 53);
      dnsUp.write(buf, n);
      dnsUp.endPacket();
    } else {
      // captive: everything resolves to 10.0.0.1
      int i = 12;
      while (i < n && buf[i]) i += buf[i] + 1;
      i++;                                   // zero byte
      if (i + 4 > n) continue;
      uint16_t qtype = (buf[i] << 8) | buf[i + 1];
      int qend = i + 4;
      memcpy(out, buf, qend);
      out[2] = 0x81; out[3] = 0x80;          // response, RD, RA
      out[4] = 0; out[5] = 1;                // 1 question
      out[6] = 0; out[7] = (qtype == 1) ? 1 : 0;
      out[8] = out[9] = out[10] = out[11] = 0;
      int len = qend;
      if (qtype == 1) {
        const uint8_t ans[16] = {0xC0, 0x0C, 0, 1, 0, 1, 0, 0, 0, 5, 0, 4, 10, 0, 0, 1};
        memcpy(out + len, ans, 16); len += 16;
      }
      dnsSrv.beginPacket(cip, cport);
      dnsSrv.write(out, len);
      dnsSrv.endPacket();
    }
  }
  while ((sz = dnsUp.parsePacket()) > 0) {
    int n = dnsUp.read(buf, sizeof(buf));
    if (n < 12) continue;
    uint16_t id = (buf[0] << 8) | buf[1];
    int slot = id & 0x0F;
    if (!pend[slot].used || pend[slot].id != id) continue;
    buf[0] = pend[slot].origId >> 8; buf[1] = pend[slot].origId & 0xFF;
    dnsSrv.beginPacket(pend[slot].cip, pend[slot].cport);
    dnsSrv.write(buf, n);
    dnsSrv.endPacket();
    pend[slot].used = false;
  }
}

// ---------------------------------------------------------------- web
WebServer server(80);

IPAddress clientIp() { return server.client().remoteIP(); }

void sendJson(const String &j) {
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", j);
}

String stateJson(const IPAddress &ip, const String &msg);
String stateJson(const IPAddress &ip) { return stateJson(ip, String("")); }
String stateJson(const IPAddress &ip, const String &msg) {
  Sess *s = getSess(ip, true);
  bool mine = s && slotActive && slotIp == s->ip;
  String j = "{\"ok\":1";
  j += ",\"online\":" + jb(s && s->online);
  j += ",\"paused\":" + jb(s && s->paused);
  j += ",\"secs\":" + String(s ? s->secs : 0);
  j += ",\"pauses\":" + String(s ? s->pauses : 0);
  j += ",\"pmax\":" + String(cfg.pmax);
  j += ",\"coinSeq\":" + String(s ? s->coinSeq : 0);
  j += ",\"lastCoin\":" + String(s ? s->lastCoin : 0);
  long left = slotActive ? (long)cfg.slotTo - (long)((millis() - slotLast) / 1000UL) : 0;
  if (left < 0) left = 0;
  j += ",\"slot\":{\"active\":" + jb(slotActive) + ",\"mine\":" + jb(mine) + ",\"pesos\":" + String(mine ? slotPesos : 0) + ",\"left\":" + String(left) + "}";
  j += ",\"rates\":[";
  for (int i = 0; i < 5; i++) { if (i) j += ","; j += String(cfg.mins[i]); }
  j += "],\"snd\":{\"on\":" + jb(cfg.sndOn) + ",\"vol\":" + String(cfg.vol) + ",\"ins\":\"" + jesc(cfg.sIns) + "\",\"coin\":\"" + jesc(cfg.sCoin) +
       "\",\"done\":\"" + jesc(cfg.sDone) + "\",\"end\":\"" + jesc(cfg.sEnd) + "\"}";
  j += ",\"sv\":" + String(soundVer);
  if (msg.length()) j += ",\"msg\":\"" + jesc(msg) + "\"";
  j += "}";
  return j;
}

bool adminOk() {
  if (server.header("X-Pass") == cfg.adminPass) return true;
  server.send(401, "application/json", "{\"ok\":0}");
  return false;
}

void redirectPortal() {
  server.sendHeader("Location", "http://10.0.0.1/", true);
  server.sendHeader("Cache-Control", "no-store");
  server.send(302, "text/plain", "");
}

File upFile;
bool upOk = false;

void handleUpload() {
  HTTPUpload &u = server.upload();
  if (u.status == UPLOAD_FILE_START) {
    upOk = false;
    if (!fsOk || server.header("X-Pass") != cfg.adminPass) return;
    upFile = LittleFS.open(server.arg("which") == "done" ? "/done.mp3" : "/coin.mp3", "w");
    upOk = (bool)upFile;
  } else if (u.status == UPLOAD_FILE_WRITE) {
    if (upOk) {
      if (u.totalSize > MAX_MP3 || upFile.write(u.buf, u.currentSize) != u.currentSize) upOk = false;
    }
  } else if (u.status == UPLOAD_FILE_END || u.status == UPLOAD_FILE_ABORTED) {
    if (upFile) upFile.close();
    if (u.status == UPLOAD_FILE_ABORTED) upOk = false;
    if (!upOk && fsOk) LittleFS.remove(server.arg("which") == "done" ? "/done.mp3" : "/coin.mp3");
  }
}

void sendMp3(const char *path, const uint8_t *data, size_t len) {
  server.sendHeader("Cache-Control", "max-age=3600");
  if (fsOk && LittleFS.exists(path)) {
    File f = LittleFS.open(path, "r");
    server.streamFile(f, "audio/mpeg");
    f.close();
    return;
  }
  server.setContentLength(len);
  server.send(200, "audio/mpeg", "");
  server.sendContent((const char *)data, len);
}

void setupWeb() {
  const char *hdrs[] = {"X-Pass"};
  server.collectHeaders(hdrs, 1);

  server.on("/", HTTP_GET, []() { server.sendHeader("Cache-Control", "no-store"); server.send(200, "text/html", PORTAL_HTML); });
  server.on("/admin", HTTP_GET, []() { server.sendHeader("Cache-Control", "no-store"); server.send(200, "text/html", ADMIN_HTML); });
  server.on("/snd.js", HTTP_GET, []() { server.send(200, "application/javascript", SND_JS); });

  server.on("/sound/coin.mp3", HTTP_GET, []() { sendMp3("/coin.mp3", COIN_MP3, COIN_MP3_LEN); });
  server.on("/sound/done.mp3", HTTP_GET, []() { sendMp3("/done.mp3", DONE_MP3, DONE_MP3_LEN); });

  server.on("/api/state", HTTP_GET, []() { sendJson(stateJson(clientIp())); });

  server.on("/api/insert", HTTP_POST, []() {
    IPAddress ip = clientIp();
    Sess *s = getSess(ip, true);
    String m;
    if (!s) m = "Cannot start from this network";
    else if (slotActive && slotIp != s->ip) m = "Coin slot is busy, please wait";
    else if (!slotActive) {
      static uint32_t lastIns = 0;
      if (millis() - lastIns > 1200 || lastIns == 0) { lastIns = millis(); slotOpen(s->ip); }   // ignore double taps
    }
    else slotLast = millis();
    sendJson(stateJson(ip, m));
  });

  server.on("/api/done", HTTP_POST, []() {
    IPAddress ip = clientIp();
    Sess *s = getSess(ip, true);
    String m;
    if (s && slotActive && slotIp == s->ip) {
      if (!slotClose(true)) m = "No coin inserted";
    }
    sendJson(stateJson(ip, m));
  });

  server.on("/api/pause", HTTP_POST, []() {
    IPAddress ip = clientIp();
    Sess *s = getSess(ip, false);
    String m;
    bool paused = false;
    if (s && s->online && !s->paused) {
      if (s->pauses > 0) { s->pauses--; s->paused = true; paused = true; }
      else m = "No pauses left";
    }
    sendJson(stateJson(ip, m));
    if (paused) { delay(300); kickIp((uint32_t)ip); }
  });

  server.on("/api/resume", HTTP_POST, []() {
    IPAddress ip = clientIp();
    Sess *s = getSess(ip, false);
    if (s && s->paused && s->secs > 0) { s->paused = false; s->online = true; }
    sendJson(stateJson(ip));
  });

  // ---------------- admin
  server.on("/api/admin/get", HTTP_GET, []() {
    if (!adminOk()) return;
    String j = "{\"mins\":[";
    for (int i = 0; i < 5; i++) { if (i) j += ","; j += String(cfg.mins[i]); }
    j += "],\"pmax\":" + String(cfg.pmax) + ",\"slotTo\":" + String(cfg.slotTo) + ",\"vol\":" + String(cfg.vol) + ",\"sndOn\":" + jb(cfg.sndOn) + ",\"spkMs\":" + String(cfg.spkMs) + ",\"spkHz\":" + String(cfg.spkHz) + ",\"fs\":" + jb(fsOk);
    j += ",\"apSsid\":\"" + jesc(cfg.apSsid) + "\",\"apPass\":\"" + jesc(cfg.apPass) + "\"";
    j += ",\"u1s\":\"" + jesc(cfg.u1s) + "\",\"u1p\":\"" + jesc(cfg.u1p) + "\",\"u2s\":\"" + jesc(cfg.u2s) + "\",\"u2p\":\"" + jesc(cfg.u2p) + "\"";
    j += ",\"adminPass\":\"" + jesc(cfg.adminPass) + "\"";
    j += ",\"sIns\":\"" + jesc(cfg.sIns) + "\",\"sCoin\":\"" + jesc(cfg.sCoin) + "\",\"sDone\":\"" + jesc(cfg.sDone) + "\",\"sEnd\":\"" + jesc(cfg.sEnd) + "\"}";
    sendJson(j);
  });

  server.on("/api/admin/status", HTTP_GET, []() {
    if (!adminOk()) return;
    bool sta = WiFi.status() == WL_CONNECTED;
    String j = "{\"sta\":" + jb(sta) + ",\"staState\":\"" + String(staStateName()) + "\"";
    j += ",\"ssid\":\"" + jesc(sta ? WiFi.SSID() : String("")) + "\",\"staIp\":\"" + (sta ? WiFi.localIP().toString() : String("")) + "\"";
    j += ",\"rssi\":" + String(sta ? WiFi.RSSI() : 0) + ",\"clients\":" + String(WiFi.softAPgetStationNum());
    j += ",\"total\":" + String(totalPesos) + ",\"slot\":" + jb(slotActive) + ",\"slotIp\":\"" + IPAddress(slotIp).toString() + "\"";
    j += ",\"up\":" + String(millis() / 1000UL) + ",\"heap\":" + String(ESP.getFreeHeap());
    j += ",\"pins\":[";
    for (int i = 0; i < 5; i++) { if (i) j += ","; j += (digitalRead(COIN_PIN[i]) == LOW) ? "1" : "0"; }
    j += "],\"sess\":[";
    bool first = true;
    for (int i = 0; i < MAXS; i++) {
      if (!sess[i].used) continue;
      if (!sess[i].online && !sess[i].paused && sess[i].secs == 0) continue;
      if (!first) j += ",";
      first = false;
      j += "{\"ip\":\"" + IPAddress(sess[i].ip).toString() + "\",\"secs\":" + String(sess[i].secs) + ",\"online\":" + jb(sess[i].online) + ",\"paused\":" + jb(sess[i].paused) + ",\"pauses\":" + String(sess[i].pauses) + "}";
    }
    j += "]}";
    sendJson(j);
  });

  server.on("/api/admin/set", HTTP_POST, []() {
    if (!adminOk()) return;
    String oldAp = cfg.apSsid + "|" + cfg.apPass;
    String oldUp = cfg.u1s + cfg.u1p + cfg.u2s + cfg.u2p;
    String ap = server.arg("apSsid"), pw = server.arg("apPass");
    if (ap.length() < 1 || ap.length() > 31) { sendJson("{\"msg\":\"WiFi name must be 1-31 characters\"}"); return; }
    if (pw.length() > 0 && pw.length() < 8) { sendJson("{\"msg\":\"Hotspot password must be 8+ chars or empty\"}"); return; }
    String adm = server.arg("adminPass");
    if (adm.length() < 1) { sendJson("{\"msg\":\"Admin password cannot be empty\"}"); return; }
    cfg.apSsid = ap; cfg.apPass = pw; cfg.adminPass = adm;
    cfg.u1s = server.arg("u1s"); cfg.u1p = server.arg("u1p");
    cfg.u2s = server.arg("u2s"); cfg.u2p = server.arg("u2p");
    for (int i = 0; i < 5; i++) cfg.mins[i] = constrain(server.arg("m" + String(i)).toInt(), 1, 1440);
    cfg.pmax = constrain(server.arg("pmax").toInt(), 0, 50);
    cfg.slotTo = constrain(server.arg("slotTo").toInt(), 10, 600);
    cfg.vol = constrain(server.arg("vol").toInt(), 0, 100);
    cfg.sndOn = server.arg("sndOn") == "1";
    cfg.spkMs = constrain(server.arg("spkMs").toInt(), 0, 5000);
    cfg.spkHz = constrain(server.arg("spkHz").toInt(), 200, 8000);
    cfg.sIns = server.arg("sIns"); cfg.sCoin = server.arg("sCoin"); cfg.sDone = server.arg("sDone"); cfg.sEnd = server.arg("sEnd");
    saveCfg();
    for (int i = 0; i < MAXS; i++) if (sess[i].used && sess[i].pauses > cfg.pmax) sess[i].pauses = cfg.pmax;
    bool apChanged = oldAp != (cfg.apSsid + "|" + cfg.apPass);
    if (apChanged) {
      sendJson("{\"msg\":\"Saved. Rebooting to apply hotspot name/password...\"}");
      delay(500); ESP.restart();
    } else {
      if (oldUp != (cfg.u1s + cfg.u1p + cfg.u2s + cfg.u2p)) { WiFi.disconnect(false, false); staState = ST_IDLE; staT = 0; }
      sendJson("{\"msg\":\"Saved!\"}");
    }
  });

  server.on("/api/admin/adj", HTTP_POST, []() {
    if (!adminOk()) return;
    IPAddress ip; ip.fromString(server.arg("ip"));
    Sess *s = findSess((uint32_t)ip);
    int m = server.arg("min").toInt();
    if (s) {
      if (m == 0) { s->secs = 0; s->online = false; s->paused = false; s->pauses = 0; kickIp(s->ip); }
      else { s->secs += m * 60; if (s->secs > 0) s->online = true; }
    }
    sendJson("{\"ok\":1}");
  });

  server.on("/api/admin/sim", HTTP_POST, []() {
    if (!adminOk()) return;
    int d = constrain(server.arg("d").toInt(), 0, 4);
    bool ok = onCoin(d);
    sendJson(ok ? "{\"msg\":\"Coin added\"}" : "{\"msg\":\"Slot is not open - press INSERT COIN first\"}");
  });

  server.on("/api/admin/upload", HTTP_POST, []() {
    if (!adminOk()) return;
    bool ok = upOk;
    upOk = false;
    if (ok) soundVer++;
    sendJson(ok ? "{\"msg\":\"MP3 saved on the ESP32\"}" : "{\"msg\":\"Upload failed (MP3 up to 300KB, storage must be available)\"}");
  }, handleUpload);

  server.on("/api/admin/rmsound", HTTP_POST, []() {
    if (!adminOk()) return;
    if (fsOk) LittleFS.remove(server.arg("which") == "done" ? "/done.mp3" : "/coin.mp3");
    soundVer++;
    sendJson("{\"msg\":\"Back to the built-in sound\"}");
  });

  server.on("/api/admin/beep", HTTP_POST, []() {
    if (!adminOk()) return;
    spkBeep();
    sendJson("{\"msg\":\"Speaker beep\"}");
  });

  server.on("/api/admin/reboot", HTTP_POST, []() {
    if (!adminOk()) return;
    sendJson("{\"msg\":\"Rebooting...\"}");
    delay(400); ESP.restart();
  });

  // captive-portal probes (Android / iOS / Windows) and everything else
  server.onNotFound([]() { redirectPortal(); });
  server.begin();
}

// ---------------------------------------------------------------- setup / loop
void setup() {
  Serial.begin(115200);

  // LEDs
  pinMode(LED_BLUE, OUTPUT); digitalWrite(LED_BLUE, HIGH);
  for (int i = 0; i < 2; i++) { pinMode(LED_SLOT[i], OUTPUT); digitalWrite(LED_SLOT[i], LOW); }

  // coin inputs: GPIO0 = common (LOW), GPIO1..5 = pulled-up inputs, coin = LOW
  pinMode(PIN_COMMON, OUTPUT); digitalWrite(PIN_COMMON, LOW);
  for (int i = 0; i < 5; i++) {
    pinMode(COIN_PIN[i], INPUT_PULLUP);
    attachInterruptArg(digitalPinToInterrupt(COIN_PIN[i]), coinISR, (void *)(intptr_t)i, FALLING);
  }

  loadCfg();

  ledcAttach(PIN_SPK, 2000, 8);
  ledcWriteTone(PIN_SPK, 0);
  fsOk = LittleFS.begin(true);
  Serial.printf("[FS] %s\n", fsOk ? "ready" : "not available (built-in sounds only)");

  WiFi.persistent(false);
  WiFi.mode(WIFI_AP_STA);
  WiFi.setSleep(false);
  WiFi.setAutoReconnect(false);
  WiFi.softAPConfig(AP_IP, AP_IP, AP_MASK);
  const char *apPw = (cfg.apPass.length() >= 8) ? cfg.apPass.c_str() : nullptr;
  WiFi.softAP(cfg.apSsid.c_str(), apPw, 1, 0, 8);
  Serial.printf("[AP] %s  %s\n", cfg.apSsid.c_str(), WiFi.softAPIP().toString().c_str());

#if defined(CONFIG_LWIP_IPV4_NAPT)
  esp_netif_t *ap = esp_netif_get_handle_from_ifkey("WIFI_AP_DEF");
  if (ap) {
    esp_err_t e = esp_netif_napt_enable(ap);
    Serial.printf("[NAT] enable -> %d\n", (int)e);
  }
#else
  Serial.println("[NAT] this ESP32 core was built without NAPT - clients will not get internet");
#endif

  dnsSrv.begin(53);
  dnsUp.begin(5353);
  setupWeb();
  staT = 0;
  blink(1);
  Serial.println("[PISO] ready");
}

void loop() {
  server.handleClient();
  dnsLoop();
  coinTask();
  tickTask();
  staTask();
  ledTask();
  spkTask();
}
