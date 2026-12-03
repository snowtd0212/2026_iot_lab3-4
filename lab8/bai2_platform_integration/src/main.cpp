#include <Arduino.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <DHT.h>
#include "config.h"

WiFiClient wifiClient;
PubSubClient mqttClient(wifiClient);
DHT dht(PIN_DHT, DHT_TYPE);

bool relayState = false;
uint32_t lastSensorMs = 0;
uint32_t lastMqttTryMs = 0;

void onMqttMessage(char* topic, byte* payload, unsigned int length) {
  String msg;
  for (unsigned int i = 0; i < length; i++) {
    msg += (char)payload[i];
  }
  msg.trim();
  Serial.printf("[MQTT RX] %s -> %s\n", topic, msg.c_str());

  if (String(topic) == TOPIC_RELAY_CMD) {
    relayState = (msg == "1" || msg.equalsIgnoreCase("ON") || msg.equalsIgnoreCase("true"));
    digitalWrite(PIN_RELAY_LED, relayState ? HIGH : LOW);
    Serial.printf("[Hardware] Relay/LED set to %s\n", relayState ? "ON" : "OFF");
  }
}

void setupWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.printf("[WiFi] Connecting to %s", WIFI_SSID);
  while (WiFi.status() != WL_CONNECTED) {
    delay(300);
    Serial.print(".");
  }
  Serial.printf("\n[WiFi] Connected! IP: %s\n", WiFi.localIP().toString().c_str());
}

void setupPlatform() {
  mqttClient.setServer(MQTT_BROKER, MQTT_PORT);
  mqttClient.setCallback(onMqttMessage);
}

void ensurePlatformConnected() {
  if (mqttClient.connected()) return;
  uint32_t now = millis();
  if (now - lastMqttTryMs < 3000) return;
  lastMqttTryMs = now;

  String clientId = String(DEVICE_ID) + "-" + String(random(1000, 9999));
  Serial.printf("[MQTT] Connecting to %s:%d as %s...\n", MQTT_BROKER, MQTT_PORT, clientId.c_str());
  if (mqttClient.connect(clientId.c_str(), TOPIC_STATUS, 0, true, "OFFLINE")) {
    Serial.println("[MQTT] Connected!");
    mqttClient.publish(TOPIC_STATUS, "ONLINE", true);
    mqttClient.subscribe(TOPIC_RELAY_CMD);
  } else {
    Serial.printf("[MQTT] Connect failed, rc=%d\n", mqttClient.state());
  }
}

void setup() {
  Serial.begin(115200);
  delay(400);
  Serial.println("\n=== LAB 8 - BAI 2: PLATFORM INTEGRATION ===");

  pinMode(PIN_RELAY_LED, OUTPUT);
  pinMode(PIN_BUTTON, INPUT_PULLUP);
  digitalWrite(PIN_RELAY_LED, LOW);

  dht.begin();
  setupWiFi();
  setupPlatform();
}

void loop() {
  // Non-blocking platform keep-alive (client.loop())
  if (WiFi.status() == WL_CONNECTED) {
    ensurePlatformConnected();
    mqttClient.loop();
  }

  // Non-blocking sensor read task
  uint32_t now = millis();
  if (now - lastSensorMs >= SENSOR_INTERVAL_MS) {
    lastSensorMs = now;
    float t = dht.readTemperature();
    float h = dht.readHumidity();
    if (!isnan(t) && !isnan(h)) {
      Serial.printf("[Sensor] Temp=%.1f C | Hum=%.1f %% | MQTT=%s\n",
                    t, h, mqttClient.connected() ? "UP" : "DOWN");
      if (mqttClient.connected()) {
        mqttClient.publish(TOPIC_TEMP, String(t, 1).c_str());
        mqttClient.publish(TOPIC_HUM, String(h, 1).c_str());
      }
    }
  }
}
