#include <Arduino.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <DHT.h>
#include "config.h"

WiFiClient wifiClient;
PubSubClient mqttClient(wifiClient);
DHT dht(PIN_DHT, DHT_TYPE);

bool lampState = false;
int dimmerPct = 80;

int lastBtnRead = HIGH;
int stableBtnState = HIGH;
uint32_t lastDebounceMs = 0;
uint32_t lastSensorMs = 0;
uint32_t lastMqttTryMs = 0;

void applyLampOutputs() {
  digitalWrite(PIN_LAMP_LED, lampState ? HIGH : LOW);
  int pwm = lampState ? map(dimmerPct, 0, 100, 0, 255) : 0;
  analogWrite(PIN_DIMMER_LED, pwm);
}

void publishLampState(const char* source) {
  if (!mqttClient.connected()) return;
  mqttClient.publish(TOPIC_RELAY_STATE, lampState ? "1" : "0", true);
  mqttClient.publish(TOPIC_DIMMER_STATE, String(dimmerPct).c_str(), true);
  Serial.printf("[2-Way Sync] Source=%s -> Lamp=%s | Dimmer=%d%%\n",
                source, lampState ? "ON" : "OFF", dimmerPct);
}

void onMqttMessage(char* topic, byte* payload, unsigned int length) {
  String msg;
  for (unsigned int i = 0; i < length; i++) msg += (char)payload[i];
  msg.trim();

  String tStr(topic);
  if (tStr == TOPIC_RELAY_CMD) {
    bool requested = (msg == "1" || msg.equalsIgnoreCase("ON") || msg.equalsIgnoreCase("true"));
    if (requested != lampState) {
      lampState = requested;
      applyLampOutputs();
      publishLampState("APP_SWITCH");
    }
  } else if (tStr == TOPIC_DIMMER_CMD) {
    int requestedPct = constrain(msg.toInt(), 0, 100);
    if (requestedPct != dimmerPct) {
      dimmerPct = requestedPct;
      applyLampOutputs();
      publishLampState("APP_SLIDER");
    }
  }
}

void handlePhysicalButton() {
  int reading = digitalRead(PIN_PHYSICAL_BTN);
  if (reading != lastBtnRead) {
    lastDebounceMs = millis();
    lastBtnRead = reading;
  }

  if ((millis() - lastDebounceMs) > DEBOUNCE_MS) {
    if (reading != stableBtnState) {
      stableBtnState = reading;
      if (stableBtnState == LOW) {
        lampState = !lampState;
        applyLampOutputs();
        publishLampState("PHYSICAL_BUTTON");
      }
    }
  }
}

void ensureMqtt() {
  if (mqttClient.connected() || WiFi.status() != WL_CONNECTED) return;
  if (millis() - lastMqttTryMs < 3000) return;
  lastMqttTryMs = millis();

  String cid = String(DEVICE_ID) + "-2way-" + String(random(1000, 9999));
  if (mqttClient.connect(cid.c_str(), TOPIC_STATUS, 0, true, "OFFLINE")) {
    mqttClient.publish(TOPIC_STATUS, "ONLINE", true);
    mqttClient.subscribe(TOPIC_RELAY_CMD);
    mqttClient.subscribe(TOPIC_DIMMER_CMD);
    publishLampState("SYNC_ON_BOOT");
  }
}

void setup() {
  Serial.begin(115200);
  delay(400);
  Serial.println("\n=== LAB 8 - BTVN 1: TWO-WAY LAMP CONTROL & MONITORING ===");

  pinMode(PIN_LAMP_LED, OUTPUT);
  pinMode(PIN_DIMMER_LED, OUTPUT);
  pinMode(PIN_PHYSICAL_BTN, INPUT_PULLUP);
  applyLampOutputs();

  dht.begin();
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  while (WiFi.status() != WL_CONNECTED) {
    delay(300);
    Serial.print(".");
  }
  Serial.printf("\n[WiFi] Connected! IP: %s\n", WiFi.localIP().toString().c_str());

  mqttClient.setServer(MQTT_BROKER, MQTT_PORT);
  mqttClient.setCallback(onMqttMessage);
}

void loop() {
  ensureMqtt();
  mqttClient.loop();
  handlePhysicalButton();

  if (millis() - lastSensorMs >= SENSOR_INTERVAL_MS) {
    lastSensorMs = millis();
    float t = dht.readTemperature();
    float h = dht.readHumidity();
    if (!isnan(t) && !isnan(h) && mqttClient.connected()) {
      mqttClient.publish(TOPIC_TEMP, String(t, 1).c_str());
      mqttClient.publish(TOPIC_HUM, String(h, 1).c_str());
    }
  }
}
