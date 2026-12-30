# Thiết bị gắn ghi đông xe máy hỗ trợ dẫn đường và giám sát, cảnh báo áp suất lốp (ESP32-S3)

- **Sinh viên thực hiện:** Nguyễn Hải Đăng — **MSSV:** `K245480106014` (STT: 16)
- **Giảng viên hướng dẫn:** ThS. Đỗ Duy Cốp — Học kỳ `2026-2`
- **Trường:** Đại học Kỹ thuật Công nghiệp — Đại học Thái Nguyên (TNUT)

## 1. Cấu trúc hồ sơ dự án
- `01_BaoCao/`: Báo cáo tiến độ Tuần 3–4 (bản cập nhật nền trắng chữ đen hoàn chỉnh theo 07 góp ý kỹ thuật của GVHD), Đề xuất đề tài Tuần 1–2 và Phiếu giao nhiệm vụ.
- `02_MaNguon/`:
  - `firmware_esp32s3/sketch.ino`: Mã nguồn ESP32-S3 hỗ trợ 3 chế độ hiển thị thích ứng (`MODE_NAV`, `MODE_DAILY_TPMS`, `MODE_SET`), cảnh báo còi + LED đỏ, giải mã gói quảng bá BLE 18-byte của cảm biến van lốp `DJTPMS / SYSGRATION BLE-TPMS-M2`, và nhận dữ liệu dẫn đường.
  - `webapp_map_osrm/phone_nav_webapp.html`: WebApp bản đồ mã nguồn mở (**OpenStreetMap + OSRM**) chạy qua trình duyệt **Bluefy – Web BLE Browser** trên iOS (hoặc Chrome trên Android) để truyền hướng rẽ BLE GATT xuống ESP32-S3, đồng thời hỗ trợ cầu nối MQTT cho mô phỏng Wokwi.
- `03_ThietKe/`:
  - `KiCad_Project/`: Dự án KiCad 10.0.9 chính thức (`MotoHUD_ESP32S3.kicad_pro`, `.kicad_sch`, `.kicad_pcb`, thư viện local `Moto.kicad_sym`, `MotoFP.pretty`), kèm báo cáo kiểm tra **`ERC_Report.rpt` (0 Errors, 0 Warnings)** và **`DRC_Report.rpt` (0 DRC violations, 0 unconnected pads, 0 schematic parity issues)**.
  - `Schematic_KiCad_ChinhThuc.pdf`, `PCB_Top_FCu_KiCad.pdf`, `PCB_Bottom_BCu_KiCad.pdf`, `PCB_3D_Top_KiCad.png`: Bản vẽ xuất trực tiếp từ KiCad.
  - `BOM_Va_BangTinhNguon_Tuan3_4.csv`: Danh mục đầy đủ 29 linh kiện trên PCB + 02 van BLE TPMS và bảng cân bằng công suất nguồn (`Buck MP1584EN 5.25V -> D2 -> +5V_SYS 4.93V`, `SMBJ15A`, `C1 100uF/35V`, `Q2 AO3401A + R8 2.2Ω`).
  - `MoPhong_Wokwi/`: File mô phỏng `diagram.json`, `sketch.ino`, `libraries.txt` kèm 04 ảnh chụp kết quả chạy mô phỏng thực tế trên Wokwi.
- `04_TaiLieu/`: Danh mục Datasheet và tài liệu kỹ thuật tham khảo.
- `05_VideoDemo/`: Video giới thiệu và minh họa giao diện ban đầu.

## 2. Nguồn dữ liệu trong mô phỏng Wokwi
Do trình mô phỏng Wokwi không hỗ trợ thu phát sóng RF Bluetooth BLE 2.4 GHz:
1. **Áp suất lốp (TPMS):** Được giả lập bằng **02 biến trở xoay Analog (`potFront` trên `GPIO4`, `potRear` trên `GPIO5`)** quy đổi điện áp `0 – 3.3V` sang `0.0 – 4.0 bar`.
2. **Dẫn đường (Navigation):** Truyền thời gian thực từ `phone_nav_webapp.html` (OpenStreetMap/OSRM) qua `WiFi (Wokwi-GUEST)` + `MQTT (broker.hivemq.com)` hoặc qua lệnh `UART Serial Monitor` (`MODE_NAV`, `MODE_TPMS`, `MODE_SET`, `ALARM`).
