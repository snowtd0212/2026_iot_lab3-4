#include <Arduino.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <DHT.h>
#include "config.h"

WiFiClient wifiClient;
PubSubClient mqttClient(wifiClient);
DHT dht(PIN_DHT, DHT_TYPE);

bool relayState = false;
int lastButtonReading = HIGH;
int stableButtonState = HIGH;
uint32_t lastDebounceMs = 0;
uint32_t lastSensorMs = 0;
uint32_t lastMqttTryMs = 0;

void publishRelayState(const char* source) {
  if (!mqttClient.connected()) return;
  const char* payload = relayState ? "1" : "0";
  bool ok = mqttClient.publish(TOPIC_RELAY_STATE, payload, true);
  Serial.printf("[Publish Immediate] (%s) %s -> %s (%s)\n",
                source, TOPIC_RELAY_STATE, payload, ok ? "OK" : "FAIL");
}

void sendSensorData() {
  if (!mqttClient.connected()) return;
  float t = dht.readTemperature();
  float h = dht.readHumidity();
  if (isnan(t) || isnan(h)) {
    Serial.println("[Sensor] DHT22 read failed!");
    return;
  }
  mqttClient.publish(TOPIC_TEMP, String(t, 1).c_str());
  mqttClient.publish(TOPIC_HUM, String(h, 1).c_str());
  Serial.printf("[Sensor] Published Temp=%.1f C, Hum=%.1f %%\n", t, h);
}

void onMqttMessage(char* topic, byte* payload, unsigned int length) {
  String msg;
  for (unsigned int i = 0; i < length; i++) msg += (char)payload[i];
  msg.trim();

  if (String(topic) == TOPIC_RELAY_CMD) {
    bool newState = (msg == "1" || msg.equalsIgnoreCase("ON") || msg.equalsIgnoreCase("true"));
    if (newState != relayState) {
      relayState = newState;
      digitalWrite(PIN_RELAY_LED, relayState ? HIGH : LOW);
      publishRelayState("APP_CMD");
    }
  }
}

void handlePhysicalButton() {
  int reading = digitalRead(PIN_BUTTON);
  if (reading != lastButtonReading) {
    lastDebounceMs = millis();
    lastButtonReading = reading;
  }
  if ((millis() - lastDebounceMs) > DEBOUNCE_MS) {
    if (reading != stableButtonState) {
      stableButtonState = reading;
      if (stableButtonState == LOW) {
        relayState = !relayState;
        digitalWrite(PIN_RELAY_LED, relayState ? HIGH : LOW);
        Serial.printf("[Button] Physical press -> LED is now %s\n", relayState ? "ON" : "OFF");
        // Immediately publish state change to platform
        publishRelayState("PHYSICAL_BTN");
      }
    }
  }
}

void ensureMqtt() {
  if (mqttClient.connected() || WiFi.status() != WL_CONNECTED) return;
  uint32_t now = millis();
  if (now - lastMqttTryMs < 3000) return;
  lastMqttTryMs = now;

  String cid = String(DEVICE_ID) + "-" + String(random(1000, 9999));
  if (mqttClient.connect(cid.c_str(), TOPIC_STATUS, 0, true, "OFFLINE")) {
    mqttClient.publish(TOPIC_STATUS, "ONLINE", true);
    mqttClient.subscribe(TOPIC_RELAY_CMD);
    Serial.println("[MQTT] Connected & subscribed.");
  }
}

void setup() {
  Serial.begin(115200);
  delay(400);
  Serial.println("\n=== LAB 8 - BAI 3: PUBLISH ON STATE CHANGE ===");

  pinMode(PIN_RELAY_LED, OUTPUT);
  pinMode(PIN_BUTTON, INPUT_PULLUP);
  digitalWrite(PIN_RELAY_LED, LOW);

  dht.begin();
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  while (WiFi.status() != WL_CONNECTED) {
    delay(300);
    Serial.print(".");
  }
  Serial.printf("\n[WiFi] IP: %s\n", WiFi.localIP().toString().c_str());

  mqttClient.setServer(MQTT_BROKER, MQTT_PORT);
  mqttClient.setCallback(onMqttMessage);
}

void loop() {
  ensureMqtt();
  mqttClient.loop();
  handlePhysicalButton();

  if (millis() - lastSensorMs >= SENSOR_INTERVAL_MS) {
    lastSensorMs = millis();
    sendSensorData();
  }
}
