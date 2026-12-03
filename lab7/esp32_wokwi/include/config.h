#ifndef CONFIG_H
#define CONFIG_H

// WiFi Credentials (Wokwi default)
#define WIFI_SSID       "Wokwi-GUEST"
#define WIFI_PASSWORD   ""

// Blynk Cloud or Local Dashboard URL
// - For Blynk Cloud: "https://blynk.cloud"
// - For Local Lab 7 Dashboard via Wokwi Gateway / LAN IP: "http://<YOUR_PC_IP>:8000"
#define IOT_SERVER_URL  "https://blynk.cloud"
#define BLYNK_AUTH_TOKEN "SMART_ENV_TOKEN_2026"

// Hardware Pins
#define PIN_DHT         15
#define DHT_TYPE        DHT22
#define PIN_LIGHT_ADC   34
#define PIN_LAMP_LED    2
#define PIN_FAN_PWM     4

// Virtual Pins Mapping (Smart Environment Template)
#define VPIN_TEMP       "V0"
#define VPIN_HUM        "V1"
#define VPIN_LIGHT      "V2"
#define VPIN_LAMP_SW    "V3"
#define VPIN_FAN_SLIDER "V4"
#define VPIN_STATUS     "V5"

// Update interval (< 5 seconds as required by BTVN 1)
#define SEND_INTERVAL_MS 3000UL
#define TEMP_ALERT_LIMIT 35.0f

#endif
