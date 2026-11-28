# Elderly Fall Detection and Emergency Alert Wearable (SafeGuard)

An ESP32 and MPU6050 prototype that detects a possible fall from an impact followed by stillness, then shows an alert on an LCD with a blinking LED. A push button cancels false alarms or triggers a manual SOS.

**Status:** Working prototype. Built as a course project.
**Team:** Raka Visva Veda, Nitin Joshua S

## Hardware

| Component | Role |
|---|---|
| ESP32 | Main controller |
| MPU6050 | 3-axis accelerometer and gyroscope |
| 16×2 I²C LCD (address 0x27) | Shows system status |
| LED | Alert indicator |
| Push button | Cancel alert / manual SOS |

## Wiring

| Connection | ESP32 pin |
|---|---|
| MPU6050 and LCD SDA | GPIO 21 |
| MPU6050 and LCD SCL | GPIO 22 |
| MPU6050 and LCD power | 3.3V / 5V as per your modules, common GND |
| LED | GPIO 32 (through a resistor) |
| Push button | GPIO 23 (internal pull-up, other leg to GND) |

The MPU6050 (address 0x68) and the LCD share the same I²C bus. If your LCD does not respond, change its address in the code from 0x27 to 0x3F.

## How it works

The system moves between four states:

1. **Normal:** the LCD shows "SafeGuard READY" and the live acceleration.
2. **Verifying:** if the acceleration magnitude reaches 2.5 g, the system suspects an impact and starts an 8-second check.
3. **Fall alert:** if the person is then nearly still (acceleration between 0.75 g and 1.25 g, rotation under 25 °/s) for 1.2 seconds, the LCD shows "FALL ALERT!" and the LED blinks. If no stillness is found within 8 seconds, it returns to normal.
4. **Manual SOS:** a long press (1.2 s or more) on the button triggers "MANUAL SOS!".

A short button press cancels any active alert. Readings and state changes are also printed to the Serial Monitor at 115200 baud.

All thresholds are starting values and are set at the top of the code.

## Setup

1. Install the Arduino IDE with ESP32 board support.
2. Install the **LiquidCrystal I2C** library from the Library Manager. The MPU6050 is read directly through `Wire`, so no MPU library is needed.
3. Wire the components as shown above.
4. Open `microproj.ino`, select your ESP32 board and port, and upload.

## Prototype

![Prototype showing the fall alert](prototype-microproj.jpg)

## Limitations

The alert is local only (LCD and LED), with no message or buzzer. The thresholds are tuned by hand and have not been tested on real elderly users. This is a student prototype, not a medical device.
