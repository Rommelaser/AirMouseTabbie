# Diagrama de Conexiones - ESP32-S3 con MPU6050 y Pines Touch

Este diagrama detalla cómo conectar el sensor MPU6050 y los electrodos táctiles al ESP32-S3 (S3N16R8) para la versión AirMouse sin pantalla.

## 1. Conexión del MPU6050 (I2C)

Conecta los pines del giroscopio MPU6050 a la placa ESP32-S3 DevKitC-1 de la siguiente manera:

| MPU6050 Pin | ESP32-S3 Pin | Función |
|-------------|--------------|---------|
| **VCC**     | **3.3V** / 3V3| Alimentación (3.3V) |
| **GND**     | **GND**      | Tierra común |
| **SDA**     | **GPIO 8**   | I2C Data |
| **SCL**     | **GPIO 9**   | I2C Clock |
| **AD0**     | **GND**      | Dirección I2C fija en `0x68` |

---

## 2. Electrodos de Clic Táctiles (Capacitivos)

La ESP32-S3 cuenta con hardware dedicado para sensado capacitivo. Conecta cables simples o pequeñas superficies metálicas (como papel de aluminio, cinta de cobre o monedas) a los siguientes pines:

| Pin Táctil | ESP32-S3 Pin | Acción de Mouse |
|------------|--------------|-----------------|
| **Touch 1**| **GPIO 1**   | Clic Izquierdo (Left Click) |
| **Touch 2**| **GPIO 2**   | Clic Derecho (Right Click) |

*Nota: No se necesitan resistencias externas para los pines touch. La ESP32-S3 calibra internamente la capacitancia al arrancar.*

---

## 3. Botón de Recuperación / Arranque (Boot)

El botón físico **BOOT** integrado en la placa ESP32-S3 (mapeado en el **GPIO 0**) actúa como un clic izquierdo de respaldo:

| Pin Físico | Mapeo | Acción |
|------------|-------|--------|
| **BOOT Button** | **GPIO 0** | Clic Izquierdo de respaldo |
