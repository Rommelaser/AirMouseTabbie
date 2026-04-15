#include <Wire.h>
#include <I2Cdev.h>
#include <MPU6050.h>
#include <BleMouse.h>

MPU6050 mpu(0x68);  // force correct address
BleMouse bleMouse("AirMouse", "ESP32", 100);

// Button pins
#define LEFT_BUTTON_PIN  4
#define RIGHT_BUTTON_PIN 5

void setup() {
  Serial.begin(115200);

  // I2C init (ESP32 correct pins)
  Wire.begin(21, 22);

  // MPU6050 init
  mpu.initialize();
  mpu.setSleepEnabled(false);   // 🔥 wake sensor

  delay(100); // give time to stabilize

  if (mpu.testConnection()) {
    Serial.println("MPU6050 connected successfully");
  } else {
    Serial.println("MPU6050 connection failed");
  }

  // BLE Mouse init
  bleMouse.begin();

  // Buttons
  pinMode(LEFT_BUTTON_PIN, INPUT_PULLUP);
  pinMode(RIGHT_BUTTON_PIN, INPUT_PULLUP);
}

void loop() {
  if (!bleMouse.isConnected()) return;

  int16_t ax, ay, az;
  int16_t gx, gy, gz;

  // Read MPU data
  mpu.getMotion6(&ax, &ay, &az, &gx, &gy, &gz);

  // Convert gyro to movement (tuned)
  int dx = gy / 800;
  int dy = -gx / 800;

  // Deadzone
  if (abs(dx) < 3) dx = 0;
  if (abs(dy) < 3) dy = 0;

  // Smoothing
  static int avgDx = 0, avgDy = 0;
  avgDx = (avgDx * 4 + dx) / 5;
  avgDy = (avgDy * 4 + dy) / 5;

  // Move mouse
  bleMouse.move(avgDx, avgDy);

  // LEFT CLICK
  if (digitalRead(LEFT_BUTTON_PIN) == LOW) {
    bleMouse.press(MOUSE_LEFT);
  } else {
    bleMouse.release(MOUSE_LEFT);
  }

  // RIGHT CLICK
  if (digitalRead(RIGHT_BUTTON_PIN) == LOW) {
    bleMouse.press(MOUSE_RIGHT);
  } else {
    bleMouse.release(MOUSE_RIGHT);
  }

  // Debug
  Serial.print("dx: "); Serial.print(avgDx);
  Serial.print(" dy: "); Serial.print(avgDy);
  Serial.print(" L: "); Serial.print(digitalRead(LEFT_BUTTON_PIN));
  Serial.print(" R: "); Serial.println(digitalRead(RIGHT_BUTTON_PIN));

  delay(10);
}