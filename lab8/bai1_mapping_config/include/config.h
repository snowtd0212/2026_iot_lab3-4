#ifndef CONFIG_H
#define CONFIG_H

// ============================================================================
// LAB 8 - BAI 1: SO DO ANH XA BIEN TRANG THAI (MAPPING TABLE)
// Firmware State Variable  <-->  Virtual Pin (Blynk)  <-->  MQTT Topic
// ----------------------------------------------------------------------------
// temperatureValue (float) <-->  V0                   <-->  smart_env/esp32_01/sensor/temp
// humidityValue    (float) <-->  V1                   <-->  smart_env/esp32_01/sensor/hum
// relayState       (bool)  <-->  V3                   <-->  smart_env/esp32_01/relay/state
// relayCommand     (bool)  <-->  V3 (Downlink)        <-->  smart_env/esp32_01/relay/cmd
// dimmerValue      (int)   <-->  V4                   <-->  smart_env/esp32_01/dimmer/state
// connStatus       (str)   <-->  V5                   <-->  smart_env/esp32_01/status
// ============================================================================

// Device Identity & Network
#define DEVICE_ID           "esp32_01"
#define WIFI_SSID           "Wokwi-GUEST"
#define WIFI_PASSWORD       ""

// Platform Endpoints (MQTT & Blynk-compatible REST)
#define MQTT_BROKER         "broker.hivemq.com"
#define MQTT_PORT           1883
#define BLYNK_TEMPLATE_ID   "TMPL_SMART_ENV"
#define BLYNK_AUTH_TOKEN    "SMART_ENV_TOKEN_2026"

// Hardware GPIO Mapping
#define PIN_DHT             15
#define DHT_TYPE            DHT22
#define PIN_RELAY_LED       2
#define PIN_DIMMER_LED      4
#define PIN_BUTTON          18

// Virtual Pin Identifiers
#define VPIN_TEMP           "V0"
#define VPIN_HUM            "V1"
#define VPIN_RELAY          "V3"
#define VPIN_DIMMER         "V4"
#define VPIN_STATUS         "V5"

// MQTT Topic Channels
#define TOPIC_TEMP          "smart_env/esp32_01/sensor/temp"
#define TOPIC_HUM           "smart_env/esp32_01/sensor/hum"
#define TOPIC_RELAY_STATE   "smart_env/esp32_01/relay/state"
#define TOPIC_RELAY_CMD     "smart_env/esp32_01/relay/cmd"
#define TOPIC_DIMMER_STATE  "smart_env/esp32_01/dimmer/state"
#define TOPIC_DIMMER_CMD    "smart_env/esp32_01/dimmer/cmd"
#define TOPIC_STATUS        "smart_env/esp32_01/status"

// Unified Firmware State Struct
struct DeviceState {
  bool relayState;
  int dimmerValue;
  float temperatureValue;
  float humidityValue;
};

#endif
