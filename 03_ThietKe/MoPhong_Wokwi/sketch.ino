#include <WiFi.h>
#include <PubSubClient.h>
#include <SPI.h>
#include <Arduino_GFX_Library.h>

// ============================================================================
// ĐỒ ÁN HỆ THỐNG NHÚNG - TNUT (HK 2026-2)
// SV: Nguyễn Hải Đăng - MSSV: K245480106014 (STT: 16) | GVHD: ThS. Đỗ Duy Cốp
// Vi điều khiển: ESP32-S3-DevKitC-1 (N16R8 - 44 chân chuẩn, 16MB Flash, 8MB PSRAM)
// Màn hình: TFT LCD 2.8"/3.2" ILI9341 (320x240 Landscape, giao tiếp SPI)
//
// GHI CHÚ NGUỒN DỮ LIỆU TRONG MÔ PHỎNG WOKWI:
// 1. Áp suất lốp (TPMS): Do Wokwi chưa hỗ trợ thu phát sóng RF BLE 2.4GHz,
//    áp suất 2 lốp trong mô phỏng được đọc từ 02 biến trở Analog gắn vào
//    GPIO4 (Lốp trước) và GPIO5 (Lốp sau) -> quy đổi 0..4095 sang 0.0..4.0 bar.
//    Trên mạch thực tế, dữ liệu giải mã từ gói BLE Advertising 18-byte (0xFF)
//    của van cảm biến DJTPMS / SYSGRATION BLE-TPMS-M2 qua hàm decodeBleTpmsFrame().
// 2. Dẫn đường (Navigation): Nhận thời gian thực từ WebApp bản đồ mở
//    OpenStreetMap/OSRM (phone_nav_webapp.html) qua WiFi/MQTT (Wokwi) hoặc
//    qua trình duyệt Bluefy Web BLE Browser trên iOS (mạch thật) / lệnh UART Serial.
// ============================================================================

// ===== QUY HOẠCH CHÂN CHUẨN TRÊN HEADER TRÁI (J1) & PHẢI (J3) CỦA ESP32-S3 =====
#define TFT_RST    9   // J1-Pin 15
#define TFT_CS    10   // J1-Pin 16
#define TFT_MOSI  11   // J1-Pin 17
#define TFT_SCK   12   // J1-Pin 18
#define TFT_MISO  13   // J1-Pin 19
#define TFT_DC    14   // J1-Pin 20
#define TFT_BL    21   // J3-Pin 40 -> Điều xung PWM qua Q2 (AO3401A P-MOSFET + R8 2.2R)

#define PIN_POT_FRONT  4   // Chỉ dùng trong mô phỏng Wokwi giả lập áp suất lốp trước
#define PIN_POT_REAR   5   // Chỉ dùng trong mô phỏng Wokwi giả lập áp suất lốp sau
#define PIN_LDR        7   // J1-Pin 7  (ADC1_CH6 đọc cầu phân áp LDR1 GL5528 + R1 10k)
#define PIN_BTN       15   // J1-Pin 8  (Nút nhấn chống nước SW1, Active-Low + lọc RC R6/C5)
#define PIN_BUZZER    16   // J1-Pin 9  (Kích tầng đệm Q1 2N2222 NPN + D3 1N4148 Flyback -> Còi 5V)
#define PIN_LED       17   // J1-Pin 10 (Qua R7 220R -> LED1 Đỏ cảnh báo)

const char* WIFI_SSID   = "Wokwi-GUEST";
const char* WIFI_PASS   = "";
const char* MQTT_BROKER = "broker.hivemq.com";
const char* MQTT_TOPIC  = "tnut/k245480106014/hud/nav";

WiFiClient espClient;
PubSubClient mqtt(espClient);

Arduino_DataBus *bus = new Arduino_HWSPI(TFT_DC, TFT_CS);
Arduino_GFX *gfx = new Arduino_ILI9341(bus, TFT_RST, 1); // Ngang 320x240

// ===== BẢNG MÀU GIAO DIỆN ĐỘ TƯƠNG PHẢN CAO =====
const uint16_t C_BG     = 0x0862;
const uint16_t C_BAR    = 0x08A4;
const uint16_t C_CARD   = 0x10C5;
const uint16_t C_ROAD   = 0x1927;
const uint16_t C_BORDER = 0x29A8;
const uint16_t C_CYAN   = 0x07FF;
const uint16_t C_CYAN_D = 0x04D5;
const uint16_t C_GREEN  = 0x07E8;
const uint16_t C_RED    = 0xF800;
const uint16_t C_RED_BG = 0x3800;
const uint16_t C_YELLOW = 0xFFE0;
const uint16_t C_WHITE  = 0xFFFF;
const uint16_t C_GREY   = 0x9CF3;

enum UiMode { MODE_NAV = 0, MODE_DAILY_TPMS = 1, MODE_SET = 2 };
UiMode uiMode = MODE_DAILY_TPMS;
int setStep = 0;

bool phoneOnline = false;
bool manualPressureOverride = false;
float fMin = 1.8, fMax = 2.8;
float rMin = 2.0, rMax = 3.2;
float frontBar = 2.2, rearBar = 2.3;
int frontTemp = 34, rearTemp = 36;
int frontBatt = 95, rearBatt = 92;
int brightnessPct = 85;

char navDir = 'R';
String navDist = "200 m";
String navStreet = "Duong 3/2 -> QL3";
int gpsSpeed = 42, speedLimit = 50;

bool alarmActive = false, alarmMuted = false;
bool needFull = true, needNav = false, needTpms = false;
unsigned long lastBlinkMs = 0, lastMqttTry = 0;
bool blinkState = false;

bool isFBad() { return (frontBar < fMin || frontBar > fMax); }
bool isRBad() { return (rearBar  < rMin || rearBar  > rMax); }

// ===== GIẢI MÃ GÓI TIN QUẢNG BÁ BLE 18-BYTE CỦA VAN DJTPMS / SYSGRATION BLE-TPMS-M2 =====
// Cấu trúc Manufacturer Specific Data (AD Type = 0xFF, 18 bytes):
// [0..1]: Company ID (0x00, 0x01)
// [2]   : Vị trí cảm biến (0x80 = Lốp trước, 0x81 = Lốp sau)
// [3..7]: Mã định danh cảm biến (Sensor MAC/ID suffix)
// [8..11]: Áp suất kiểu uint32_t Little-Endian (đơn vị Pa -> chia 100000.0f ra Bar)
// [12..15]: Nhiệt độ kiểu int32_t Little-Endian (đơn vị 0.01 C -> chia 100.0f ra độ C)
// [16]  : Dung lượng pin CR1632 (%)
// [17]  : Cờ báo rò khí nhanh (0x00 = Bình thường, 0x01 = Xì hơi nhanh)
bool decodeBleTpmsFrame(const uint8_t* mfg, size_t len) {
  if (len < 18 || mfg[0] != 0x00 || mfg[1] != 0x01) return false;
  uint32_t rawPa = (uint32_t)mfg[8] | ((uint32_t)mfg[9] << 8) |
                   ((uint32_t)mfg[10] << 16) | ((uint32_t)mfg[11] << 24);
  int32_t rawTemp = (int32_t)((uint32_t)mfg[12] | ((uint32_t)mfg[13] << 8) |
                              ((uint32_t)mfg[14] << 16) | ((uint32_t)mfg[15] << 24));
  float pBar = round((rawPa / 100000.0f) * 10.0f) / 10.0f;
  int tC = (int)round(rawTemp / 100.0f);
  if (mfg[2] == 0x80) { frontBar = pBar; frontTemp = tC; frontBatt = mfg[16]; }
  else if (mfg[2] == 0x81) { rearBar = pBar; rearTemp = tC; rearBatt = mfg[16]; }
  needTpms = true;
  return true;
}

String jsonStr(const String& s, const char* key) {
  String k = String("\"") + key + "\":\"";
  int i = s.indexOf(k);
  if (i < 0) return "";
  i += k.length();
  int j = s.indexOf('"', i);
  return (j > i) ? s.substring(i, j) : "";
}

int jsonInt(const String& s, const char* key, int defVal) {
  String k = String("\"") + key + "\":";
  int i = s.indexOf(k);
  if (i < 0) return defVal;
  return s.substring(i + k.length()).toInt();
}

void parseNavJson(const String& msg) {
  int onFlag = jsonInt(msg, "on", 1);
  if (onFlag == 0) {
    phoneOnline = false;
    if (uiMode == MODE_NAV) { uiMode = MODE_DAILY_TPMS; needFull = true; }
    return;
  }
  phoneOnline = true;
  String d = jsonStr(msg, "dir");
  if (d.length()) navDir = toupper(d.charAt(0));
  String dist = jsonStr(msg, "dist");
  if (dist.length()) navDist = dist;
  String st = jsonStr(msg, "street");
  if (st.length()) navStreet = st;
  gpsSpeed   = jsonInt(msg, "spd", gpsSpeed);
  speedLimit = jsonInt(msg, "lim", speedLimit);

  if (uiMode == MODE_DAILY_TPMS) { uiMode = MODE_NAV; needFull = true; }
  else if (uiMode == MODE_NAV)   { needNav = true; }
}

void onMqttMessage(char* topic, byte* payload, unsigned int len) {
  String msg;
  for (unsigned int i = 0; i < len; i++) msg += (char)payload[i];
  Serial.println("[MQTT] " + msg);
  parseNavJson(msg);
}

void drawTopBar() {
  gfx->fillRect(0, 0, 320, 18, C_BAR);
  gfx->setTextSize(1);
  gfx->setCursor(6, 5);
  if (uiMode == MODE_NAV) {
    gfx->setTextColor(C_CYAN);
    gfx->print(phoneOnline ? "BLE: iOS BLUEFY CONNECTED" : "MAP: DEMO / WOKWI MQTT");
  } else if (uiMode == MODE_DAILY_TPMS) {
    gfx->setTextColor(C_GREY);
    gfx->print("DI HANG NGAY | BLE CHO DT");
  } else {
    gfx->setTextColor(C_CYAN);
    gfx->print("CAI NGUONG CANH BAO TPMS (BAR)");
  }
  gfx->setTextColor(C_WHITE);
  gfx->setCursor(262, 5);
  gfx->printf("LDR:%2d%%", brightnessPct);
}

void drawTurnArrow(int cx, int cy, char dir, uint16_t col) {
  if (dir == 'S') {
    gfx->fillRect(cx - 5, cy - 3, 10, 26, col);
    gfx->fillTriangle(cx, cy - 20, cx - 15, cy - 1, cx + 15, cy - 1, col);
  } else if (dir == 'L') {
    gfx->fillRect(cx + 2, cy - 5, 10, 26, col);
    gfx->fillRect(cx - 8, cy - 5, 20, 10, col);
    gfx->fillTriangle(cx - 24, cy, cx - 6, cy - 14, cx - 6, cy + 14, col);
  } else {
    gfx->fillRect(cx - 12, cy - 5, 10, 26, col);
    gfx->fillRect(cx - 12, cy - 5, 20, 10, col);
    gfx->fillTriangle(cx + 24, cy, cx + 6, cy - 14, cx + 6, cy + 14, col);
  }
}

void drawNavBody() {
  gfx->fillRoundRect(6, 22, 308, 178, 8, C_BG);
  gfx->drawRoundRect(6, 22, 308, 178, 8, C_BORDER);

  gfx->drawLine(170, 52, 310, 42, C_ROAD);
  gfx->drawLine(170, 110, 310, 96, C_ROAD);
  gfx->drawLine(170, 165, 310, 152, C_ROAD);
  gfx->drawLine(210, 26, 232, 196, C_ROAD);
  gfx->drawLine(275, 26, 294, 196, C_ROAD);

  int rx = 235, ry = 175;
  int tx = 235, ty = 112;
  int ex = (navDir == 'L') ? 195 : (navDir == 'R' ? 282 : 235);
  int ey = (navDir == 'S') ? 52 : 90;
  int fx = (navDir == 'L') ? 210 : (navDir == 'R' ? 270 : 235);
  int fy = 42;
  for (int dx = -2; dx <= 2; dx++) {
    uint16_t c = (abs(dx) == 2) ? C_CYAN_D : C_CYAN;
    gfx->drawLine(rx + dx, ry, tx + dx, ty, c);
    gfx->drawLine(tx + dx, ty, ex + dx, ey, c);
    gfx->drawLine(ex + dx, ey, fx + dx, fy, c);
  }
  gfx->fillTriangle(rx, ry - 9, rx - 8, ry + 7, rx + 8, ry + 7, C_WHITE);
  gfx->fillTriangle(rx, ry - 6, rx - 5, ry + 5, rx + 5, ry + 5, C_CYAN);

  gfx->fillRoundRect(14, 30, 166, 102, 8, C_CARD);
  gfx->drawRoundRect(14, 30, 166, 102, 8, C_CYAN);
  drawTurnArrow(46, 62, navDir, C_CYAN);
  gfx->setTextColor(C_WHITE);
  gfx->setTextSize(3);
  gfx->setCursor(78, 46);
  gfx->print(navDist.substring(0, 5));
  gfx->setTextColor(C_GREY);
  gfx->setTextSize(1);
  gfx->setCursor(78, 76);
  gfx->print(navDir == 'L' ? "Re trai" : (navDir == 'R' ? "Re phai" : "Di thang"));
  gfx->drawFastHLine(22, 96, 150, C_BORDER);
  gfx->setTextColor(C_YELLOW);
  gfx->setTextSize(1);
  gfx->setCursor(22, 108);
  gfx->print(navStreet.substring(0, 24));

  gfx->fillCircle(34, 168, 20, C_RED);
  gfx->fillCircle(34, 168, 15, C_WHITE);
  gfx->setTextSize(2);
  gfx->setTextColor(0x0000);
  gfx->setCursor(23, 161);
  gfx->printf("%2d", speedLimit);

  gfx->fillRoundRect(64, 148, 86, 40, 8, C_CARD);
  gfx->drawRoundRect(64, 148, 86, 40, 8, C_BORDER);
  gfx->setTextSize(3);
  gfx->setTextColor(C_WHITE);
  gfx->setCursor(72, 157);
  gfx->printf("%2d", gpsSpeed);
  gfx->setTextSize(1);
  gfx->setTextColor(C_CYAN);
  gfx->setCursor(114, 171);
  gfx->print("km/h");
}

void drawNavBottomTpmsBar() {
  bool fb = isFBad(), rb = isRBad(), anyBad = (fb || rb);
  gfx->fillRoundRect(6, 206, 308, 28, 6, anyBad ? C_RED_BG : C_CARD);
  gfx->drawRoundRect(6, 206, 308, 28, 6, anyBad ? C_RED : C_GREEN);

  gfx->fillCircle(18, 220, 4, fb ? C_RED : C_GREEN);
  gfx->setTextSize(1);
  gfx->setTextColor(fb ? C_YELLOW : C_WHITE);
  gfx->setCursor(28, 216);
  gfx->printf("TRUOC: %.1f bar (%dC)", frontBar, frontTemp);

  gfx->drawFastVLine(162, 212, 16, C_BORDER);

  gfx->fillCircle(174, 220, 4, rb ? C_RED : C_GREEN);
  gfx->setTextColor(rb ? C_YELLOW : C_WHITE);
  gfx->setCursor(184, 216);
  gfx->printf("SAU: %.1f bar (%dC)", rearBar, rearTemp);
}

void drawDailyTpmsCard(int x, const char* title, float bar, int temp, float lo, float hi, bool bad) {
  gfx->fillRoundRect(x, 42, 148, 164, 10, bad ? C_RED_BG : C_CARD);
  gfx->drawRoundRect(x, 42, 148, 164, 10, bad ? C_RED : C_GREEN);
  gfx->fillCircle(x + 132, 56, 5, bad ? C_RED : C_GREEN);

  gfx->setTextSize(1);
  gfx->setTextColor(bad ? C_YELLOW : C_CYAN);
  gfx->setCursor(x + 12, 53);
  gfx->print(title);

  gfx->setTextSize(4);
  gfx->setTextColor(C_WHITE);
  gfx->setCursor(x + 22, 86);
  gfx->printf("%.1f", bar);

  gfx->setTextSize(2);
  gfx->setTextColor(bad ? C_YELLOW : C_GREEN);
  gfx->setCursor(x + 22, 128);
  gfx->printf("bar %dC", temp);

  gfx->drawFastHLine(x + 12, 156, 124, C_BORDER);
  gfx->setTextSize(1);
  gfx->setTextColor(C_GREY);
  gfx->setCursor(x + 12, 166);
  gfx->printf("Nguong: %.1f - %.1f", lo, hi);

  gfx->setTextColor(bad ? C_YELLOW : C_GREEN);
  gfx->setCursor(x + 12, 184);
  gfx->print(bad ? (bar < lo ? "CANH BAO: NON HOI!" : "CANH BAO: QUA AP!") : "TRANG THAI: AN TOAN");
}

void drawDailyTpmsScreen() {
  gfx->setTextSize(1);
  gfx->setTextColor(C_CYAN);
  gfx->setCursor(82, 26);
  gfx->print("GIAM SAT AP SUAT LOP (TPMS)");
  drawDailyTpmsCard(8,   "LOP TRUOC (F)", frontBar, frontTemp, fMin, fMax, isFBad());
  drawDailyTpmsCard(164, "LOP SAU (R)",   rearBar,  rearTemp,  rMin, rMax, isRBad());
  gfx->fillRoundRect(8, 212, 304, 22, 5, C_CARD);
  gfx->setTextColor(C_GREY);
  gfx->setCursor(22, 219);
  gfx->print("Bam: Doi man/Tat coi | Giu 1s: Cai nguong");
}

void drawSetRow(int y, const char* lbl, float val, bool sel) {
  gfx->fillRoundRect(12, y, 296, 38, 8, sel ? 0x1209 : C_CARD);
  gfx->drawRoundRect(12, y, 296, 38, 8, sel ? C_CYAN : C_BORDER);
  if (sel) gfx->fillRect(12, y + 4, 5, 30, C_CYAN);
  gfx->setTextSize(1);
  gfx->setTextColor(sel ? C_WHITE : C_GREY);
  gfx->setCursor(26, y + 15);
  gfx->print(lbl);
  gfx->setTextSize(2);
  gfx->setTextColor(sel ? C_CYAN : C_WHITE);
  gfx->setCursor(226, y + 11);
  gfx->printf("%.1f", val);
  gfx->setTextSize(1);
  gfx->setCursor(280, y + 16);
  gfx->print("bar");
}

void drawSetScreen() {
  drawSetRow(26,  "LOP TRUOC - NGUONG THAP (MIN)", fMin, setStep == 0);
  drawSetRow(72,  "LOP TRUOC - NGUONG CAO  (MAX)", fMax, setStep == 1);
  drawSetRow(118, "LOP SAU   - NGUONG THAP (MIN)", rMin, setStep == 2);
  drawSetRow(164, "LOP SAU   - NGUONG CAO  (MAX)", rMax, setStep == 3);
  gfx->fillRoundRect(12, 210, 296, 22, 5, C_CARD);
  gfx->setTextSize(1);
  gfx->setTextColor(C_YELLOW);
  gfx->setCursor(36, 217);
  gfx->print("Bam:+0.1 bar  |  Giu 1s: Tiep / Luu");
}

void renderFull() {
  gfx->fillScreen(C_BG);
  drawTopBar();
  if (uiMode == MODE_NAV) { drawNavBody(); drawNavBottomTpmsBar(); }
  else if (uiMode == MODE_DAILY_TPMS) { drawDailyTpmsScreen(); }
  else { drawSetScreen(); }
}

void onShortPress() {
  if (uiMode == MODE_SET) {
    if (setStep == 0) { fMin += 0.1; if (fMin > 2.45) fMin = 1.4; }
    if (setStep == 1) { fMax += 0.1; if (fMax > 3.65) fMax = 2.6; }
    if (setStep == 2) { rMin += 0.1; if (rMin > 2.65) rMin = 1.6; }
    if (setStep == 3) { rMax += 0.1; if (rMax > 3.85) rMax = 2.8; }
    drawSetScreen();
    return;
  }
  if (alarmActive && !alarmMuted) {
    alarmMuted = true; noTone(PIN_BUZZER);
    Serial.println("[BTN] Da tat tieng coi bao dong");
    return;
  }
  uiMode = (uiMode == MODE_NAV) ? MODE_DAILY_TPMS : MODE_NAV;
  needFull = true;
}

void onLongPress() {
  if (uiMode != MODE_SET) { uiMode = MODE_SET; setStep = 0; needFull = true; }
  else {
    setStep++;
    if (setStep > 3) { uiMode = phoneOnline ? MODE_NAV : MODE_DAILY_TPMS; needFull = true; }
    else drawSetScreen();
  }
}

void handleSerialCommands() {
  if (!Serial.available()) return;
  String cmd = Serial.readStringUntil('\n');
  cmd.trim();
  if (cmd == "MODE_NAV") { phoneOnline = true; uiMode = MODE_NAV; needFull = true; Serial.println("OK:MODE_NAV"); }
  else if (cmd == "MODE_TPMS") { uiMode = MODE_DAILY_TPMS; needFull = true; Serial.println("OK:MODE_TPMS"); }
  else if (cmd == "MODE_SET") { uiMode = MODE_SET; setStep = 0; needFull = true; Serial.println("OK:MODE_SET"); }
  else if (cmd == "ALARM") {
    manualPressureOverride = true; frontBar = 2.2; rearBar = 1.4; alarmMuted = false;
    uiMode = MODE_DAILY_TPMS; needFull = true;
    digitalWrite(PIN_LED, HIGH); tone(PIN_BUZZER, 2200);
    Serial.println("OK:ALARM_1.4_BAR");
  } else if (cmd == "NORMAL") {
    manualPressureOverride = false; alarmMuted = false; needFull = true;
    Serial.println("OK:NORMAL_ADC");
  } else if (cmd.startsWith("{")) {
    parseNavJson(cmd);
  }
}

void checkMqtt() {
  if (mqtt.connected()) { mqtt.loop(); return; }
  if (millis() - lastMqttTry < 4000) return;
  lastMqttTry = millis();
  String cid = "wokwi_hud_" + String((uint32_t)esp_random(), HEX);
  if (mqtt.connect(cid.c_str())) {
    mqtt.subscribe(MQTT_TOPIC);
    Serial.println("[MQTT] Subscribed: " + String(MQTT_TOPIC));
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_LED, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_BTN, INPUT_PULLUP);
  pinMode(TFT_BL, OUTPUT);
  digitalWrite(TFT_BL, HIGH); // Wokwi ILI9341 LED pin active-HIGH (mạch thật Q2 AO3401A dùng PWM đảo cực)

  SPI.begin(TFT_SCK, TFT_MISO, TFT_MOSI, TFT_CS);
  gfx->begin();
  renderFull();

  WiFi.begin(WIFI_SSID, WIFI_PASS);
  for (int i = 0; i < 16 && WiFi.status() != WL_CONNECTED; i++) { delay(200); }
  mqtt.setServer(MQTT_BROKER, 1883);
  mqtt.setCallback(onMqttMessage);
  Serial.println("SIM_READY");
}

void loop() {
  handleSerialCommands();
  if (WiFi.status() == WL_CONNECTED) checkMqtt();

  static float prevF = -1, prevR = -1;
  static int prevLdr = -1;
  if (!manualPressureOverride) {
    frontBar = round((analogRead(PIN_POT_FRONT) / 4095.0) * 40.0) / 10.0;
    rearBar  = round((analogRead(PIN_POT_REAR)  / 4095.0) * 40.0) / 10.0;
  }
  brightnessPct = map(analogRead(PIN_LDR), 0, 4095, 99, 15);

  static bool down = false, longDone = false;
  static unsigned long tDown = 0;
  bool p = (digitalRead(PIN_BTN) == LOW);
  if (p && !down) { down = true; longDone = false; tDown = millis(); }
  else if (p && down && !longDone && (millis() - tDown >= 700)) { longDone = true; onLongPress(); }
  else if (!p && down) { down = false; if (!longDone && (millis() - tDown > 40)) onShortPress(); }

  if (frontBar != prevF || rearBar != prevR) { prevF = frontBar; prevR = rearBar; needTpms = true; }
  if (abs(brightnessPct - prevLdr) >= 5) { prevLdr = brightnessPct; drawTopBar(); }

  bool badNow = (isFBad() || isRBad());
  if (!badNow) { alarmActive = false; alarmMuted = false; digitalWrite(PIN_LED, LOW); noTone(PIN_BUZZER); }
  else alarmActive = true;

  if (alarmActive && millis() - lastBlinkMs >= 320) {
    lastBlinkMs = millis(); blinkState = !blinkState;
    digitalWrite(PIN_LED, blinkState ? HIGH : LOW);
    if (!alarmMuted && blinkState) tone(PIN_BUZZER, 2200);
    else noTone(PIN_BUZZER);
  }

  if (needFull) { renderFull(); needFull = false; needNav = false; needTpms = false; }
  else {
    if (needNav && uiMode == MODE_NAV) { drawTopBar(); drawNavBody(); needNav = false; }
    if (needTpms) {
      if (uiMode == MODE_NAV) drawNavBottomTpmsBar();
      else if (uiMode == MODE_DAILY_TPMS) drawDailyTpmsScreen();
      needTpms = false;
    }
  }
  delay(20);
}
