# RGB IoT Display Control (ESP32)

Project for controlling a 32x8 RGB LED Matrix via a Web Interface hosted on an ESP32.
โปรเจคควบคุมป้ายไฟ LED Matrix 32x8 ผ่านเว็บอินเตอร์เฟส ใช้บอร์ด ESP32

## Features (คุณสมบัติ)
- **Web Control**: Adjust Left/Right countdown numbers via a web page.
- **Speed Control**: Adjust the counting speed (100ms - 1000ms).
- **Brightness Control**: Adjust LED brightness (5% - 100%).
- **Wi-Fi AP Mode**: Connect directly to the ESP32 (SSID: `RGB_IoT_Display`, No Password).
- **Glitch-Free**: Optimized code to prevent LED flickering during Wi-Fi usage.

## Hardware (อุปกรณ์)
- ESP32 Development Board
- LED Matrix WS2812B (NeoPixel) - 256 Pixels (32x8) connected to Pin 5

## How to use (วิธีใช้งาน)
1. Upload the code to your ESP32.
2. Connect your device (Phone/PC) to Wi-Fi name: **"RGB_IoT_Display"**.
3. Open a web browser and go to `http://192.168.4.1`.
4. Control the display via the interface!

## Libraries Used
- **Adafruit NeoPixel**
