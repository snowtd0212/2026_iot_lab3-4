#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <DHT.h>
#include "config.h"

DHT dht(PIN_DHT, DHT_TYPE);

uint32_t lastSendMs = 0;
int lampState = 0;
int fanSpeedPct = 50;

void connectWiFi() {
  Serial.printf("[WiFi] Connecting to %s", WIFI_SSID);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  int tries = 0;
  while (WiFi.status() != WL_CONNECTED && tries < 30) {
    delay(400);
    Serial.print(".");
    tries++;
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("[WiFi] Connected! IP: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("[WiFi] Failed to connect!");
  }
}

bool httpGetRequest(const String &url, String &responseOut) {
  HTTPClient http;
  if (url.startsWith("https://")) {
    WiFiClientSecure client;
    client.setInsecure();
    http.begin(client, url);
    int code = http.GET();
    if (code > 0) {
      responseOut = http.getString();
      http.end();
      return code == 200;
    }
    http.end();
    return false;
  } else {
    http.begin(url);
    int code = http.GET();
    if (code > 0) {
      responseOut = http.getString();
      http.end();
      return code == 200;
    }
    http.end();
    return false;
  }
}

void pushSensorData(float temp, float hum, int lightLux) {
  String url = String(IOT_SERVER_URL) + "/external/api/update?token=" + BLYNK_AUTH_TOKEN +
               "&" + VPIN_TEMP + "=" + String(temp, 1) +
               "&" + VPIN_HUM + "=" + String(hum, 1) +
               "&" + VPIN_LIGHT + "=" + String(lightLux) +
               "&" + VPIN_STATUS + "=ONLINE";

  String resp;
  if (httpGetRequest(url, resp)) {
    Serial.printf("[Cloud] Pushed V0=%.1fC, V1=%.1f%%, V2=%d lux\n", temp, hum, lightLux);
    if (temp > TEMP_ALERT_LIMIT) {
      Serial.println("[ALERT] Temperature exceeded 35.0C! Triggering High Temp event...");
    }
  } else {
    Serial.println("[Cloud] Failed to push sensor data.");
  }
}

void pollControlPins() {
  String respV3, respV4;
  String urlV3 = String(IOT_SERVER_URL) + "/external/api/get?token=" + BLYNK_AUTH_TOKEN + "&" + VPIN_LAMP_SW;
  if (httpGetRequest(urlV3, respV3)) {
    respV3.trim();
    int newLamp = respV3.toInt();
    if (newLamp != lampState) {
      lampState = (newLamp != 0) ? 1 : 0;
      digitalWrite(PIN_LAMP_LED, lampState ? HIGH : LOW);
      Serial.printf("[Control] V3 updated from Dashboard -> Lamp %s\n", lampState ? "ON" : "OFF");
    }
  }

  String urlV4 = String(IOT_SERVER_URL) + "/external/api/get?token=" + BLYNK_AUTH_TOKEN + "&" + VPIN_FAN_SLIDER;
  if (httpGetRequest(urlV4, respV4)) {
    respV4.trim();
    int newFan = constrain(respV4.toInt(), 0, 100);
    if (newFan != fanSpeedPct) {
      fanSpeedPct = newFan;
      int pwm = map(fanSpeedPct, 0, 100, 0, 255);
      analogWrite(PIN_FAN_PWM, lampState ? pwm : 0);
      Serial.printf("[Control] V4 updated from Dashboard -> Fan/Dimmer %d%%\n", fanSpeedPct);
    }
  }
}

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("\n=== LAB 7: SMART ENVIRONMENT ESP32 NODE ===");

  pinMode(PIN_LAMP_LED, OUTPUT);
  pinMode(PIN_FAN_PWM, OUTPUT);
  digitalWrite(PIN_LAMP_LED, LOW);
  analogWrite(PIN_FAN_PWM, 0);

  dht.begin();
  connectWiFi();
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) {
    connectWiFi();
  }

  uint32_t now = millis();
  if (now - lastSendMs >= SEND_INTERVAL_MS) {
    lastSendMs = now;

    float h = dht.readHumidity();
    float t = dht.readTemperature();
    int adcVal = analogRead(PIN_LIGHT_ADC);
    int lux = map(adcVal, 0, 4095, 0, 1000);

    if (isnan(h) || isnan(t)) {
      Serial.println("[Sensor] DHT22 read failed!");
      return;
    }

    pushSensorData(t, h, lux);
    pollControlPins();
  }
}
