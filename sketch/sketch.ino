#include <WiFi.h>
#include <WiFiMulti.h>
#include <WebServer.h>

WiFiMulti wifiMulti;
WebServer server(80);

// ===== MOTOR PINS (2-input driver: L9110S or DRV8833) =====
const int IN1_PIN = 4;   // -> driver input A (IA / IN1)
const int IN2_PIN = 3;   // -> driver input B (IB / IN2)

int dir = 0;             // 1 = forward, -1 = backward, 0 = stop
int speedPct = 60;       // 0 to 100

const char PAGE[] PROGMEM = R"rawliteral(
<!DOCTYPE html><html><head>
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Motor Control</title>
<style>
body{font-family:sans-serif;text-align:center;margin-top:30px}
button{font-size:22px;padding:18px 30px;margin:8px;border:0;border-radius:12px}
input{width:80%}
</style></head><body>
<h1>Motor Control</h1>
<p id="s">...</p>
<button onclick="c('fwd')">FORWARD</button><br>
<button onclick="c('stop')">STOP</button><br>
<button onclick="c('back')">BACKWARD</button>
<h3>Speed: <span id="v">60</span>%</h3>
<input type="range" min="0" max="100" value="60" id="r"
 oninput="v.innerText=this.value" onchange="c('speed?v='+this.value)">
<script>
function c(x){fetch('/'+x).then(r=>r.text()).then(t=>s.innerText=t)}
c('status');
</script></body></html>
)rawliteral";

void applyMotor() {
  int duty = map(speedPct, 0, 100, 0, 255);
  if (dir == 0 || speedPct == 0) {
    ledcWrite(IN1_PIN, 0);
    ledcWrite(IN2_PIN, 0);
    return;
  }
  ledcWrite(IN1_PIN, dir == 1 ? duty : 0);
  ledcWrite(IN2_PIN, dir == -1 ? duty : 0);
}

void setDir(int d) {
  if (d != dir && dir != 0) {          // brief pause when reversing
    dir = 0;
    applyMotor();
    delay(150);
  }
  dir = d;
  applyMotor();
}

String statusText() {
  String d = dir == 1 ? "FORWARD" : (dir == -1 ? "BACKWARD" : "STOPPED");
  return d + " at " + String(speedPct) + "%";
}

void setup() {
  ledcAttach(IN1_PIN, 1000, 8);        // 1 kHz PWM, 8-bit
  ledcAttach(IN2_PIN, 1000, 8);
  applyMotor();

  WiFi.mode(WIFI_AP_STA);

  // Own hotspot: name, password (8+ chars), channel, hidden, max clients
  WiFi.softAP("ESP32C3-Control", "12345678", 1, 0, 8);

  // Other WiFi networks to join (add as many as you want, or delete these)
  wifiMulti.addAP("HomeWiFi1", "password1");
  wifiMulti.addAP("PhoneHotspot", "password2");

  server.on("/", []() { server.send(200, "text/html", PAGE); });
  server.on("/fwd", []() { setDir(1); server.send(200, "text/plain", statusText()); });
  server.on("/back", []() { setDir(-1); server.send(200, "text/plain", statusText()); });
  server.on("/stop", []() { setDir(0); server.send(200, "text/plain", statusText()); });
  server.on("/speed", []() {
    if (server.hasArg("v")) speedPct = constrain(server.arg("v").toInt(), 0, 100);
    applyMotor();
    server.send(200, "text/plain", statusText());
  });
  server.on("/status", []() { server.send(200, "text/plain", statusText()); });
  server.begin();
}

unsigned long lastTry = 0;

void loop() {
  server.handleClient();
  if (WiFi.status() != WL_CONNECTED && millis() - lastTry > 10000) {
    lastTry = millis();
    wifiMulti.run();
  }
}
