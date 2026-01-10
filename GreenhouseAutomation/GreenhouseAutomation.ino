/*
 * ESP32 greenhouse controller
 * Cools with a fan, waters by soil moisture and switches a grow light.
 * Every output can be left automatic or forced on or off from the web page.
 */
#include <WiFi.h>
#include <ESPAsyncWebServer.h>
#include <ArduinoJson.h>
#include <DHT.h>
#include "page.h"

const char *AP_SSID = "Greenhouse-ESP32";
const char *AP_PASSWORD = "change-me-123";  // 8 characters or more

constexpr uint8_t DHT_PIN = 4;    // GPIO34-39 are input-only and cannot talk to a DHT22
constexpr uint8_t SOIL_PIN = 35;  // ADC1

// Soil probe calibration: read the serial output with the probe in dry air, then in water.
constexpr float SOIL_DRY_MV = 2600, SOIL_WET_MV = 1100;

constexpr float FAN_ON_C = 30, FAN_OFF_C = 27;
constexpr float WATER_BELOW_PCT = 35, WATER_UNTIL_PCT = 55;
constexpr uint32_t PUMP_MAX_RUN_MS = 30000;   // never flood the bed if the probe is wrong
constexpr uint32_t PUMP_REST_MS = 5UL * 60000;  // let water soak in before measuring again
constexpr uint32_t SAMPLE_MS = 2000;

enum Mode : uint8_t { MODE_OFF, MODE_ON, MODE_AUTO };
struct Output {
  const char *name;
  uint8_t pin;
  Mode mode;
  bool on;
};
Output fan{"fan", 19, MODE_AUTO, false};
Output pump{"pump", 18, MODE_AUTO, false};
Output light{"light", 5, MODE_OFF, false};

DHT dht(DHT_PIN, DHT22);
AsyncWebServer server(80);
float temperature = NAN, humidity = NAN, soil = NAN;

const char *modeName(Mode mode) {
  return mode == MODE_AUTO ? "auto" : mode == MODE_ON ? "on" : "off";
}

void drive(Output &output, bool on) {
  if (output.on != on) Serial.printf("%s %s\n", output.name, on ? "on" : "off");
  output.on = on;
  digitalWrite(output.pin, on ? HIGH : LOW);
}

float readSoilPercent() {
  uint32_t mv = 0;
  for (int i = 0; i < 16; i++) mv += analogReadMilliVolts(SOIL_PIN);
  mv /= 16;
  if (mv < 100 || mv > 3100) return NAN;  // probe unplugged or shorted
  return constrain((SOIL_DRY_MV - mv) / (SOIL_DRY_MV - SOIL_WET_MV) * 100.0f, 0.0f, 100.0f);
}

void runFan() {
  bool on = fan.on;
  if (fan.mode != MODE_AUTO) on = fan.mode == MODE_ON;
  else if (temperature >= FAN_ON_C) on = true;
  else if (temperature <= FAN_OFF_C) on = false;  // a failed reading (NaN) leaves the fan as it is
  drive(fan, on);
}

void runPump() {
  static uint32_t startedAt = 0, stoppedAt = 0;
  static bool rested = true;
  const uint32_t now = millis();
  if (!rested && now - stoppedAt >= PUMP_REST_MS) rested = true;

  bool on = pump.on;
  if (pump.mode != MODE_AUTO) on = pump.mode == MODE_ON;
  else if (isnan(soil) || soil >= WATER_UNTIL_PCT) on = false;
  else if (soil < WATER_BELOW_PCT) on = pump.on || rested;

  if (pump.on && now - startedAt >= PUMP_MAX_RUN_MS) {
    on = false;
    if (pump.mode == MODE_ON) pump.mode = MODE_OFF;
  }
  if (on && !pump.on) startedAt = now;
  if (!on && pump.on) {
    stoppedAt = now;
    rested = false;
  }
  drive(pump, on);
}

void setup() {
  Serial.begin(115200);
  for (Output *output : {&fan, &pump, &light}) {
    digitalWrite(output->pin, LOW);
    pinMode(output->pin, OUTPUT);
  }
  dht.begin();

  WiFi.softAP(AP_SSID, AP_PASSWORD);
  Serial.printf("Join Wi-Fi \"%s\" and open http://%s\n", AP_SSID, WiFi.softAPIP().toString().c_str());

  server.on("/", HTTP_GET, [](AsyncWebServerRequest *request) {
    request->send(200, "text/html", PAGE);
  });
  server.on("/api/state", HTTP_GET, [](AsyncWebServerRequest *request) {
    JsonDocument doc;
    doc["temperature"] = temperature;
    doc["humidity"] = humidity;
    doc["soil"] = soil;
    for (Output *output : {&fan, &pump, &light}) {
      doc[output->name]["on"] = output->on;
      doc[output->name]["mode"] = modeName(output->mode);
    }
    String body;
    serializeJson(doc, body);
    request->send(200, "application/json", body);
  });
  server.on("/api/device", HTTP_POST, [](AsyncWebServerRequest *request) {
    if (!request->hasParam("name", true) || !request->hasParam("mode", true)) {
      request->send(400, "text/plain", "Choose a device and a mode.");
      return;
    }
    const String name = request->getParam("name", true)->value();
    const String mode = request->getParam("mode", true)->value();
    for (Output *output : {&fan, &pump, &light}) {
      if (name != output->name) continue;
      if (mode == "on") output->mode = MODE_ON;
      else if (mode == "off") output->mode = MODE_OFF;
      else if (mode == "auto" && output != &light) output->mode = MODE_AUTO;
      else break;
      request->send(200, "text/plain", "Saved.");
      return;
    }
    request->send(400, "text/plain", "That device or mode does not exist.");
  });
  server.begin();
}

void loop() {
  static uint32_t lastSample = -SAMPLE_MS;
  if (millis() - lastSample >= SAMPLE_MS) {
    lastSample = millis();
    temperature = dht.readTemperature();
    humidity = dht.readHumidity();
    soil = readSoilPercent();
  }
  runFan();
  runPump();
  drive(light, light.mode == MODE_ON);
  delay(50);
}
