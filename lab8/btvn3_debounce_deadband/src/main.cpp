#include <Arduino.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <DHT.h>
#include <math.h>
#include "config.h"

WiFiClient wifiClient;
PubSubClient mqttClient(wifiClient);
DHT dht(PIN_DHT, DHT_TYPE);

bool relayState = false;
bool pendingRelayPublish = false;
uint32_t lastBtnPublishMs = 0;

// Non-blocking debounce state
int lastBtnRead = HIGH;
int stableBtnState = HIGH;
uint32_t lastDebounceMs = 0;
uint32_t rawEdgesDetected = 0;
uint32_t debouncedPresses = 0;

// Dead-band sensor state
float lastPublishedTemp = NAN;
float lastPublishedHum = NAN;
uint32_t lastSampleMs = 0;
uint32_t lastHeartbeatMs = 0;
uint32_t lastMqttTryMs = 0;
uint32_t txSentCount = 0;
uint32_t txSkippedCount = 0;

void processButtonWithDebounceAndThrottle() {
  int reading = digitalRead(PIN_BUTTON);
  if (reading != lastBtnRead) {
    lastDebounceMs = millis();
    lastBtnRead = reading;
    rawEdgesDetected++;
  }

  if ((millis() - lastDebounceMs) > DEBOUNCE_DELAY_MS) {
    if (reading != stableBtnState) {
      stableBtnState = reading;
      if (stableBtnState == LOW) {
        debouncedPresses++;
        relayState = !relayState;
        digitalWrite(PIN_LAMP_LED, relayState ? HIGH : LOW);
        pendingRelayPublish = true;
        Serial.printf("[Debounce] Clean press #%lu (raw edges=%lu) -> Lamp=%s\n",
                      (unsigned long)debouncedPresses,
                      (unsigned long)rawEdgesDetected,
                      relayState ? "ON" : "OFF");
      }
    }
  }

  // Throttle outgoing relay state publishes
  if (pendingRelayPublish && mqttClient.connected()) {
    uint32_t now = millis();
    if (now - lastBtnPublishMs >= MIN_BTN_PUBLISH_MS) {
      lastBtnPublishMs = now;
      pendingRelayPublish = false;
      mqttClient.publish(TOPIC_RELAY_STATE, relayState ? "1" : "0", true);
      Serial.printf("[Throttle] Published relay=%d\n", relayState ? 1 : 0);
    }
  }
}

void processSensorDeadband() {
  uint32_t now = millis();
  if (now - lastSampleMs < SENSOR_SAMPLE_MS) return;
  lastSampleMs = now;

  float t = dht.readTemperature();
  float h = dht.readHumidity();
  if (isnan(t) || isnan(h)) {
    Serial.println("[Sensor] Read failed!");
    return;
  }

  bool firstSend = isnan(lastPublishedTemp) || isnan(lastPublishedHum);
  bool tempChanged = firstSend || (fabsf(t - lastPublishedTemp) >= TEMP_DEADBAND_C);
  bool humChanged = firstSend || (fabsf(h - lastPublishedHum) >= HUM_DEADBAND_PCT);
  bool heartbeatDue = (now - lastHeartbeatMs >= HEARTBEAT_INTERVAL_MS);

  if (tempChanged || humChanged || heartbeatDue) {
    if (mqttClient.connected()) {
      mqttClient.publish(TOPIC_TEMP, String(t, 1).c_str());
      mqttClient.publish(TOPIC_HUM, String(h, 1).c_str());
    }
    lastPublishedTemp = t;
    lastPublishedHum = h;
    lastHeartbeatMs = now;
    txSentCount++;

    const char* reason = firstSend ? "INIT" : (heartbeatDue ? "HEARTBEAT" : "DEADBAND_EXCEEDED");
    Serial.printf("[DeadBand TX #%lu | %s] Temp=%.1f C | Hum=%.1f %%\n",
                  (unsigned long)txSentCount, reason, t, h);
  } else {
    txSkippedCount++;
    uint32_t total = txSentCount + txSkippedCount;
    float savedPct = total > 0 ? (100.0f * txSkippedCount / total) : 0.0f;
    Serial.printf("[DeadBand SKIP #%lu] dT=%.2f (<%.1f), dH=%.2f (<%.1f) | Saved=%.1f%%\n",
                  (unsigned long)txSkippedCount,
                  fabsf(t - lastPublishedTemp), TEMP_DEADBAND_C,
                  fabsf(h - lastPublishedHum), HUM_DEADBAND_PCT,
                  savedPct);
  }
}

void onMqttMessage(char* topic, byte* payload, unsigned int length) {
  String msg;
  for (unsigned int i = 0; i < length; i++) msg += (char)payload[i];
  msg.trim();

  if (String(topic) == TOPIC_RELAY_CMD) {
    relayState = (msg == "1" || msg.equalsIgnoreCase("ON") || msg.equalsIgnoreCase("true"));
    digitalWrite(PIN_LAMP_LED, relayState ? HIGH : LOW);
    mqttClient.publish(TOPIC_RELAY_STATE, relayState ? "1" : "0", true);
    Serial.printf("[App Cmd] Lamp -> %s\n", relayState ? "ON" : "OFF");
  }
}

void ensureMqtt() {
  if (mqttClient.connected() || WiFi.status() != WL_CONNECTED) return;
  if (millis() - lastMqttTryMs < 3000) return;
  lastMqttTryMs = millis();

  String cid = String(DEVICE_ID) + "-opt-" + String(random(1000, 9999));
  if (mqttClient.connect(cid.c_str(), TOPIC_STATUS, 0, true, "OFFLINE")) {
    mqttClient.publish(TOPIC_STATUS, "ONLINE", true);
    mqttClient.subscribe(TOPIC_RELAY_CMD);
    Serial.println("[MQTT] Connected.");
  }
}

void setup() {
  Serial.begin(115200);
  delay(400);
  Serial.println("\n=== LAB 8 - BTVN 3: DEBOUNCE, THROTTLING & DEAD-BAND FILTERING ===");

  pinMode(PIN_LAMP_LED, OUTPUT);
  pinMode(PIN_BUTTON, INPUT_PULLUP);
  digitalWrite(PIN_LAMP_LED, LOW);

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
  processButtonWithDebounceAndThrottle();
  processSensorDeadband();
}
