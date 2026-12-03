# Lab 7: Nền tảng No-Code IoT & Thiết kế Dashboard Giám sát Điều khiển

Thư mục này chứa đầy đủ mã nguồn, cấu hình Template/Flow và trình mô phỏng cho **5 bài thực hành trên lớp** và **3 bài tập về nhà** của **Lab 7**.

---

## Cấu trúc thư mục

```text
lab7/
├── README.md                           # Hướng dẫn & báo cáo chi tiết từng bài
├── blynk_cloud/
│   └── blynk_template.json             # Đặc tả Template "Smart Environment" & Data Streams (V0..V5)
├── nodered/
│   └── flows.json                      # Flow Node-RED Dashboard hoàn chỉnh (có thể import trực tiếp)
├── dashboard_app/
│   ├── server.py                       # Cloud/Dashboard Server tương thích Blynk REST API + RBAC
│   └── static/index.html               # Giao diện Web + Mobile Preview, Gauge, Chart, Event Log, Read-Only
├── simulators/
│   └── sensor_simulator.py             # Script Python giả lập gửi V0..V2 & đọc V3..V4 (< 5 giây)
└── esp32_wokwi/
    ├── include/config.h
    ├── src/main.cpp                    # Firmware ESP32 (PlatformIO + Wokwi) đọc DHT22 & gửi lên Virtual Pins
    ├── diagram.json
    ├── platformio.ini
    └── wokwi.toml
```

---

## Bảng ánh xạ Data Streams / Virtual Pins (Bài 1)

Template: **`Smart Environment`**

| Virtual Pin | Tên Data Stream | Kiểu dữ liệu | Đơn vị | Thang đo | Widget sử dụng |
| :--- | :--- | :--- | :--- | :--- | :--- |
| `V0` | Temperature | Double | `°C` | `0 - 50` | Gauge (đỏ khi > 35°C) + Line Chart |
| `V1` | Humidity | Double | `%` | `0 - 100` | Gauge + Line Chart |
| `V2` | Light Intensity | Integer | `lux` | `0 - 1000` | Value Display |
| `V3` | Lamp / Relay Switch | Integer | `bool` | `0 / 1` | Switch (điều khiển 2 chiều) |
| `V4` | Dimmer / Fan Speed | Integer | `%` | `0 - 100` | Slider (điều khiển tốc độ/độ sáng) |
| `V5` | Connection Status | String | - | `ONLINE/STANDBY` | Value Display |

---

## Hướng dẫn chạy thử nghiệm nhanh (Local No-Code Dashboard)

### Bước 1: Khởi chạy Dashboard Server
```bash
python lab7/dashboard_app/server.py
```
Truy cập trình duyệt:
- **Admin (Toàn quyền):** `http://127.0.0.1:8000/?role=admin`
- **Viewer (Read-Only - BTVN 3):** `http://127.0.0.1:8000/?role=viewer`

### Bước 2: Chạy Simulator đẩy dữ liệu cảm biến (BTVN 1)
```bash
python lab7/simulators/sensor_simulator.py
```
Để kiểm chứng **Cảnh báo tự động khi Nhiệt độ > 35°C (BTVN 2)**:
```bash
python lab7/simulators/sensor_simulator.py --spike
```
Hoặc dùng nút **🔥 Giả lập 38.5°C** trực tiếp trên giao diện Dashboard để quan sát:
- Widget Gauge nhiệt độ (`V0`) chuyển sang **màu đỏ**.
- Thông báo đẩy (**Push Notification Toast**) + Banner cảnh báo xuất hiện.
- **Event Log** tự động ghi nhận sự kiện `HIGH_TEMPERATURE`.

### Bước 3: Kiểm chứng Phân quyền đa người dùng (BTVN 3)
1. Nhấn nút **🔗 Share Read-Only** hoặc đổi vai trò sang **👁️ Role: VIEWER (Read-Only)** (`/?role=viewer`).
2. Các widget **Switch (`V3`)** và **Slider (`V4`)** sẽ bị khóa (disabled).
3. Mọi request `POST /api/pins` với quyền `viewer` sẽ bị server từ chối với mã `HTTP 403` và ghi log `UNAUTHORIZED_CONTROL`.

### Bước 4: Import vào Node-RED hoặc Blynk Cloud
- **Node-RED:** Mở Node-RED -> *Import* -> chọn `lab7/nodered/flows.json` -> *Deploy* -> mở `/ui`.
- **Blynk Cloud:** Tạo Template theo thông số trong `lab7/blynk_cloud/blynk_template.json`, lấy `BLYNK_AUTH_TOKEN`, sau đó chạy:
  ```bash
  python lab7/simulators/sensor_simulator.py --server https://blynk.cloud --token <YOUR_TOKEN>
  ```
