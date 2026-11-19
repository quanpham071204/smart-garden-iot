# Bằng chứng chạy thử trên dữ liệu giả (chưa phải board thật)

Chụp 19/11/2026 từ CoreIOT, thiết bị giả `tools/sim_device.py --demo` gửi telemetry cho `GARDEN_NODE1`.

| File | Mã | Nội dung |
|---|---|---|
| `T11_T12_dashboard_pump_on_soil_rising.jpg` | T11, T12 | Dashboard: biểu đồ 4 key, công tắc Pump bật, thẻ giá trị; đường đất tăng từ 20 lên khoảng 65 trong lúc bơm bật |
| `T12_T13_rulechain_v2_diagram.jpg` | T12, T13 | `Garden Rule Chain v2`: soil<30 → setPump true, soil>60 → setPump false, temp>33 → setFan true, temp<31 → setFan false, temp>35 → create alarm, nhánh RPC từ dashboard |
| `T13_alarm_high_temperature_critical.jpg` | T13 | Alarm "High Temperature", mức Critical, của `GARDEN_NODE1` |

Khi có board thật, quay lại các cảnh này theo `../DEMO-T5.md` và thay ảnh.
