#include <Arduino.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include "config.h"

WiFiClient wifiClient;
PubSubClient mqttClient(wifiClient);

bool relayState = false;
uint32_t lastMqttTryMs = 0;
uint32_t lastPublishMs = 0;
uint32_t lastProbeMs = 0;

uint32_t probeSentUs = 0;
uint32_t probeSeq = 0;
bool probePending = false;

void onMqttMessage(char* topic, byte* payload, unsigned int length) {
  uint32_t rxUs = micros();
  String msg;
  for (unsigned int i = 0; i < length; i++) msg += (char)payload[i];
  msg.trim();

  String tStr(topic);
  if (tStr == TOPIC_RELAY_CMD) {
    // Support either "1"/"0" or "<cmd_id>:<0|1>" for latency tracking
    String cmdId = "direct";
    String valStr = msg;
    int sep = msg.indexOf(':');
    if (sep > 0) {
      cmdId = msg.substring(0, sep);
      valStr = msg.substring(sep + 1);
    }

    relayState = (valStr == "1" || valStr.equalsIgnoreCase("ON") || valStr.equalsIgnoreCase("true"));
    digitalWrite(PIN_RELAY_LED, relayState ? HIGH : LOW);

    uint32_t nowMs = millis();
    if (nowMs - lastPublishMs >= MIN_PUBLISH_INTERVAL_MS) {
      lastPublishMs = nowMs;
      mqttClient.publish(TOPIC_RELAY_STATE, relayState ? "1" : "0", true);
      String ackPayload = cmdId + ":" + String(relayState ? 1 : 0);
      mqttClient.publish(TOPIC_RELAY_ACK, ackPayload.c_str());
    }

    uint32_t execUs = micros() - rxUs;
    Serial.printf("[Feedback] cmd=%s | relay=%s | Firmware Exec+Ack Latency=%lu us\n",
                  cmdId.c_str(), relayState ? "ON" : "OFF", (unsigned long)execUs);
  } else if (tStr == TOPIC_LOOPBACK_PROBE && probePending) {
    uint32_t rttMs = (rxUs - probeSentUs) / 1000UL;
    probePending = false;
    Serial.printf("[RTT Probe #%lu] Broker Round-Trip Latency = %lu ms | Payload=%s\n",
                  (unsigned long)probeSeq, (unsigned long)rttMs, msg.c_str());
  }
}

void sendLoopbackProbe() {
  if (!mqttClient.connected()) return;
  probeSeq++;
  probeSentUs = micros();
  probePending = true;
  String p = "PROBE_" + String(probeSeq);
  mqttClient.publish(TOPIC_LOOPBACK_PROBE, p.c_str());
  Serial.printf("[RTT Probe #%lu] Sent -> waiting echo from broker...\n", (unsigned long)probeSeq);
}

void ensureMqtt() {
  if (mqttClient.connected() || WiFi.status() != WL_CONNECTED) return;
  if (millis() - lastMqttTryMs < 3000) return;
  lastMqttTryMs = millis();

  String cid = String(DEVICE_ID) + "-lat-" + String(random(1000, 9999));
  if (mqttClient.connect(cid.c_str(), TOPIC_STATUS, 0, true, "OFFLINE")) {
    mqttClient.publish(TOPIC_STATUS, "ONLINE", true);
    mqttClient.subscribe(TOPIC_RELAY_CMD);
    mqttClient.subscribe(TOPIC_LOOPBACK_PROBE);
    Serial.println("[MQTT] Connected & subscribed for Feedback Loop test.");
  }
}

void setup() {
  Serial.begin(115200);
  delay(400);
  Serial.println("\n=== LAB 8 - BAI 5: FEEDBACK LOOP & LATENCY TEST ===");

  pinMode(PIN_RELAY_LED, OUTPUT);
  pinMode(PIN_PING_BTN, INPUT_PULLUP);
  digitalWrite(PIN_RELAY_LED, LOW);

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

  if (millis() - lastProbeMs >= PROBE_INTERVAL_MS) {
    lastProbeMs = millis();
    sendLoopbackProbe();
  }
}
