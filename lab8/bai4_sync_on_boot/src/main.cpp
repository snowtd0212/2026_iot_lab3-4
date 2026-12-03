#include <Arduino.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <DHT.h>
#include "config.h"

WiFiClient wifiClient;
PubSubClient mqttClient(wifiClient);
DHT dht(PIN_DHT, DHT_TYPE);

bool relayState = (BOOT_RELAY_DEFAULT == HIGH);
uint32_t lastSensorMs = 0;
uint32_t lastMqttTryMs = 0;

int lastBtnRead = HIGH;
int stableBtn = HIGH;
uint32_t lastDebounceMs = 0;

void syncHardwareStateToPlatform() {
  if (!mqttClient.connected()) return;
  // Read actual GPIO state directly from hardware output pin
  bool actualGpio = (digitalRead(PIN_RELAY_LED) == HIGH);
  relayState = actualGpio;

  // Publish with retained = true so App/Dashboard receives exact hardware state immediately
  mqttClient.publish(TOPIC_RELAY_STATE, actualGpio ? "1" : "0", true);
  mqttClient.publish(TOPIC_STATUS, "ONLINE", true);

  float t = dht.readTemperature();
  float h = dht.readHumidity();
  if (!isnan(t) && !isnan(h)) {
    mqttClient.publish(TOPIC_TEMP, String(t, 1).c_str(), true);
    mqttClient.publish(TOPIC_HUM, String(h, 1).c_str(), true);
  }

  Serial.printf("[SyncOnBoot] Pushed actual GPIO state to App: relay=%d (retained=true)\n",
                actualGpio ? 1 : 0);
}

// Equivalent to BLYNK_CONNECTED()
void onPlatformConnected() {
  Serial.println("[Platform] Connected! Running Sync-on-Boot sequence...");
  mqttClient.subscribe(TOPIC_RELAY_CMD);
  mqttClient.subscribe(TOPIC_SYNC_REQ);
  syncHardwareStateToPlatform();
}

void onMqttMessage(char* topic, byte* payload, unsigned int length) {
  String msg;
  for (unsigned int i = 0; i < length; i++) msg += (char)payload[i];
  msg.trim();

  String tStr(topic);
  if (tStr == TOPIC_RELAY_CMD) {
    relayState = (msg == "1" || msg.equalsIgnoreCase("ON") || msg.equalsIgnoreCase("true"));
    digitalWrite(PIN_RELAY_LED, relayState ? HIGH : LOW);
    mqttClient.publish(TOPIC_RELAY_STATE, relayState ? "1" : "0", true);
    Serial.printf("[Cmd] Relay updated from App -> %s\n", relayState ? "ON" : "OFF");
  } else if (tStr == TOPIC_SYNC_REQ) {
    Serial.println("[Sync] Received manual sync request from App.");
    syncHardwareStateToPlatform();
  }
}

void handleButton() {
  int r = digitalRead(PIN_BUTTON);
  if (r != lastBtnRead) {
    lastDebounceMs = millis();
    lastBtnRead = r;
  }
  if ((millis() - lastDebounceMs) > DEBOUNCE_MS && r != stableBtn) {
    stableBtn = r;
    if (stableBtn == LOW) {
      relayState = !relayState;
      digitalWrite(PIN_RELAY_LED, relayState ? HIGH : LOW);
      if (mqttClient.connected()) {
        mqttClient.publish(TOPIC_RELAY_STATE, relayState ? "1" : "0", true);
      }
      Serial.printf("[Button] Toggled GPIO -> %s\n", relayState ? "ON" : "OFF");
    }
  }
}

void ensureMqtt() {
  if (mqttClient.connected() || WiFi.status() != WL_CONNECTED) return;
  if (millis() - lastMqttTryMs < 3000) return;
  lastMqttTryMs = millis();

  String cid = String(DEVICE_ID) + "-boot-" + String(random(1000, 9999));
  if (mqttClient.connect(cid.c_str(), TOPIC_STATUS, 0, true, "OFFLINE")) {
    onPlatformConnected();
  }
}

void setup() {
  Serial.begin(115200);
  delay(400);
  Serial.println("\n=== LAB 8 - BAI 4: SYNC ON BOOT ===");

  pinMode(PIN_RELAY_LED, OUTPUT);
  pinMode(PIN_BUTTON, INPUT_PULLUP);
  digitalWrite(PIN_RELAY_LED, BOOT_RELAY_DEFAULT);
  Serial.printf("[Boot] Hardware GPIO %d initialized to %s\n",
                PIN_RELAY_LED, BOOT_RELAY_DEFAULT == HIGH ? "HIGH" : "LOW");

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
  handleButton();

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
