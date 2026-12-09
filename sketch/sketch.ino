#include <WiFi.h>
#include <WiFiMulti.h>
#include <WebServer.h>

WiFiMulti wifiMulti;
WebServer server(80);

const int LED_PIN = 8;          // Super Mini onboard LED (active LOW)
bool ledOn = false;

const char PAGE[] PROGMEM = R"rawliteral(
<!DOCTYPE html><html><head>
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>ESP32-C3</title>
<style>
body{font-family:sans-serif;text-align:center;margin-top:40px}
button{font-size:24px;padding:20px 40px;margin:10px;border:0;border-radius:12px}
</style></head><body>
<h1>ESP32-C3 Control</h1>
<p id="s">...</p>
<button onclick="f('on')">ON</button>
<button onclick="f('off')">OFF</button>
<script>
function f(x){fetch('/'+x).then(r=>r.text()).then(t=>s.innerText='LED: '+t)}
f('status');
</script></body></html>
)rawliteral";

void setLed(bool on) {
  ledOn = on;
  digitalWrite(LED_PIN, on ? LOW : HIGH);
}

void setup() {
  pinMode(LED_PIN, OUTPUT);
  setLed(false);

  WiFi.mode(WIFI_AP_STA);

  // Own hotspot: name, password (8+ chars), channel, hidden, max clients
  WiFi.softAP("ARCHER STUDIOZ", "archer12345", 1, 0, 8);

  // Other WiFi networks to join (add as many as you want)
  wifiMulti.addAP("Free wifi 2.4g", "password1");
  wifiMulti.addAP("Free wifi 5g", "password2");

  server.on("/", []() { server.send(200, "text/html", PAGE); });
  server.on("/on", []() { setLed(true); server.send(200, "text/plain", "ON"); });
  server.on("/off", []() { setLed(false); server.send(200, "text/plain", "OFF"); });
  server.on("/status", []() { server.send(200, "text/plain", ledOn ? "ON" : "OFF"); });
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
