# Runbook lab thứ 5 (26/11): nạp, tra chân, quay clip

Đường dẫn pio (Git Bash, từ `smart-garden/`): `PIO=../../.venv/Scripts/pio.exe`

## Trước khi ra khỏi nhà
- [ ] Sao `node1/include/secrets.example.h` → `secrets.h`, điền WiFi (tên hotspot 4G) và token `GARDEN_NODE1`.
- [ ] `gateway/.env`: `GATEWAY_TOKEN` (device gateway).
- [ ] Đã dựng dashboard + RuleChain bằng `python tools/sim_device.py` (T11, T12, T13).
- [ ] `$PIO run -d node1`, `$PIO run -d node2`, `$PIO run -d tools/pinscan` đều SUCCESS.
- [ ] Mang: cáp USB-C có dữ liệu, 9 dây Grove, nguồn riêng cho bơm, cốc nước, cốc đất ẩm, điện thoại + giá đỡ, hotspot 4G.

## Bước A: tra chân (20 phút)
1. `$PIO run -d tools/pinscan -t upload`, rồi `$PIO device monitor -d tools/pinscan`.
2. Cắm cảm biến đất vào cổng vàng A đầu tiên, chạm tay/nhúng nước: chân nào đổi số mạnh là `SOIL_PIN`. Lặp với cảm biến ánh sáng (che tay) → `LIGHT_PIN`.
3. Kit chỉ có **1 relay** nên nối như sau (đã đối chiếu ảnh hộp, chưa thử trên board):
   - **Bơm**: cắm cáp USB của bơm vào module **công tắc USB** (2 cổng USB ra); cấp nguồn cho module bằng củ sạc hoặc sạc dự phòng riêng (không lấy từ board). Cắm dây Grove của module vào cổng trắng D, gõ `h<pin>` / `l<pin>` đến khi bơm chạy → `PUMP_PIN`.
   - **Quạt**: module quạt mini vào cổng trắng D còn lại, gõ `h<pin>` / `l<pin>` đến khi quạt quay → `FAN_PIN`.
   - Relay mini: dự phòng (thay công tắc USB nếu nó không đóng ngắt được).
4. Chụp ảnh bảng "cổng → GPIO", sửa `node1/include/config.h`.
5. Nếu bơm/quạt chạy khi gõ `l<pin>` thì đặt `PUMP_ACTIVE_HIGH 0` hoặc `FAN_ACTIVE_HIGH 0` (riêng từng đầu ra); `RELAY_ACTIVE_HIGH 0` đổi cả hai.
6. Nếu LCD trắng: đổi `LCD_ADDR` từ 33 (0x21) sang 39 (0x27).

## Bước B: nạp node1
```bash
$PIO run -d node1 -t upload
$PIO run -d node1 -t uploadfs      # nạp garden.html vào LittleFS
$PIO device monitor -d node1       # dòng [sensors] soilRaw=... để hiệu chỉnh
```
- Hiệu chỉnh đất: raw khi cảm biến ở trong không khí → `SOIL_RAW_DRY`, trong nước → `SOIL_RAW_WET`, rồi nạp lại.
- Serial in `WiFi channel: N` → đặt `WIFI_CHANNEL` trong `node2/include/config.h`.

## Clip cần quay (20–60 giây, tên `Txx_mo-ta.mp4`)
| Clip | Mã | Thao tác | Phải thấy |
|---|---|---|---|
| C0 | - | Quay toàn cảnh, nói tên từng module | Board, DHT20, đất, ánh sáng, relay, LCD, Yolo:Bit |
| C1 | T11 | Mở dashboard CoreIOT, bấm nút Pump/Fan | Số nhảy theo cảm biến thật; relay kêu tách, bơm chạy |
| C2 | T12 | Rút cảm biến đất khỏi nước/cắm vào nước. **RPC từ RuleChain chuyển board sang manual** | Bơm bật/tắt không bấm tay; chiếu màn hình RuleChain |
| C3 | T13 | Hơ nóng DHT20 > 35 °C | Alarm hiện trên CoreIOT |
| C4 | T07 | Điện thoại vào `http://<IP board>/`, bật/tắt quạt | Số liệu thật, quạt đổi trạng thái |
| C5 | T14 | Serial in `1.0.0`; đổi `FW_VERSION`="1.0.1", build, upload `.pio/build/yolo_uno/firmware.bin` ở `/update` | Board khởi động lại, Serial in `1.0.1` |
| C5b | T14 (100%) | **OTA từ CoreIOT**, làm theo mục "Bước OTA CoreIOT" bên dưới | `fw_state` chạy DOWNLOADING → UPDATED trên CoreIOT; Serial in `1.0.1` |
| C6 | T06 | Che cảm biến trên Yolo:Bit | Nút 1 nhận ESP-NOW, LCD/telemetry `node2_*` đổi |
| C7 | T08/T09/T10/N06 | `python gateway/gateway.py` (có thể ở nhà) | Giao diện `http://localhost:5000`, anomaly, `logs/events.csv` |

## Bước OTA CoreIOT (C5b, T14 100%, thầy Hưng: board tự tải về)
Làm sau C5 vì board phải đang chạy bản 1.0.0 nối CoreIOT.
- [ ] Mở `node1/include/config.h`, đổi `FW_VERSION` thành `"1.0.1"` **trước khi build** (quên bước này thì board khởi động lại vẫn báo 1.0.0; chốt chặn trong code ngăn tải lặp, nhưng `fw_state` sẽ báo FAILED "already flashed this version").
- [ ] `$PIO run -d node1` → file `.pio/build/yolo_uno/firmware.bin` (không cần nạp qua cáp).
- [ ] CoreIOT → OTA updates → Add package: Title `smart-garden` (đúng `FW_TITLE`), Version `1.0.1`, Type Firmware, upload `firmware.bin`, checksum SHA256 (để trống cho CoreIOT tự tính).
- [ ] Gán gói cho thiết bị `GARDEN_NODE1` (Device profile → Firmware, hoặc sửa thiết bị → Assigned firmware).
- [ ] Mở `$PIO device monitor -d node1`: thấy `OTA: downloading 1.0.1`, rồi `OTA state: VERIFIED`, `UPDATING`, board khởi động lại, Serial in `1.0.1`, `OTA state: UPDATED`.
- [ ] Quay màn hình CoreIOT (Latest telemetry: `fw_state`, `current_fw_version`) và Serial; chụp trang OTA updates và ảnh Serial cho báo cáo.
- Lỗi thường gặp: `fw_state` = FAILED + `fw_error` (checksum, flash, timeout 30 s) → đọc `fw_error`; không thấy `OTA: downloading` → gói chưa gán đúng thiết bị hoặc `fw_version` trùng bản đang chạy.
- Chưa chạy thử trên board thật: nếu hỏng giao thức thì sửa `node1/src/coreiot.cpp` (khối OTA), vẫn còn C5 (ElegantOTA, 50%) làm phương án dự phòng.

Sau mỗi clip: chụp màn hình dashboard, Serial, RuleChain để dán vào báo cáo.

## Nếu hỏng thì làm gì
- WiFi trường chặn 1883 → dùng hotspot 4G.
- Board reset khi bơm chạy → bơm cấp nguồn riêng.
- Không có Yolo:Bit → bỏ C6, dùng `gateway.py --simulate` cho C7.
- Nút Pump trên dashboard làm board sang `manual`; muốn thấy auto cục bộ thì gửi RPC `setMode` = `auto`.
