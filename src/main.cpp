#define USE_NIMBLE
#include <Arduino.h>
#include <Wire.h>
#include <MPU6050.h>
#include <BleMouse.h>

// ── MPU6050 CONFIG ──
#define SDA_PIN 8
#define SCL_PIN 9
MPU6050 mpu(0x68); // AD0 tied to GND makes address 0x68

// ── BLE MOUSE ──
BleMouse bleMouse("AirMouse S3", "ESP32-S3", 100);

// ── INPUT PINS (Touch Pins & Boot Button) ──
#define LEFT_TOUCH_PIN  1  // GPIO 1 -> Touch 1 (Left Click)
#define RIGHT_TOUCH_PIN 2  // GPIO 2 -> Touch 2 (Right Click)
#define BOOT_BUTTON_PIN  0  // Physical BOOT button on ESP32-S3 is GPIO 0

// ── MOUSE TUNING ──
const float SENSITIVITY = 1.8f; // Adjust to speed up/slow down mouse
const int DEADZONE = 2;         // Minimum movement threshold

// ── TOUCH CALIBRATION VARIABLES ──
uint32_t baselineLeft = 0;
uint32_t baselineRight = 0;
uint32_t thresholdLeft = 0;
uint32_t thresholdRight = 0;

void setup() {
  Serial.begin(230400);
  delay(1000); // Give time for USB Serial to initialize
  
  Serial.println("--- AirMouse ESP32-S3 + MPU6050 Booting ---");

  // Initialize Touch Pins Calibration
  Serial.println("Calibrating touch pads...");
  uint32_t sumLeft = 0;
  uint32_t sumRight = 0;
  const int CALIBRATION_SAMPLES = 30;
  
  for (int i = 0; i < CALIBRATION_SAMPLES; i++) {
    sumLeft += touchRead(LEFT_TOUCH_PIN);
    sumRight += touchRead(RIGHT_TOUCH_PIN);
    delay(15);
  }
  
  baselineLeft = sumLeft / CALIBRATION_SAMPLES;
  baselineRight = sumRight / CALIBRATION_SAMPLES;
  
  // On ESP32-S3, touch values INCREASE when touched.
  // We set the threshold at 1.25x the baseline or baseline + 8000 (minimum delta)
  thresholdLeft = baselineLeft + (baselineLeft * 0.25f);
  if (thresholdLeft - baselineLeft < 5000) thresholdLeft = baselineLeft + 5000;
  
  thresholdRight = baselineRight + (baselineRight * 0.25f);
  if (thresholdRight - baselineRight < 5000) thresholdRight = baselineRight + 5000;

  Serial.printf("Touch Calibration Complete:\n");
  Serial.printf("  Left Click  (T1 - GPIO 1): Baseline=%u, Threshold=%u\n", baselineLeft, thresholdLeft);
  Serial.printf("  Right Click (T2 - GPIO 2): Baseline=%u, Threshold=%u\n", baselineRight, thresholdRight);

  // Initialize BOOT button as backup
  pinMode(BOOT_BUTTON_PIN, INPUT_PULLUP);

  // Initialize I2C for MPU6050
  Serial.println("Initializing I2C bus...");
  Wire.begin(SDA_PIN, SCL_PIN, 400000); // 400kHz fast I2C

  // Initialize MPU6050
  Serial.println("Initializing MPU6050...");
  mpu.initialize();
  
  if (mpu.testConnection()) {
    Serial.println("MPU6050 connection successful!");
  } else {
    Serial.println("MPU6050 connection failed! Check connections.");
  }

  // Start BLE Mouse
  bleMouse.begin();
  Serial.println("BLE Mouse ready. Search for 'AirMouse S3' to pair.");
}

void loop() {
  bool isConnected = bleMouse.isConnected();

  // Read capacitive touch values
  uint32_t rawTouchLeft = touchRead(LEFT_TOUCH_PIN);
  uint32_t rawTouchRight = touchRead(RIGHT_TOUCH_PIN);

  // Determine button press states
  // Touch reads increase on touch. We also check physical Boot button as backup.
  bool leftPressed = (rawTouchLeft > thresholdLeft) || (digitalRead(BOOT_BUTTON_PIN) == LOW);
  bool rightPressed = (rawTouchRight > thresholdRight);

  int avgDx = 0;
  int avgDy = 0;
  int16_t ax, ay, az;
  int16_t gx, gy, gz;
  bool mpuSuccess = false;

  // Read motion data from MPU6050
  // mpu.getMotion6 reads raw 16-bit values for Accel and Gyro
  mpu.getMotion6(&ax, &ay, &az, &gx, &gy, &gz);
  
  // Verify if IMU returns non-zero values (simple check to verify it is responsive)
  if (ax != 0 || ay != 0 || az != 0 || gx != 0 || gy != 0 || gz != 0) {
    mpuSuccess = true;

    // Convert raw gyroscope readings to mouse deltas
    // Raw MPU6050 gyro sensitivity: at ±250 deg/sec (default), scale factor is 131 LSB/deg/s.
    // In original code, it divided raw gy by 800. Let's start with a similar scaling.
    float dx = (float)gy / 800.0f;
    float dy = -(float)gx / 800.0f;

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
    Serial.printf("[DEBUG] BLE:%s | IMU:%s | RawGyro[%d,%d,%d] | Move:[%d,%d] | TouchL:%u/%u TouchR:%u/%u | Clicks L:%d R:%d\n",
                  isConnected ? "CONNECTED" : "DISCONNECTED",
                  mpuSuccess ? "OK" : "ERROR",
                  gx, gy, gz,
                  avgDx, avgDy,
                  rawTouchLeft, thresholdLeft,
                  rawTouchRight, thresholdRight,
                  leftPressed, rightPressed);
  }

  // Small delay to maintain 100Hz loop rate (10ms)
  delay(10);
}