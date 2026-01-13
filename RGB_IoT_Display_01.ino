#include <Adafruit_NeoPixel.h>
#include <WebServer.h>
#include <WiFi.h>

// ====== จอและพิน ======
const uint16_t PixelWidth = 32; // จำนวนคอลัมน์
const uint16_t PixelHeight = 8; // จำนวนแถว
const uint16_t PixelCount = PixelWidth * PixelHeight;
#define LED_PIN 5

Adafruit_NeoPixel strip(PixelCount, LED_PIN, NEO_GRB + NEO_KHZ800);

// ====== Variables ======
uint16_t leftVal = 0;               // นับขึ้น 0..999
int16_t rightVal = 999;             // นับลง 999..0
unsigned long updateInterval = 500; // ความเร็วเริ่มต้น 500ms
unsigned long lastUpdate = 0;

// [EDITED] เพิ่มตัวแปรความสว่าง เริ่มต้น 50%
uint8_t brightness = 50;

// ====== Wi-Fi & Web Server ======
const char *ssid = "RGB_IoT_Display";
// No password for open AP
IPAddress local_IP(192, 168, 4, 1);
IPAddress gateway(192, 168, 4, 1);
IPAddress subnet(255, 255, 255, 0);

WebServer server(80);

// ====== HTML Page ======
const char index_html[] PROGMEM = R"rawliteral(
<!DOCTYPE HTML><html>
<head>
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <style>
    body { font-family: Arial; text-align: center; margin:0; padding:20px; background-color: #222; color: #fff; }
    h2 { color: #00ff00; }
    .card { background-color: #333; max-width: 400px; margin: auto; padding: 20px; border-radius: 10px; box-shadow: 0 4px 8px 0 rgba(0,0,0,0.2); }
    input[type=number], input[type=range] { width: 80%; padding: 10px; margin: 10px 0; border-radius: 5px; border: none; }
    input[type=submit] { background-color: #4CAF50; color: white; padding: 12px 20px; border: none; border-radius: 5px; cursor: pointer; width: 100%; font-size: 16px; }
    input[type=submit]:hover { background-color: #45a049; }
    label { font-size: 1.2rem; display: block; margin-top: 10px; }
    .val-display { font-size: 1.5rem; color: #00ffff; margin-bottom: 20px; }
  </style>
</head>
<body>
  <div class="card">
    <h2>RGB IoT Display Control</h2>
    <div class="val-display">
      Left: <span id="l">%LEFT%</span> | Right: <span id="r">%RIGHT%</span>
    </div>
    <form action="/set" method="GET">
      <label for="left">Set Left Value (0-999):</label>
      <input type="number" id="left" name="left" min="0" max="999" value="%LEFT%">
      
      <label for="right">Set Right Value (0-999):</label>
      <input type="number" id="right" name="right" min="0" max="999" value="%RIGHT%">
      
      <label for="speed">Speed (ms): <span id="speedVal">%SPEED%</span></label>
      <input type="range" id="speed" name="speed" min="100" max="1000" value="%SPEED%" oninput="document.getElementById('speedVal').innerText = this.value">
      
      <!-- [EDITED] เพิ่ม Slider ปรับความสว่าง 5-100% -->
      <label for="brightness">Brightness (%): <span id="brightVal">%BRIGHTNESS%</span></label>
      <input type="range" id="brightness" name="brightness" min="5" max="100" value="%BRIGHTNESS%" oninput="document.getElementById('brightVal').innerText = this.value">
      
      <input type="submit" value="Update Settings">
    </form>
  </div>
</body>
</html>
)rawliteral";

// ====== Helper Functions ======

// ====== Mapping (x,y) -> index แบบ column-major serpentine ======
inline uint16_t indexFromXY(uint16_t x, uint16_t y) {
  if (x % 2 == 0)
    return x * PixelHeight + y;                   // คอลัมน์คู่ ไล่ลง
  return x * PixelHeight + (PixelHeight - 1 - y); // คอลัมน์คี่ ไล่ขึ้น
}

// ====== ฟอนต์เลข 3x5 ======
const uint8_t font3x5[10][5] = {
    {0b111, 0b101, 0b101, 0b101, 0b111}, // 0
    {0b010, 0b110, 0b010, 0b010, 0b111}, // 1
    {0b111, 0b001, 0b111, 0b100, 0b111}, // 2
    {0b111, 0b001, 0b111, 0b001, 0b111}, // 3
    {0b101, 0b101, 0b111, 0b001, 0b001}, // 4
    {0b111, 0b100, 0b111, 0b001, 0b111}, // 5
    {0b111, 0b100, 0b111, 0b101, 0b111}, // 6
    {0b111, 0b001, 0b010, 0b100, 0b100}, // 7
    {0b111, 0b101, 0b111, 0b101, 0b111}, // 8
    {0b111, 0b101, 0b111, 0b001, 0b111}  // 9
};

// วาดตัวเลข 1 หลัก (3x5)
void drawDigit3x5(uint16_t x, uint16_t y, uint8_t digit, uint32_t color) {
  if (digit > 9)
    return;
  for (uint8_t row = 0; row < 5; row++) {
    uint8_t bits = font3x5[digit][row];
    for (uint8_t col = 0; col < 3; col++) {
      if (bits & (1 << (2 - col))) { // bit2 = พิกเซลซ้ายสุด
        uint16_t xx = x + col;
        uint16_t yy = y + row;
        if (xx < PixelWidth && yy < PixelHeight) {
          strip.setPixelColor(indexFromXY(xx, yy), color);
        }
      }
    }
  }
}

// วาดเส้นแนวตั้งความสูงเต็มจอที่คอลัมน์ x
void drawVLine(uint16_t x, uint32_t color) {
  if (x >= PixelWidth)
    return;
  for (uint16_t y = 0; y < PixelHeight; y++) {
    strip.setPixelColor(indexFromXY(x, y), color);
  }
}

// วาดตัวเลข 0..999
void drawNumberInArea(uint16_t areaX, uint16_t areaW, uint16_t value,
                      uint32_t color) {
  const uint8_t glyphW = 3;
  const uint8_t glyphH = 5;
  const uint8_t spacing = 1;                         // เว้น 1 คอลัมน์ระหว่างหลัก
  const uint8_t yStart = (PixelHeight - glyphH) / 2; // จัดกลางแนวตั้ง (=1)

  uint8_t digits[3];
  uint8_t count = 0;

  if (value >= 100) {
    digits[0] = (value / 100) % 10;
    digits[1] = (value / 10) % 10;
    digits[2] = value % 10;
    count = 3;
  } else if (value >= 10) {
    digits[0] = (value / 10) % 10;
    digits[1] = value % 10;
    count = 2;
  } else {
    digits[0] = value % 10;
    count = 1;
  }

  uint8_t totalW = count * glyphW + (count - 1) * spacing;
  int16_t xStart = areaX + (int16_t)(areaW - totalW) / 2;
  if (xStart < (int16_t)areaX)
    xStart = areaX;

  for (uint8_t i = 0; i < count; i++) {
    uint16_t x = xStart + i * (glyphW + spacing);
    drawDigit3x5(x, yStart, digits[i], color);
  }
}

// ====== Web Handlers ======
void handleRoot() {
  String s = index_html;
  s.replace("%LEFT%", String(leftVal));
  uint16_t rightSafe = (rightVal < 0) ? 0 : (uint16_t)rightVal;
  s.replace("%RIGHT%", String(rightSafe));
  s.replace("%SPEED%", String(updateInterval));
  // [EDITED] ส่งค่าความสว่างปัจจุบันไปแสดงหน้าเว็บ
  s.replace("%BRIGHTNESS%", String(brightness));
  server.send(200, "text/html", s);
}

void handleSet() {
  if (server.hasArg("left")) {
    leftVal = server.arg("left").toInt();
  }
  if (server.hasArg("right")) {
    rightVal = server.arg("right").toInt();
  }
  if (server.hasArg("speed")) {
    updateInterval = server.arg("speed").toInt();
    if (updateInterval < 100)
      updateInterval = 100;
    if (updateInterval > 1000)
      updateInterval = 1000;
  }
  // [EDITED] รับค่า Brightness และปรับที่จอทันที
  if (server.hasArg("brightness")) {
    int b = server.arg("brightness").toInt();
    if (b < 5)
      b = 5;
    if (b > 100)
      b = 100;
    brightness = b;
    // Map 0-100% -> 0-255 PWM
    uint8_t rawBrightness = map(brightness, 0, 100, 0, 255);
    strip.setBrightness(rawBrightness);
  }

  // Redirect back to root to see changes
  server.sendHeader("Location", "/");
  server.send(303);
}

void setup() {
  strip.begin();
  // [EDITED] ตั้งค่าความสว่างเริ่มต้น
  strip.setBrightness(map(brightness, 0, 100, 0, 255));
  strip.show();

  // Setup Wi-Fi AP
  WiFi.mode(WIFI_AP);
  // [ADDED] ปิดโหมดประหยัดพลังงานของ Wi-Fi เพื่อลดสัญญาณรบกวน (Fix Glitches)
  WiFi.setSleep(false);

  WiFi.softAPConfig(local_IP, gateway, subnet);
  WiFi.softAP(ssid);

  // Setup Server
  server.on("/", handleRoot);
  server.on("/set", handleSet);
  server.begin();

  lastUpdate = millis();
}

void loop() {
  server.handleClient();

  unsigned long currentMillis = millis();

  if (currentMillis - lastUpdate >= updateInterval) {
    lastUpdate = currentMillis;

    // อัปเดตตัวนับ
    leftVal = (leftVal + 1) % 1000;
    rightVal = (rightVal - 1 < 0) ? 999 : (rightVal - 1);

    // Render
    // [EDITED] ปรับค่าสีพื้นฐานให้เป็นค่าสูงสุด (255) เพื่องให้ slider
    // ปรับความสว่างควบคุมได้เต็มช่วง 0-100% เดิมกำหนดไว้ต่ำมาก (3, 5) ทำให้ปรับ 100%
    // ก็ยังไม่สว่าง
    uint32_t colorLine = strip.Color(255, 0, 0);
    uint32_t colorLeft = strip.Color(0, 255, 0);
    uint32_t colorRight = strip.Color(0, 0, 255);

    strip.clear();
    const uint16_t midX = 15;
    drawVLine(midX, colorLine);

    drawNumberInArea(0, 16, leftVal, colorLeft);
    uint16_t rightSafe = (rightVal < 0) ? 0u : (uint16_t)rightVal;
    drawNumberInArea(16, 16, rightSafe, colorRight);

    // [ADDED] ปิด Interrupt ชั่วคราวขณะส่งข้อมูลลงจอ เพื่อป้องกันแสงเพี้ยน (Fix Glitches)
    noInterrupts();
    strip.show();
    interrupts();
  }
}
