#define USE_NIMBLE
#include <Arduino.h>
#include <Wire.h>
#include <QMI8658.h>
#include <BleMouse.h>
#include <Arduino_GFX_Library.h>

// ── DISPLAY CONFIG (Waveshare ESP32-C6-LCD-1.3) ──
#define TFT_DC  15
#define TFT_CS  14
#define TFT_SCK 7
#define TFT_MOSI 6
#define TFT_MISO 5
#define TFT_RST 21
#define TFT_BL  22

Arduino_DataBus* bus = new Arduino_HWSPI(TFT_DC, TFT_CS, TFT_SCK, TFT_MOSI, TFT_MISO);
Arduino_GFX* gfx = new Arduino_ST7789(bus, TFT_RST, 0 /*rotation*/, true /*IPS*/, 
                                      240 /*w*/, 240 /*h*/, 
                                      0 /*col_offset1*/, 80 /*row_offset1*/, 
                                      0 /*col_offset2*/, 80 /*row_offset2*/);

// ── COLOR PALETTE ──
#define C_BG  0x0000 // Black
#define C_FG  0xFFFF // White
#define C_CYAN 0x07FF
#define C_PINK 0xF81F

// ── I2C & IMU CONFIG (QMI8658 Onboard) ──
#define SDA_PIN 20
#define SCL_PIN 19
QMI8658 imu;

// ── BLE MOUSE ──
BleMouse bleMouse("Tabbie AirMouse", "ESP32", 100);

// ── INPUT PINS (Jumpers & Boot Button) ──
#define LEFT_JUMPER_PIN  2  // GP2 exposed on header -> Connect to GND to Left Click
#define RIGHT_JUMPER_PIN 3  // GP3 exposed on header -> Connect to GND to Right Click
#define BOOT_BUTTON_PIN  9  // Physical Boot Button on ESP32-C6 board -> acts as Left Click

// ── MOUSE TUNING ──
const float SENSITIVITY = 2.2f; // Adjust to speed up/slow down mouse
const int DEADZONE = 2;         // Minimum movement threshold

// ── DISPLAY DRAWING VARIABLES ──
bool lastDisconnected = true;
bool lastLeftWink = false;
bool lastRightWink = false;
int lastLookX = 0;
int lastLookY = 0;
unsigned long lastDisplayUpdate = 0;

uint16_t fixColor(uint8_t r, uint8_t g, uint8_t b) {
  return gfx->color565(r, g, b);
}

// ── DRAW TABBIE CUTE INTERACTIVE FACE ──
void drawFace(int lookX, int lookY, bool leftWink, bool rightWink, bool disconnected) {
  gfx->fillScreen(C_BG);

  // Status indicator text at the top
  gfx->setTextSize(2);
  gfx->setCursor(10, 10);
  if (disconnected) {
    gfx->setTextColor(fixColor(200, 50, 50));
    gfx->print("BLE: Desconectado");
  } else {
    gfx->setTextColor(fixColor(50, 200, 50));
    gfx->print("BLE: Conectado");
  }

  // Draw cute face
  if (disconnected) {
    // Sleeping/Offline face (closed flat grey eyes)
    gfx->fillRect(50, 115, 45, 6, fixColor(120, 120, 120));
    gfx->fillRect(145, 115, 45, 6, fixColor(120, 120, 120));
    
    // Sleeping/Neutral mouth
    gfx->fillRect(110, 155, 20, 4, fixColor(120, 120, 120));
    return;
  }

  // Active / Connected face parameters
  int eyeRadius = 30;
  int pupilRadius = 14;
  int lx = 70;  // Left Eye Center
  int rx = 170; // Right Eye Center
  int y = 120;  // Eye Vertical Center

  // Limit pupil offset to keep it inside the white sclera
  int px_offset = constrain(lookX, -12, 12);
  int py_offset = constrain(lookY, -12, 12);

  // 1. LEFT EYE
  if (leftWink) {
    // Wink (horizontal line)
    gfx->fillRect(lx - 25, y - 3, 50, 6, C_PINK);
  } else {
    // Sclera (White background)
    gfx->fillCircle(lx, y, eyeRadius, C_FG);
    // Pupil (Cyan)
    gfx->fillCircle(lx + px_offset, y + py_offset, pupilRadius, C_CYAN);
    // Eye shine (White dot)
    gfx->fillCircle(lx + px_offset + 4, y + py_offset - 4, 4, C_FG);
  }

  // 2. RIGHT EYE
  if (rightWink) {
    // Wink (horizontal line)
    gfx->fillRect(rx - 25, y - 3, 50, 6, C_PINK);
  } else {
    // Sclera (White background)
    gfx->fillCircle(rx, y, eyeRadius, C_FG);
    // Pupil (Cyan)
    gfx->fillCircle(rx + px_offset, y + py_offset, pupilRadius, C_CYAN);
    // Eye shine (White dot)
    gfx->fillCircle(rx + px_offset + 4, y + py_offset - 4, 4, C_FG);
  }

  // 3. MOUTH (Smiling triangle)
  gfx->fillTriangle(110, 155, 130, 155, 120, 168, fixColor(255, 100, 100));
}

void setup() {
  Serial.begin(230400);
  delay(500);

  // Initialize display pins
  pinMode(TFT_BL, OUTPUT);
  digitalWrite(TFT_BL, HIGH); // Turn on display backlight

  // Initialize display
  if (!gfx->begin(40000000)) {
    Serial.println("[ERR] GFX Display init failed!");
  }
  gfx->fillScreen(C_BG);
  drawFace(0, 0, false, false, true); // Draw sleeping face on boot

  // Initialize jumper buttons
  pinMode(LEFT_JUMPER_PIN, INPUT_PULLUP);
  pinMode(RIGHT_JUMPER_PIN, INPUT_PULLUP);
  pinMode(BOOT_BUTTON_PIN, INPUT_PULLUP);

  // Initialize QMI8658 IMU
  Serial.println("Initializing QMI8658...");
  // Try address 0x6B (HIGH), fallback to 0x6A (LOW)
  if (!imu.begin(SDA_PIN, SCL_PIN, QMI8658_ADDRESS_HIGH)) {
    Serial.println("QMI8658 High Addr failed, trying Low Addr...");
    if (!imu.begin(SDA_PIN, SCL_PIN, QMI8658_ADDRESS_LOW)) {
      Serial.println("QMI8658 connection failed!");
      gfx->setCursor(10, 50);
      gfx->setTextColor(C_PINK);
      gfx->setTextSize(2);
      gfx->print("Error: QMI8658");
    } else {
      Serial.println("QMI8658 initialized at 0x6A.");
    }
  } else {
    Serial.println("QMI8658 initialized at 0x6B.");
  }

  // Start BLE Mouse
  bleMouse.begin();
  Serial.println("BLE AirMouse ready to connect!");
}

void loop() {
  bool isConnected = bleMouse.isConnected();
  bool leftPressed = (digitalRead(LEFT_JUMPER_PIN) == LOW) || (digitalRead(BOOT_BUTTON_PIN) == LOW);
  bool rightPressed = (digitalRead(RIGHT_JUMPER_PIN) == LOW);

  int avgDx = 0;
  int avgDy = 0;

  float ax = 0, ay = 0, az = 0;
  float gx = 0, gy = 0, gz = 0;
  float temp = 0;
  bool imuSuccess = false;

  // Read IMU data regardless of connection status for debug logging
  if (imu.readAccel(ax, ay, az) && imu.readGyro(gx, gy, gz)) {
    imu.readTemp(temp);
    imuSuccess = true;

    // Convert gyroscope readings to mouse deltas
    // gy controls horizontal movement (X)
    // gx controls vertical movement (Y)
    float dx = gy / 6.1f;
    float dy = -gx / 6.1f;

    // Apply sensitivity multiplier
    int moveX = (int)(dx * SENSITIVITY);
    int moveY = (int)(dy * SENSITIVITY);

    // Apply Deadzone filter to reduce jitter
    if (abs(moveX) < DEADZONE) moveX = 0;
    if (abs(moveY) < DEADZONE) moveY = 0;

    // Smoothing filter
    static int sDx = 0, sDy = 0;
    sDx = (sDx * 3 + moveX) / 4;
    sDy = (sDy * 3 + moveY) / 4;

    avgDx = sDx;
    avgDy = sDy;

    // Send mouse movements only if BLE is connected
    if (isConnected && (avgDx != 0 || avgDy != 0)) {
      bleMouse.move(avgDx, avgDy);
    }
  }

  // Process mouse clicks
  if (isConnected) {
    if (leftPressed) {
      bleMouse.press(MOUSE_LEFT);
    } else {
      bleMouse.release(MOUSE_LEFT);
    }

    if (rightPressed) {
      bleMouse.press(MOUSE_RIGHT);
    } else {
      bleMouse.release(MOUSE_RIGHT);
    }
  }

  // Debug Logging via Serial Monitor (once per second)
  static unsigned long lastDebugPrint = 0;
  unsigned long now = millis();
  if (now - lastDebugPrint >= 1000) {
    lastDebugPrint = now;
    Serial.printf("[DEBUG] BLE:%s | IMU:%s | Accel[%.2f,%.2f,%.2f] | Gyro[%.2f,%.2f,%.2f] | Mouse Move:[%d,%d] | Clicks L:%d R:%d\n",
                  isConnected ? "CONECTADO" : "DESCONECTADO",
                  imuSuccess ? "OK" : "ERROR",
                  ax, ay, az, gx, gy, gz,
                  avgDx, avgDy,
                  leftPressed, rightPressed);
  }

  // Update Tabbie face display dynamically without blocking loop timing
  int lookX = constrain(avgDx * 2, -15, 15);
  int lookY = constrain(avgDy * 2, -15, 15);
  bool disconnected = !isConnected;

  // Redraw face if states have changed or 1 second heartbeat has passed
  if (disconnected != lastDisconnected || 
      leftPressed != lastLeftWink || 
      rightPressed != lastRightWink || 
      abs(lookX - lastLookX) > 2 || 
      abs(lookY - lastLookY) > 2 || 
      (now - lastDisplayUpdate > 1000)) {
      
    drawFace(lookX, lookY, leftPressed, rightPressed, disconnected);
    
    lastDisconnected = disconnected;
    lastLeftWink = leftPressed;
    lastRightWink = rightPressed;
    lastLookX = lookX;
    lastLookY = lookY;
    lastDisplayUpdate = now;
  }

  // Small delay to maintain 100Hz loop rate (10ms)
  delay(10);
}