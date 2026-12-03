#include <Arduino.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <DHT.h>
#include "config.h"

WiFiClient wifiClient;
PubSubClient mqttClient(wifiClient);
DHT dht(PIN_DHT, DHT_TYPE);

struct LocalState {
  bool relayState;
  float lastTemp;
  float lastHum;
  bool dirtyState;  // true if modified locally while offline
};

LocalState gLocal = {false, 0.0f, 0.0f, false};

uint32_t lastReconnectMs = 0;
uint32_t lastSensorMs = 0;
uint32_t lastLedBlinkMs = 0;
int reconnectAttempts = 0;
bool simulateNetDrop = false;

// Debounce trackers for 2 physical buttons
struct ButtonDebouncer {
  uint8_t pin;
  int lastReading;
  int stableState;
  uint32_t lastChangeMs;
};

ButtonDebouncer btnLamp = {PIN_LAMP_BTN, HIGH, HIGH, 0};
ButtonDebouncer btnDrop = {PIN_DROP_NET_BTN, HIGH, HIGH, 0};

bool checkButtonPressed(ButtonDebouncer &btn) {
  int r = digitalRead(btn.pin);
  if (r != btn.lastReading) {
    btn.lastChangeMs = millis();
    btn.lastReading = r;
  }
  if ((millis() - btn.lastChangeMs) > DEBOUNCE_MS && r != btn.stableState) {
    btn.stableState = r;
    if (btn.stableState == LOW) {
      return true;
    }
  }
  return false;
}

void syncAllStates() {
  if (!mqttClient.connected()) return;

  mqttClient.publish(TOPIC_STATUS, "ONLINE", true);
  mqttClient.publish(TOPIC_RELAY_STATE, gLocal.relayState ? "1" : "0", true);

  float t = dht.readTemperature();
  float h = dht.readHumidity();
  if (!isnan(t) && !isnan(h)) {
    gLocal.lastTemp = t;
    gLocal.lastHum = h;
    mqttClient.publish(TOPIC_TEMP, String(t, 1).c_str(), true);
    mqttClient.publish(TOPIC_HUM, String(h, 1).c_str(), true);
  }

  gLocal.dirtyState = false;
  Serial.printf("[StateSync] Full local state synced -> Relay=%s | Temp=%.1f C | Hum=%.1f %%\n",
                gLocal.relayState ? "ON" : "OFF", gLocal.lastTemp, gLocal.lastHum);
}

void onMqttMessage(char* topic, byte* payload, unsigned int length) {
  String msg;
  for (unsigned int i = 0; i < length; i++) msg += (char)payload[i];
  msg.trim();

  if (String(topic) == TOPIC_RELAY_CMD) {
    gLocal.relayState = (msg == "1" || msg.equalsIgnoreCase("ON") || msg.equalsIgnoreCase("true"));
    digitalWrite(PIN_LAMP_LED, gLocal.relayState ? HIGH : LOW);
    mqttClient.publish(TOPIC_RELAY_STATE, gLocal.relayState ? "1" : "0", true);
    Serial.printf("[App Cmd] Lamp -> %s\n", gLocal.relayState ? "ON" : "OFF");
  }
}

void processNonBlockingReconnect() {
  if (simulateNetDrop) {
    // Blink network LED slowly to indicate simulated network outage
    if (millis() - lastLedBlinkMs >= 300) {
      lastLedBlinkMs = millis();
      digitalWrite(PIN_NET_LED, !digitalRead(PIN_NET_LED));
    }
    return;
  }

  if (WiFi.status() == WL_CONNECTED && mqttClient.connected()) {
    digitalWrite(PIN_NET_LED, HIGH);
    return;
  }

  // Blink network LED while reconnecting
  if (millis() - lastLedBlinkMs >= 200) {
    lastLedBlinkMs = millis();
    digitalWrite(PIN_NET_LED, !digitalRead(PIN_NET_LED));
  }

  uint32_t now = millis();
  if (now - lastReconnectMs < RECONNECT_INTERVAL_MS) return;
  lastReconnectMs = now;
  reconnectAttempts++;

  if (WiFi.status() != WL_CONNECTED) {
    Serial.printf("[AutoRecovery] Reconnecting WiFi (Attempt #%d)...\n", reconnectAttempts);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    return;
  }

  String cid = String(DEVICE_ID) + "-rec-" + String(random(1000, 9999));
  Serial.printf("[AutoRecovery] Reconnecting MQTT (Attempt #%d)...\n", reconnectAttempts);
  if (mqttClient.connect(cid.c_str(), TOPIC_STATUS, 0, true, "OFFLINE")) {
    reconnectAttempts = 0;
    digitalWrite(PIN_NET_LED, HIGH);
    mqttClient.subscribe(TOPIC_RELAY_CMD);
    Serial.println("[AutoRecovery] Reconnected! Synchronizing local states...");
    syncAllStates();
  }
}

void setup() {
  Serial.begin(115200);
  delay(400);
  Serial.println("\n=== LAB 8 - BTVN 2: AUTO-RECOVERY & STATE SYNC ===");

  pinMode(PIN_LAMP_LED, OUTPUT);
  pinMode(PIN_NET_LED, OUTPUT);
  pinMode(PIN_LAMP_BTN, INPUT_PULLUP);
  pinMode(PIN_DROP_NET_BTN, INPUT_PULLUP);
  digitalWrite(PIN_LAMP_LED, LOW);
  digitalWrite(PIN_NET_LED, LOW);

  dht.begin();
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  mqttClient.setServer(MQTT_BROKER, MQTT_PORT);
  mqttClient.setCallback(onMqttMessage);
}

void loop() {
  // 1. Physical Lamp Button ALWAYS works, even during network outage!
  if (checkButtonPressed(btnLamp)) {
    gLocal.relayState = !gLocal.relayState;
    digitalWrite(PIN_LAMP_LED, gLocal.relayState ? HIGH : LOW);

    if (mqttClient.connected() && !simulateNetDrop) {
      mqttClient.publish(TOPIC_RELAY_STATE, gLocal.relayState ? "1" : "0", true);
      Serial.printf("[Button] Lamp=%s (Published live)\n", gLocal.relayState ? "ON" : "OFF");
    } else {
      gLocal.dirtyState = true;
      Serial.printf("[Button OFFLINE] Lamp=%s (Queued dirtyState=true for next sync)\n",
                    gLocal.relayState ? "ON" : "OFF");
    }
  }

  // 2. Button to simulate sudden network drop / restore
  if (checkButtonPressed(btnDrop)) {
    simulateNetDrop = !simulateNetDrop;
    if (simulateNetDrop) {
      Serial.println("\n[SimNet] >>> SIMULATING SUDDEN INTERNET DISCONNECT <<<");
      mqttClient.disconnect();
      WiFi.disconnect();
    } else {
      Serial.println("\n[SimNet] >>> NETWORK RESTORED - AUTO RECOVERY STARTING <<<");
      lastReconnectMs = 0;  // trigger immediate non-blocking reconnect
    }
  }

  // 3. Non-blocking reconnect + keep-alive
  processNonBlockingReconnect();
  if (mqttClient.connected() && !simulateNetDrop) {
    mqttClient.loop();
    if (gLocal.dirtyState) {
      syncAllStates();
    }
  }

  // 4. Periodic sensor reading
  if (millis() - lastSensorMs >= SENSOR_INTERVAL_MS) {
    lastSensorMs = millis();
    float t = dht.readTemperature();
    float h = dht.readHumidity();
    if (!isnan(t) && !isnan(h)) {
      gLocal.lastTemp = t;
      gLocal.lastHum = h;
      if (mqttClient.connected() && !simulateNetDrop) {
        mqttClient.publish(TOPIC_TEMP, String(t, 1).c_str());
        mqttClient.publish(TOPIC_HUM, String(h, 1).c_str());
      }
    }
  }
}
