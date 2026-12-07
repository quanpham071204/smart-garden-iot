# Bằng chứng chạy thử trên dữ liệu giả (chưa phải board thật)

Chụp 19/11/2026 từ CoreIOT, thiết bị giả `tools/sim_device.py --demo` gửi telemetry cho `GARDEN_NODE1`.

| File | Mã | Nội dung |
|---|---|---|
| `T11_T12_dashboard_pump_on_soil_rising.jpg` | T11, T12 | Dashboard: biểu đồ 4 key, công tắc Pump bật, thẻ giá trị; đường đất tăng từ 20 lên khoảng 65 trong lúc bơm bật |
| `T12_T13_rulechain_v2_diagram.jpg` | T12, T13 | `Garden Rule Chain v2`: soil<30 → setPump true, soil>60 → setPump false, temp>33 → setFan true, temp<31 → setFan false, temp>35 → create alarm, nhánh RPC từ dashboard |
| `T12_T13_rulechain_v3_diagram.jpg` | T12, T13 | `Garden Rule Chain v3` (bản dùng cho báo cáo): thêm điều kiện theo trạng thái bơm/quạt và nhánh `temp < 33` → clear alarm |
| `T13_email_alerts_inbox.jpg` | T13 | Ảnh chụp hộp thư (đã cắt, chỉ 4 thư Smart Garden): 3 thư "Anomaly detected" từ thiết bị giả và 1 thư "Critical temperature" thử trực tiếp |
| `T13_alarm_high_temperature_critical.jpg` | T13 | Alarm "High Temperature", mức Critical, của `GARDEN_NODE1` |
| `T12_rpc_log_manual_mode.txt` | T12 | Log thiết bị giả `--demo --manual` với `Garden Rule Chain v3` (20/11/2026): đúng 4 lệnh `setPump True`, `setPump False`, `setFan True`, `setFan False`, mỗi lệnh một lần khi trạng thái cần đổi. Thiết bị giả ở chế độ manual nên không tự đổi bơm/quạt: lệnh đến từ RuleChain |

Lưu ý bằng chứng: sơ đồ trên là v2; v3 cùng sơ đồ, chỉ thêm điều kiện lọc theo trạng thái `pump`/`fan` hiện tại. Ảnh `T11_T12_dashboard_pump_on_soil_rising.jpg` chụp khi thiết bị giả ở chế độ `auto` (tự bật bơm khi đất < 30), nên một mình ảnh đó không phân biệt được RuleChain với logic của thiết bị giả. Log `T12_rpc_log_manual_mode.txt` mới là bằng chứng RuleChain gửi lệnh. Ảnh Alarm (T13) sinh ở phía CoreIOT nên không bị ảnh hưởng.

Khi có board thật, quay lại các cảnh này theo `../DEMO-T5.md` và thay ảnh.

## Board thật (05/12/2026)

| File | Mã | Nội dung |
|---|---|---|
| `T11_T13_board_serial_log_2026-12-05.txt` | T11, T12, T13 | Log Serial của node1 (YoloUNO) chạy thật, 394 bản tin telemetry: nhiệt độ 27,9 → 40,4 °C khi hơ DHT20; 64 lệnh `RPC setPump`, 21 lệnh `RPC setFan` nhận từ CoreIOT (gồm cả luật RuleChain và nút bấm, log không phân biệt nguồn); 1 lần kết nối lại MQTT. Log không ghi alarm, bằng chứng alarm là clip/ảnh trên CoreIOT |
| `T14_elegantota_serial_1.0.0_to_1.0.1.txt` | T14 | Board thật 05/12: đang chạy 1.0.0, tải `smart-garden_1.0.1.bin` ở `/update` (ElegantOTA), board khởi động lại (`RTC_SW_CPU_RST`), in `Smart Garden firmware v1.0.1`, telemetry `fw_version` 1.0.1 |
| `T14_coreiot_ota_serial_1.0.1_to_1.0.2.txt` | T14 | Board thật 05/12: gói `smart-garden` 1.0.2 gán trong hồ sơ thiết bị CoreIOT, board đang chạy 1.0.1 tự tải 1319440 byte qua MQTT: `DOWNLOADING` → `DOWNLOADED` → `VERIFIED` → `UPDATING`, khởi động lại, in `v1.0.2`, `UPDATED` |
| `T14_coreiot_ota_serial_screenshot.png` | T14 | Ảnh monitor cuối lần OTA từ CoreIOT: `DOWNLOADED`, `VERIFIED`, `UPDATING`, khởi động lại, `v1.0.2` |
| `T14_coreiot_profile_firmware_assigned.png` | T14 | Hồ sơ thiết bị `garden`: Firmware được gán `smart-garden (1.0.2)` |
| `T14_coreiot_telemetry_updated.png` | T14 | `GARDEN_NODE1` telemetry: `current_fw_version` 1.0.2, `fw_state` UPDATED (05/12 11:20:26) |
| `T08_gateway_terminal_connected.png` | T08 | Terminal gateway 05/12: `Connected to CoreIOT as gateway`, `POST /ingest` 200 lúc 11:28:17 |
| `T10_gateway_ui_virtual_device.png` | T10 | Giao diện `127.0.0.1:5000` hiện `GARDEN_VIRTUAL1` và lệnh gửi dữ liệu (nhập tay) |
| `T15_coreiot_child_device_telemetry.png` | T15 | CoreIOT: thiết bị con `GARDEN_VIRTUAL1` tự xuất hiện, telemetry nhận lúc 11:28:17 |
| `T09_N06_events_log_anomaly_2026-12-05.csv` | T09, N06 | Các dòng ngày 05/12 của `gateway/logs/events.csv`: dòng `anomaly,soil,5,z=-56.34` lúc 11:30:50 (dữ liệu nhập tay) và các lệnh điều khiển |
| `N06_gateway_ui_anomaly_yes.png` | T09, N06 | Giao diện gateway: `GARDEN_VIRTUAL1` soil 5, cột Anomaly = YES (dữ liệu nhập tay) |
| `T07_board_web_phone.png` | T07 | Trang web của board trên điện thoại, cắt từ clip C4 (10:30) |
| `T11_coreiot_dashboard_real_board.jpg` | T11 | Dashboard CoreIOT với số liệu thật của board, cắt từ clip C1 (10:21) |
| `T13_alarm_real_board.jpg` | T13 | Alarm "High Temperature" của `GARDEN_NODE1` lúc 10:44:07, cắt từ clip C3 |
| `node1_wiring_photo.jpg` | – | Ảnh nối dây Node 1 (YoloUNO, DHT20, LCD, quạt đang quay), cắt từ clip C1 |

Clip đã quay ở lab: C1 (T11 dashboard), C2 (T12), C3 (T13), C4 (T07 web trên board). Clip nằm trên Drive (thư mục chia sẻ chỉ xem): https://drive.google.com/drive/folders/1dk3UXK3werqamVZm_ww3bNIRB3E7LIsJ
