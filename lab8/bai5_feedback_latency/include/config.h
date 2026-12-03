#ifndef CONFIG_H
#define CONFIG_H

#define DEVICE_ID               "esp32_01"
#define WIFI_SSID               "Wokwi-GUEST"
#define WIFI_PASSWORD           ""

#define MQTT_BROKER             "broker.hivemq.com"
#define MQTT_PORT               1883

#define PIN_RELAY_LED           2
#define PIN_PING_BTN            18

#define TOPIC_RELAY_CMD         "smart_env/esp32_01/relay/cmd"
#define TOPIC_RELAY_STATE       "smart_env/esp32_01/relay/state"
#define TOPIC_RELAY_ACK         "smart_env/esp32_01/relay/ack"
#define TOPIC_LOOPBACK_PROBE    "smart_env/esp32_01/probe"
#define TOPIC_STATUS            "smart_env/esp32_01/status"

// Rate-limiting interval to avoid buffer congestion
#define MIN_PUBLISH_INTERVAL_MS 200UL
#define PROBE_INTERVAL_MS       8000UL

#endif
