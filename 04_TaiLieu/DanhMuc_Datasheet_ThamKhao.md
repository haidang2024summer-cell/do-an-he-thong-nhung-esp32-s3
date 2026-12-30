# Danh mục Tài liệu kỹ thuật (Datasheet) & Nguyên lý bên trong các Module chính

*(Tài liệu phục vụ Mục 3.5 & Mục 10 Phiếu giao nhiệm vụ của ThS. Đỗ Duy Cốp)*

## 1. Vi điều khiển `ESP32-S3-DevKitC-1` (`ESP32-S3-WROOM-1 N16R8`, 44 chân)
- **Datasheet Module:** https://www.espressif.com/sites/default/files/documentation/esp32-s3-wroom-1_wroom-1u_datasheet_en.pdf
- **Sơ đồ chân DevKitC-1 v1.1 (2×22 = 44 chân, khoảng cách hai hàng 22.86 mm):** https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/hw-reference/esp32s3/user-guide-devkitc-1.html
- **Nguyên lý cốt lõi:**
  - Kiến trúc Dual-Core Xtensa LX7 32-bit (`240 MHz`), tích hợp `16 MB SPI Flash` và **`8 MB Octal PSRAM`** (đủ cấp phát bộ đệm khung hình `320×240 RGB565` = `153.6 KB` không lo tràn Heap khi chạy đồng thời ngăn xếp BLE).
  - Khối RF 2.4 GHz **BLE 5.0 Dual-Role (NimBLE)**: chia khe thời gian (Time-Division Multiplexing) để vừa làm *BLE Scanner* thu gói quảng bá không kết nối từ 02 van lốp, vừa làm *BLE GATT Server* nhận hướng rẽ từ ứng dụng **Bluefy – Web BLE Browser** trên điện thoại iOS (hoặc Chrome trên Android).

## 2. Cảm biến áp suất lốp gắn van ngoài `DJTPMS BLE-TPMS-M2` (Chipset `SYSGRATION / Silergy`)
- **Cấu tạo bên trong van:**
  1. **Cảm biến áp suất MEMS Piezoresistive:** Cầu điện trở áp trở Wheatstone trên màng silicon biến dạng theo áp suất khí nén (`0 – 6.0 Bar`, sai số `±0.1 Bar`).
  2. **Cảm biến nhiệt độ NTC & Gia tốc kế:** Đo nhiệt độ lốp (`-20..85 °C`) và đánh thức tần suất phát sóng khi bánh xe lăn.
  3. **Gói quảng bá BLE Advertising (`AD Type = 0xFF`, 18 byte):**
     - `Byte 0..1`: Company ID (`0x00 0x01`)
     - `Byte 2`: Định danh vị trí (`0x80` = Lốp trước, `0x81` = Lốp sau)
     - `Byte 3..7`: Mã Serial / MAC ID cảm biến
     - `Byte 8..11`: Áp suất (`uint32_t` Little-Endian, đơn vị `Pa` → chia `100000` ra `Bar`)
     - `Byte 12..15`: Nhiệt độ (`int32_t` Little-Endian, đơn vị `0.01 °C` → chia `100` ra `°C`)
     - `Byte 16`: Dung lượng pin `CR1632` (`0 – 100%`)
     - `Byte 17`: Cờ cảnh báo rò khí nhanh (`0x00` = Bình thường, `0x01` = Xì hơi nhanh)

## 3. Màn hình `TFT LCD 2.8" / 3.2" (Driver ILI9341)` & Tầng đệm đèn nền `AO3401A`
- **Datasheet Ilitek ILI9341:** https://cdn-shop.adafruit.com/datasheets/ILI9341.pdf
- **Datasheet P-MOSFET AO3401A:** http://www.aosmd.com/res/data_sheets/AO3401A.pdf
- **Nguyên lý điều khiển đèn nền:** Dùng P-Channel MOSFET mức logic `AO3401A` ($R_{DS(\text{on})} \approx 0.05\ \Omega$ tại $V_{GS} = -3.3\text{ V}$) kết hợp điện trở `R8 = 2.2 Ω`. Ở dòng đèn nền định mức `60 mA`, tổng sụt áp trên `Q2` và `R8` chỉ là `0.003 V + 0.132 V = 0.135 V`, giữ điện áp chân `LED` đạt **`3.17 V`**, đảm bảo độ sáng 100% ngoài nắng.

## 4. IC Hạ áp xung `MP1584EN` (`12V -> 5.25V`)
- **Datasheet MPS MP1584EN:** https://www.monolithicpower.com/en/documentview/productdocument/index/version/2/document_type/Datasheet/lang/en/sku/MP1584EN-LF-Z/
- **Dải áp đầu vào tối đa:** `4.5 V – 28 V` (tần số đóng cắt `~1.5 MHz`, hiệu suất `~86%`). Ngõ ra được chỉnh cố định **`5.25 V`** để sau Diode Schottky OR-ing `D2 (SS34, Vf ≈ 0.32 V)` điện áp hệ thống `+5V_SYS` đạt **`4.93 V`**.

## 5. Linh kiện bảo vệ: Diode Schottky `SS34`, TVS `SMBJ15A` & Tụ lọc `C1 (100µF/35V)`
- **SS34 (3A / 40V Schottky):** Sụt áp thuận thấp (`Vf ≈ 0.32 V`), dùng chống đấu ngược cực `D1` và chống xông áp ngược cổng USB-C `D2`.
- **SMBJ15A (600W Unidirectional TVS — Littelfuse):** Điện áp làm việc $V_{WM} = 15.0\text{ V}$ (cao hơn mức sạc ắc quy xe máy `14.4 V`), điện áp đánh thủng $V_{BR} = 16.7 - 18.5\text{ V}$, **điện áp kẹp cực đại $V_C = 24.4\text{ V}$** (tại $I_{PP} = 24.6\text{ A}$). Mức kẹp `24.4 V` bảo vệ an toàn tuyệt đối cho ngõ vào tối đa `28 V` của IC `MP1584EN` và tụ lọc đầu vào **`C1 = 100 µF / 35 V`**.
