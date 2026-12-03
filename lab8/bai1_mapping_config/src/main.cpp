#include <Arduino.h>
#include <DHT.h>
#include "config.h"

DHT dht(PIN_DHT, DHT_TYPE);
DeviceState gState = {false, 50, 0.0f, 0.0f};

void printMappingTable() {
  Serial.println("\n================ FIRMWARE <-> PLATFORM MAPPING TABLE ================");
  Serial.printf("Device ID        : %s\n", DEVICE_ID);
  Serial.printf("temperatureValue -> %s | MQTT: %s\n", VPIN_TEMP, TOPIC_TEMP);
  Serial.printf("humidityValue    -> %s | MQTT: %s\n", VPIN_HUM, TOPIC_HUM);
  Serial.printf("relayState       -> %s | MQTT: %s (cmd: %s)\n", VPIN_RELAY, TOPIC_RELAY_STATE, TOPIC_RELAY_CMD);
  Serial.printf("dimmerValue      -> %s | MQTT: %s (cmd: %s)\n", VPIN_DIMMER, TOPIC_DIMMER_STATE, TOPIC_DIMMER_CMD);
  Serial.printf("connStatus       -> %s | MQTT: %s\n", VPIN_STATUS, TOPIC_STATUS);
  Serial.println("=====================================================================\n");
}

void setup() {
  Serial.begin(115200);
  delay(500);

  pinMode(PIN_RELAY_LED, OUTPUT);
  pinMode(PIN_BUTTON, INPUT_PULLUP);
  digitalWrite(PIN_RELAY_LED, LOW);

  dht.begin();
  printMappingTable();
}

void loop() {
  static uint32_t lastReadMs = 0;
  if (millis() - lastReadMs >= 3000) {
    lastReadMs = millis();

    float t = dht.readTemperature();
    float h = dht.readHumidity();
    if (!isnan(t) && !isnan(h)) {
      gState.temperatureValue = t;
      gState.humidityValue = h;
    }

    Serial.printf("[State] relayState=%d | dimmerValue=%d%% | temp=%.1f C | hum=%.1f %%\n",
                  gState.relayState ? 1 : 0,
                  gState.dimmerValue,
                  gState.temperatureValue,
                  gState.humidityValue);
  }
}
