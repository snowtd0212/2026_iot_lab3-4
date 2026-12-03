#ifndef CONFIG_H
#define CONFIG_H

#define DEVICE_ID           "esp32_01"
#define WIFI_SSID           "Wokwi-GUEST"
#define WIFI_PASSWORD       ""

#define MQTT_BROKER         "broker.hivemq.com"
#define MQTT_PORT           1883

#define PIN_DHT             15
#define DHT_TYPE            DHT22
#define PIN_LAMP_LED        2
#define PIN_DIMMER_LED      4
#define PIN_PHYSICAL_BTN    18

#define TOPIC_TEMP          "smart_env/esp32_01/sensor/temp"
#define TOPIC_HUM           "smart_env/esp32_01/sensor/hum"
#define TOPIC_RELAY_STATE   "smart_env/esp32_01/relay/state"
#define TOPIC_RELAY_CMD     "smart_env/esp32_01/relay/cmd"
#define TOPIC_DIMMER_STATE  "smart_env/esp32_01/dimmer/state"
#define TOPIC_DIMMER_CMD    "smart_env/esp32_01/dimmer/cmd"
#define TOPIC_STATUS        "smart_env/esp32_01/status"

#define DEBOUNCE_MS         50UL
#define SENSOR_INTERVAL_MS  5000UL

#endif
