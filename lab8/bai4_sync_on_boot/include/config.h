#ifndef CONFIG_H
#define CONFIG_H

#define DEVICE_ID           "esp32_01"
#define WIFI_SSID           "Wokwi-GUEST"
#define WIFI_PASSWORD       ""

#define MQTT_BROKER         "broker.hivemq.com"
#define MQTT_PORT           1883

#define PIN_DHT             15
#define DHT_TYPE            DHT22
#define PIN_RELAY_LED       2
#define PIN_BUTTON          18

// Initial hardware boot state (can be LOW or HIGH to verify App matches ESP32 on reset)
#define BOOT_RELAY_DEFAULT  LOW

#define TOPIC_TEMP          "smart_env/esp32_01/sensor/temp"
#define TOPIC_HUM           "smart_env/esp32_01/sensor/hum"
#define TOPIC_RELAY_STATE   "smart_env/esp32_01/relay/state"
#define TOPIC_RELAY_CMD     "smart_env/esp32_01/relay/cmd"
#define TOPIC_SYNC_REQ      "smart_env/esp32_01/sync/req"
#define TOPIC_STATUS        "smart_env/esp32_01/status"

#define SENSOR_INTERVAL_MS  5000UL
#define DEBOUNCE_MS         50UL

#endif
