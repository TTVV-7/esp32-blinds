#include <WiFi.h>
#include <WebServer.h>
#include <AccelStepper.h>
#include <Preferences.h>
#include "secrets.h"  // defines WIFI_SSID and WIFI_PASS — see secrets.h.example

// Driver pins (DRV8825, STEP/DIR)
constexpr int PIN_STEP = 25;  // moved off GPIO12 (strapping pin caused boot loop)
constexpr int PIN_DIR  = 14;
constexpr int PIN_EN   = 27;   // DRV8825 EN is active-LOW: LOW=enabled, HIGH=disabled

// Motion tuning
constexpr float MAX_SPEED  = 1200.0f;   // steps/sec
constexpr float ACCEL      = 800.0f;    // steps/sec^2
constexpr long  STEPS_FULL_TRAVEL = 20000; // calibrate: steps from fully open -> fully closed
constexpr bool  INVERT_DIR = false;

// ---- INTERNALS ----
AccelStepper stepper(AccelStepper::DRIVER, PIN_STEP, PIN_DIR);
WebServer server(80);
Preferences prefs;

long targetPos = 0;

void saveState() {
  prefs.putLong("pos", stepper.currentPosition());
}

void handleStatus() {
  long pos = stepper.currentPosition();
  int pct = (int)((100.0f * pos) / STEPS_FULL_TRAVEL);
  String body = "{\"position\":" + String(pos) +
                ",\"target\":" + String(stepper.targetPosition()) +
                ",\"percent\":" + String(pct) +
                ",\"moving\":" + (stepper.distanceToGo() != 0 ? "true" : "false") + "}";
  server.send(200, "application/json", body);
}

void moveTo(long pos) {
  pos = constrain(pos, 0L, STEPS_FULL_TRAVEL);
  digitalWrite(PIN_EN, LOW); // enable driver
  stepper.moveTo(pos);
}

void handleOpen()  { moveTo(0); server.send(200, "text/plain", "opening"); }
void handleClose() { moveTo(STEPS_FULL_TRAVEL); server.send(200, "text/plain", "closing"); }
void handleStop()  { stepper.stop(); server.send(200, "text/plain", "stopping"); }

void handleSet() {
  if (!server.hasArg("pct")) { server.send(400, "text/plain", "missing pct"); return; }
  int pct = server.arg("pct").toInt();
  pct = constrain(pct, 0, 100);
  moveTo((long)((pct / 100.0f) * STEPS_FULL_TRAVEL));
  server.send(200, "text/plain", "moving to " + String(pct) + "%");
}

void handleCalibrateHere() {
  // Call when blinds are physically at "open" position to zero the counter.
  stepper.setCurrentPosition(0);
  saveState();
  server.send(200, "text/plain", "zeroed");
}

void handleRoot() {
  server.send(200, "text/html",
    "<h2>Blinds</h2>"
    "<p><a href=/open>Open</a> | <a href=/close>Close</a> | <a href=/stop>Stop</a></p>"
    "<p><a href='/set?pct=25'>25%</a> <a href='/set?pct=50'>50%</a> <a href='/set?pct=75'>75%</a></p>"
    "<p><a href=/status>status</a> | <a href=/calibrate>zero here</a></p>");
}

void setup() {
  Serial.begin(115200);

  pinMode(PIN_EN, OUTPUT);
  digitalWrite(PIN_EN, HIGH); // start disabled (no twitching during boot/WiFi connect)

  stepper.setMaxSpeed(MAX_SPEED);
  stepper.setAcceleration(ACCEL);
  stepper.setPinsInverted(INVERT_DIR, false, false);

  prefs.begin("blinds", false);
  stepper.setCurrentPosition(prefs.getLong("pos", 0));

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("Connecting WiFi");
  while (WiFi.status() != WL_CONNECTED) { delay(300); Serial.print("."); }
  Serial.println();
  Serial.print("IP: "); Serial.println(WiFi.localIP());

  server.on("/", handleRoot);
  server.on("/open", handleOpen);
  server.on("/close", handleClose);
  server.on("/stop", handleStop);
  server.on("/set", handleSet);
  server.on("/status", handleStatus);
  server.on("/calibrate", handleCalibrateHere);
  server.begin();
}

void loop() {
  server.handleClient();
  stepper.run();

  // Persist position and disable driver after each move completes
  static bool wasMoving = false;
  bool moving = stepper.distanceToGo() != 0;
  if (wasMoving && !moving) {
    delay(50); // let coils settle before cutting current
    saveState();
    digitalWrite(PIN_EN, HIGH); // disable driver (cool & quiet when idle)
  }
  wasMoving = moving;
}
