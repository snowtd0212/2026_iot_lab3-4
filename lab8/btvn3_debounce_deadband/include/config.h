#ifndef CONFIG_H
#define CONFIG_H

#define DEVICE_ID                  "esp32_01"
#define WIFI_SSID                  "Wokwi-GUEST"
#define WIFI_PASSWORD              ""

#define MQTT_BROKER                "broker.hivemq.com"
#define MQTT_PORT                  1883

#define PIN_DHT                    15
#define DHT_TYPE                   DHT22
#define PIN_LAMP_LED               2
#define PIN_BUTTON                 18

#define TOPIC_TEMP                 "smart_env/esp32_01/sensor/temp"
#define TOPIC_HUM                  "smart_env/esp32_01/sensor/hum"
#define TOPIC_RELAY_STATE          "smart_env/esp32_01/relay/state"
#define TOPIC_RELAY_CMD            "smart_env/esp32_01/relay/cmd"
#define TOPIC_STATUS               "smart_env/esp32_01/status"

// Debounce & Throttling parameters
#define DEBOUNCE_DELAY_MS          50UL
#define MIN_BTN_PUBLISH_MS         300UL

// Dead-band filtering thresholds
#define SENSOR_SAMPLE_MS           2000UL
#define HEARTBEAT_INTERVAL_MS      30000UL
#define TEMP_DEADBAND_C            0.5f
#define HUM_DEADBAND_PCT           2.0f

#endif
