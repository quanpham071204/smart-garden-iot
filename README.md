# Smart Garden: IoT course project (CO3037, HCMUT)

Individual project of Phạm Anh Quân (2353011), class CO3037_CC02, semester 261.
A smart garden on the YoloUNO (ESP32-S3) and CoreIOT: sensing, pump and fan control by a RuleChain,
alarm, on-device web page, OTA from CoreIOT, ESP-NOW from a Yolo:Bit and a Python gateway with anomaly detection.

- Report (PDF): [`docs/CO3037_CC02_2353011_IoTReport.pdf`](docs/CO3037_CC02_2353011_IoTReport.pdf)
- Demo video (7 min): https://drive.google.com/file/d/1Shpp7ZYR2h4hVqluoMVQnn9CAsqf6zgf/view
- Demo clips (05/12/2026): https://drive.google.com/drive/folders/1dk3UXK3werqamVZm_ww3bNIRB3E7LIsJ
- Evidence (logs, screenshots): [`evidence/`](evidence/)
- Code from the instructor's sample `nhanksd85/YoloUNO_PlatformIO` is marked in the table at the end of this file.
- Secrets (`node1/include/secrets.h`, `gateway/.env`) are not in the repository: copy the `*.example` files.

The rest of this README is in Vietnamese.

---

# Smart Garden (đồ án IoT, 1 người)

Vườn thông minh trên YoloUNO ESP32-S3 (node1) + Yolo:Bit (node2) + CoreIOT.

## Kiến trúc

```
 node2 (Yolo:Bit, ESP32)          node1 (YoloUNO ESP32-S3)                 CoreIOT (app.coreiot.io)
 cảm biến analog  --ESP-NOW-->   DHT20, đất, ánh sáng, relay bơm/quạt  --MQTT 1883-->  dashboard + RuleChain
                                 LCD 16x2, web server /, /update (OTA)  <--RPC--------
 gateway/ (Python, PC)  --Gateway API-->  CoreIOT      tools/sim_device.py: thiết bị giả để dựng dashboard
```

Task FreeRTOS trên node1: `temp_humi_monitor` (DHT20), `sensors_task` (đất, ánh sáng), `control_task` (auto), `lcd_task`, `coreiot_task` (MQTT), `espnow_task`, cùng LED/NeoPixel mẫu của giảng viên.

## Cấu trúc thư mục

| Đường dẫn | Nội dung |
|---|---|
| `node1/` | Firmware chính (PlatformIO, board `yolo_uno`), sửa trên khung giảng viên |
| `node2/` | Firmware Yolo:Bit, gửi ESP-NOW (board `esp32dev`, cần xác nhận) |
| `gateway/` | Gateway Python: MQTT Gateway API, web Flask, phát hiện bất thường |
| `tools/sim_device.py` | Thiết bị giả (mở rộng `Lab/Lab1/lab1_device.py`) |

## Bảng mã T/N -> file

| Mã | Nội dung | File |
|---|---|---|
| T06 | ESP-NOW node2 -> node1 -> telemetry `node2_*` | `node2/src/main.cpp`, `node1/src/garden_espnow.cpp`, `node1/include/espnow_msg.h` |
| T07 | Web server trên board | `node1/src/task_webserver.cpp`, `node1/data/garden.html` |
| T08 | Gateway MQTT (Gateway API) | `gateway/gateway.py` |
| T09 | Phát hiện bất thường z-score | `gateway/anomaly.py`, `gateway/gateway.py` |
| T10 | Web UI gateway (Flask) | `gateway/gateway.py` (`/`, `/api/state`, `/api/cmd`) |
| T14 | OTA ElegantOTA `/update`, `FW_VERSION` | `node1/include/config.h`, `node1/src/task_webserver.cpp` |
| N06 | Log sự kiện CSV | `gateway/logs/events.csv` (do `gateway.py` ghi) |
| Cảm biến, relay, LCD, auto/manual, RPC | Chức năng chính | `node1/src/garden_*.cpp`, `node1/src/coreiot.cpp` |

## node1: cấu hình

1. Sao `node1/include/secrets.example.h` thành `node1/include/secrets.h` (đã có trong `.gitignore`), điền WiFi và token thiết bị CoreIOT. Hoặc để trống và nhập qua trang `/settings` (chế độ AP `ESP32 LOCAL`, mật khẩu `12345678`); cấu hình đã lưu trong LittleFS thắng giá trị trong `secrets.h`.
2. Sửa chân GPIO, hằng hiệu chỉnh đất (`SOIL_RAW_DRY/WET`) và ngưỡng trong `node1/include/config.h`. **Các chân Grove là giá trị tạm, có comment `TODO: xác nhận trên board`.**
3. Cờ tính năng trong `config.h`: `ENABLE_RS485`, `ENABLE_TINYML` (đều 0), `ENABLE_ESPNOW`. `tinyml.cpp` bị loại bằng `build_src_filter` trong `platformio.ini` (thư viện TensorFlowLite lỗi với GCC 14), không xóa file.

### Build và nạp

```bash
# từ thư mục smart-garden/ (Git Bash); đường dẫn pio theo venv của project IoT
PIO=../../.venv/Scripts/pio.exe
$PIO run -d node1                 # build
$PIO run -d node1 -t upload       # nạp firmware
$PIO run -d node1 -t uploadfs     # nạp thư mục data/ (garden.html...) vào LittleFS
$PIO device monitor -d node1      # xem Serial 115200
$PIO run -d node2 && $PIO run -d node2 -t upload
```

### Chế độ, RPC, telemetry

- Telemetry mỗi 5 s: `temperature, humidity, soil, light, pump, fan, fw_version` (+ `node2_id`, `node2_light` hoặc `node2_motion`, `node2_counter` khi có gói ESP-NOW).
- RPC: `setPump`, `setFan` (params true/false), `setMode` ("auto"/"manual"); thêm `getPump/getFan/getMode`. Lệnh `setPump/setFan` tự chuyển sang `manual` (quyết định thiết kế: lệnh tường minh thắng auto). Attributes: `fw_version, mode, pump, fan, localIp, macAddress, wifi_channel`.
- Auto: bơm bật khi đất < 30 %, tắt khi > 60 %; quạt bật khi nhiệt độ > 33, tắt khi < 31 (đổi trong `config.h`).
- Web: `http://<IP board>/` (dashboard; ở chế độ AP thì ra trang cài WiFi), `/settings`, `/update` (OTA).

### OTA từ CoreIOT (T14, theo yêu cầu thầy Hưng: board tự tải về)

Trên CoreIOT: OTA updates → thêm gói firmware (Title `smart-garden`, Version `1.0.1`, tải `firmware.bin` build với `FW_VERSION "1.0.1"`) → gán cho thiết bị (Device profile hoặc từng thiết bị). Board nhận shared attributes `fw_title/fw_version/fw_size/fw_checksum`, thấy version khác `FW_VERSION` thì tải từng khối 4096 byte qua MQTT (`v2/fw/request/<id>/chunk/<n>`), kiểm checksum (SHA256/MD5), ghi flash rồi khởi động lại. Trạng thái báo qua telemetry `fw_state` (DOWNLOADING, DOWNLOADED, VERIFIED, UPDATING, UPDATED, FAILED) và `current_fw_*`. Code: `node1/src/coreiot.cpp` (khối OTA). Có chốt chặn chống tải lặp: version vừa nạp được lưu trong NVS; nếu sau khi khởi động lại CoreIOT vẫn đưa đúng version đó mà `FW_VERSION` khác (quên đổi trước khi build) thì board báo FAILED thay vì tải lại. Chưa chạy thử trên board thật.

### Demo OTA cục bộ bằng ElegantOTA (T14, 50%)

Đổi `FW_VERSION` trong `config.h` (ví dụ "1.0.1"), `pio run -d node1`, mở `http://<IP>/update`, chọn `.pio/build/yolo_uno/firmware.bin`. Phiên bản mới hiện ở Serial lúc khởi động và trong telemetry `fw_version`.

### ESP-NOW và kênh WiFi

ESP-NOW và WiFi STA phải cùng kênh. node1 in `WiFi channel: N` ra Serial sau khi nối WiFi; đặt `WIFI_CHANNEL` trong `node2/include/config.h` bằng N, và MAC của node1 vào `NODE1_MAC` (mặc định broadcast FF:FF:FF:FF:FF:FF).

## Gateway (Python 3.12)

```bash
cd gateway
python -m venv .venv && .venv/Scripts/activate   # hoặc dùng venv sẵn có
pip install -r requirements.txt
cp .env.example .env        # điền GATEWAY_TOKEN (thiết bị CoreIOT bật "Is gateway")
python gateway.py --simulate            # 2 thiết bị giả; mở http://localhost:5000
python gateway.py                       # nhận dữ liệu thật qua POST /ingest {"device":..,"data":{..}}
```

Giao diện và `/api/cmd` không có đăng nhập nên gateway mặc định chỉ nghe `127.0.0.1`; chỉ dùng `--host 0.0.0.0` (hoặc `WEB_HOST`) khi thiết bị khác trong LAN tin cậy cần POST vào `/ingest`. Đặt `WEB_PASS` (và `WEB_USER`, mặc định `admin`) trong `.env` để bật đăng nhập HTTP Basic cho giao diện, `/api/cmd`, `/ingest`. Đặt `SMTP_HOST` + `ALERT_TO` (xem `.env.example`) để gateway gửi email khi có bất thường hoặc nhiệt độ > 35 (tối đa 1 thư/10 phút cho mỗi thiết bị và khóa). Trên board, `SECRET_OTA_PASS` khác rỗng cũng bật đăng nhập cho `/api/cmd`. Trang OTA `/update` trên board có thể đặt đăng nhập bằng `SECRET_OTA_USER`/`SECRET_OTA_PASS` trong `secrets.h` (mật khẩu rỗng = không đăng nhập).

Không có `GATEWAY_TOKEN` thì gateway chạy cục bộ, không nối CoreIOT. Gateway gửi `v1/gateway/connect`, `v1/gateway/telemetry` (kèm `anomaly` 0/1), nhận `v1/gateway/rpc` và trả lời. Bất thường (z-score cửa sổ 30 mẫu, ngưỡng 3) trên `temperature`, `soil` ghi vào `gateway/logs/events.csv` cùng các lệnh điều khiển.

## Thiết bị giả (dựng dashboard trước khi có board)

```bash
export COREIOT_TOKEN=<token thiết bị>     # PowerShell: $env:COREIOT_TOKEN="..."
python tools/sim_device.py
```

## RuleChain trên CoreIOT

Tạo trong Rule Chains, từ node "message type switch" (Post telemetry) rẽ vào các nhánh script/filter:

| Điều kiện | Hành động (RPC node, method/params) |
|---|---|
| `soil < 30` | `setPump` = `true` |
| `soil > 60` | `setPump` = `false` |
| `temperature > 33` | `setFan` = `true` (và `false` khi hạ nhiệt) |
| `temperature > 35` | tạo Alarm (node "create alarm", mức Critical) |

Lưu ý: RuleChain phát lệnh `setPump/setFan` sẽ chuyển board sang `manual`; muốn auto cục bộ thì không dùng RuleChain điều khiển cùng lúc.

## Phần lấy từ giảng viên và phần tự viết

| Phần | Nguồn |
|---|---|
| Khung PlatformIO, `lib/` (DHT20, LCD, ArduinoJson, PubSubClient, ThingsBoard, ElegantOTA), `task_wifi/webserver/check_info/handler`, LED/NeoPixel blink, `data/index.html` (trang cài WiFi), RS485, TinyML | Giảng viên (`nhanksd85/YoloUNO_PlatformIO`, nhánh `RTOS_Project`) |
| `config.h`, `secrets*.h`, `garden.h`, `garden*.cpp`, `espnow_msg.h`, `data/garden.html` | Tự viết |
| `coreiot.cpp` | Viết lại (mẫu giảng viên đã bị bỏ token/IP ghi cứng) |
| Sửa nhỏ: `main.cpp`, `task_wifi.cpp`, `task_check_info.cpp`, `task_webserver.cpp`, `temp_humi_monitor.cpp`, `platformio.ini`, `.gitignore` | Giảng viên + chỉnh sửa (xem `git diff` trong `node1/`) |
| `node2/`, `gateway/`, `tools/` | Tự viết |
