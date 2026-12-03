# Lab 8: Tích hợp Firmware, Đồng bộ 2 chiều, Auto-Recovery & Tối ưu Băng thông

Thư mục này chứa đầy đủ **5 bài thực hành trên lớp** và **3 bài tập về nhà** của **Lab 8**, xây dựng trên nền tảng **PlatformIO + ESP32 (Wokwi)** kết nối **MQTT (`PubSubClient`)** với bảng ánh xạ đồng bộ Virtual Pins (`V0..V5`) từ Lab 7.

---

## Cấu trúc thư mục

```text
lab8/
├── README.md
├── bai1_mapping_config/           # Bài 1: Bảng ánh xạ biến trạng thái & include/config.h
├── bai2_platform_integration/     # Bài 2: Tích hợp WiFi + MQTT client.loop() non-blocking
├── bai3_publish_on_change/        # Bài 3: Publish trạng thái tức thì khi bấm nút vật lý
├── bai4_sync_on_boot/             # Bài 4: Sync on Boot (onPlatformConnected + retained=true)
├── bai5_feedback_latency/         # Bài 5: Đo độ trễ vòng lặp phản hồi (Feedback Loop RTT)
├── btvn1_two_way_lamp/            # BTVN 1: Điều khiển & giám sát đèn 2 chiều hoàn chỉnh
├── btvn2_auto_recovery_sync/      # BTVN 2: Auto-recovery khi mất mạng & đồng bộ dirtyState
├── btvn3_debounce_deadband/       # BTVN 3: Debounce nút bấm + Throttling + Dead-band filtering
└── mqtt_tester/
    └── mqtt_tester.py             # Công cụ Python kiểm thử MQTT & đo RTT không cần thư viện ngoài
```

---

## Sơ đồ ánh xạ biến Firmware <-> Virtual Pins <-> MQTT Topics (Bài 1)

| Biến Firmware (`config.h`) | Virtual Pin | MQTT Topic | Hướng truyền |
| :--- | :--- | :--- | :--- |
| `temperatureValue` | `V0` | `smart_env/esp32_01/sensor/temp` | ESP32 -> Platform |
| `humidityValue` | `V1` | `smart_env/esp32_01/sensor/hum` | ESP32 -> Platform |
| `relayState` | `V3` | `smart_env/esp32_01/relay/state` | ESP32 -> Platform (`retained`) |
| `relayCommand` | `V3` | `smart_env/esp32_01/relay/cmd` | Platform -> ESP32 |
| `dimmerValue` | `V4` | `smart_env/esp32_01/dimmer/state` / `cmd` | 2 chiều |
| `connStatus` | `V5` | `smart_env/esp32_01/status` | ESP32 -> Platform (LWT `OFFLINE`) |

---

## Chi tiết các tính năng nổi bật đã cài đặt

1. **Sync on Boot (`bai4_sync_on_boot`):**
   - Hàm `onPlatformConnected()` (tương đương `BLYNK_CONNECTED()`) tự động đọc trạng thái thực tế của `PIN_RELAY_LED` khi vừa khởi động/reset cứng và publish với cờ `retained=true` để App luôn khớp với phần cứng.
2. **Feedback Loop & Đo độ trễ (`bai5_feedback_latency`):**
   - Hỗ trợ gói lệnh dạng `<cmd_id>:<0|1>` trên `relay/cmd`, đo thời gian xử lý Firmware (`micros()`) và thời gian vòng lặp RTT qua `TOPIC_LOOPBACK_PROBE` / `TOPIC_RELAY_ACK`.
3. **Điều khiển 2 chiều (`btvn1_two_way_lamp`):**
   - Kết hợp LED chính (`GPIO 2`), LED PWM Dimmer (`GPIO 4`), nút nhấn vật lý (`GPIO 18`) và cảm biến DHT22 (`GPIO 15`). Mọi thao tác từ nút cứng hoặc App đều đồng bộ ngược lại phía còn lại.
4. **Auto-recovery & State Sync (`btvn2_auto_recovery_sync`):**
   - Nút đỏ trên `GPIO 19` mô phỏng sự cố rớt mạng đột ngột.
   - Cơ chế reconnect hoàn toàn **non-blocking** (chu kỳ 4 giây) giúp nút bấm đèn `GPIO 18` vẫn hoạt động bình thường khi offline và bật cờ `dirtyState = true`.
   - Ngay khi có mạng trở lại, `syncAllStates()` tự động đẩy toàn bộ trạng thái cục bộ lên Cloud.
5. **Chống dội & Tiết kiệm băng thông (`btvn3_debounce_deadband`):**
   - State machine chống dội `DEBOUNCE_DELAY_MS = 50ms` + throttle `MIN_BTN_PUBLISH_MS = 300ms`.
   - Bộ lọc Dead-band chỉ gửi dữ liệu cảm biến khi `|ΔT| >= 0.5°C` hoặc `|ΔH| >= 2.0%` (kèm heartbeat dự phòng mỗi 30 giây), hiển thị trực tiếp tỷ lệ `%` băng thông tiết kiệm được trên Serial Monitor.

---

## Kiểm thử nhanh qua Python MQTT Tester

```bash
# Lắng nghe trạng thái từ ESP32 trên Wokwi
python lab8/mqtt_tester/mqtt_tester.py --listen 15

# Gửi lệnh bật đèn và đo Feedback Loop RTT
python lab8/mqtt_tester/mqtt_tester.py --cmd 1 --listen 5
```
