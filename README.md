# Đồ án Hệ thống nhúng (HK 2026-2): Thiết bị gắn ghi đông xe máy hỗ trợ dẫn đường và giám sát, cảnh báo áp suất lốp

- **Sinh viên thực hiện:** Nguyễn Hải Đăng — **MSSV:** `K245480106014` (STT: 16)
- **Giảng viên hướng dẫn:** ThS. Đỗ Duy Cốp
- **Trường:** Đại học Kỹ thuật Công nghiệp — Đại học Thái Nguyên (TNUT)
- **Link GitHub chính thức:** https://github.com/haidang2024summer-cell/do-an-he-thong-nhung-esp32-s3

## Cấu trúc thư mục chuẩn (5 thư mục theo Phiếu giao nhiệm vụ)
- `01_BaoCao/`: Báo cáo tiến độ Tuần 3–4 bản cập nhật hoàn thiện (`BaoCao_TienDo_Tuan3_4_K245480106014_NguyenHaiDang.pdf`), Đề xuất Tuần 1–2 và Phiếu giao nhiệm vụ.
- `02_MaNguon/`: Firmware `ESP32-S3` (`Arduino_GFX`, giải mã BLE 18-byte `BLE-TPMS-M2`, 3 chế độ hiển thị + báo động còi/LED) và WebApp bản đồ mở `OpenStreetMap + OSRM` hỗ trợ kết nối **Web Bluetooth GATT** qua ứng dụng **Bluefy – Web BLE Browser** trên iOS (cùng cầu nối MQTT cho Wokwi).
- `03_ThietKe/`:
  - `KiCad_Project/`: File gốc KiCad 10.0.9 (`MotoHUD_ESP32S3.kicad_pro`, `MotoHUD_ESP32S3.kicad_sch`, `MotoHUD_ESP32S3.kicad_pcb`, thư viện local `Moto.kicad_sym` & `MotoFP.pretty`) kèm kết quả kiểm tra **`ERC_Report.rpt` (0 Errors, 0 Warnings)** và **`DRC_Report.rpt` (0 DRC violations, 0 unconnected pads)**.
  - `MoPhong_Wokwi/`: File mô phỏng `diagram.json`, `sketch.ino`, `libraries.txt` kèm 04 ảnh chụp kết quả chạy mô phỏng 3 chế độ hiển thị và trạng thái báo động vượt ngưỡng.
  - `BOM_Va_BangTinhNguon_Tuan3_4.csv`: Danh mục đầy đủ 29 linh kiện trên PCB + 02 van BLE TPMS và bảng tính nguồn (`Buck MP1584EN 5.25V`, `TVS1 SMBJ15A`, `C1 100uF/35V`, `Q2 AO3401A + R8 2.2Ω`).
- `04_TaiLieu/`: Danh mục Datasheet và nguyên lý hoạt động chi tiết của các module chính.
- `05_VideoDemo/`: Thư mục lưu video demo kiểm thử hệ thống.
