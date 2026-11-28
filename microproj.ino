
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <math.h>

// Change 0x27 to 0x3F if your LCD uses that address
LiquidCrystal_I2C lcd(0x27, 16, 2);

// Pins
#define SDA_PIN 21
#define SCL_PIN 22
#define MPU_ADDR 0x68
#define LED_PIN 32
#define BUTTON_PIN 23

// Fall-detection thresholds (starting values; tune after testing)
const float IMPACT_THRESHOLD_G = 2.5;
const float STILL_MIN_G = 0.75;
const float STILL_MAX_G = 1.25;
const float STILL_GYRO_DPS = 25.0;

const unsigned long VERIFY_TIMEOUT = 8000;
const unsigned long STILL_TIME = 1200;
const unsigned long DEBOUNCE_MS = 40;
const unsigned long LONG_PRESS_MS = 1200;

enum SystemState {
  NORMAL,
  VERIFYING,
  FALL_ALERT,
  SOS_ALERT
};

SystemState state = NORMAL;

float ax, ay, az, gx, gy, gz;
float accMagnitude, gyroMagnitude;

unsigned long impactTime = 0;
unsigned long stillStart = 0;
unsigned long lastDisplay = 0;
unsigned long lastSerial = 0;

bool buttonLastReading = HIGH;
bool buttonStableState = HIGH;
bool buttonPressed = false;

unsigned long buttonPressTime = 0;
unsigned long debounceTime = 0;

// Write a register to the MPU6050
bool mpuWrite(byte reg, byte value) {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}

// Read accelerometer and gyroscope values
bool readMPU() {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x3B);

  if (Wire.endTransmission(false) != 0) {
    return false;
  }

  if (Wire.requestFrom(MPU_ADDR, (uint8_t)14) != 14) {
    return false;
  }

  int16_t rawAX = (Wire.read() << 8) | Wire.read();
  int16_t rawAY = (Wire.read() << 8) | Wire.read();
  int16_t rawAZ = (Wire.read() << 8) | Wire.read();

  Wire.read();
  Wire.read(); // Skip temperature

  int16_t rawGX = (Wire.read() << 8) | Wire.read();
  int16_t rawGY = (Wire.read() << 8) | Wire.read();
  int16_t rawGZ = (Wire.read() << 8) | Wire.read();

  ax = rawAX / 16384.0;
  ay = rawAY / 16384.0;
  az = rawAZ / 16384.0;

  gx = rawGX / 131.0;
  gy = rawGY / 131.0;
  gz = rawGZ / 131.0;

  accMagnitude = sqrt(ax * ax + ay * ay + az * az);
  gyroMagnitude = sqrt(gx * gx + gy * gy + gz * gz);

  return true;
}

// Print exactly 16 characters or fewer per LCD row
void showLines(const char *line1, const char *line2) {
  lcd.setCursor(0, 0);
  lcd.print("                ");
  lcd.setCursor(0, 0);
  lcd.print(line1);

  lcd.setCursor(0, 1);
  lcd.print("                ");
  lcd.setCursor(0, 1);
  lcd.print(line2);
}

void setState(SystemState newState) {
  state = newState;

  switch (state) {
    case NORMAL:
      digitalWrite(LED_PIN, LOW);
      showLines("SafeGuard READY", "Monitoring...");
      break;

    case VERIFYING:
      digitalWrite(LED_PIN, HIGH);
      showLines("Possible fall!", "Checking motion");
      break;

    case FALL_ALERT:
      digitalWrite(LED_PIN, HIGH);
      showLines("FALL ALERT!", "Press to cancel");
      break;

    case SOS_ALERT:
      digitalWrite(LED_PIN, HIGH);
      showLines("MANUAL SOS!", "Help requested");
      break;
  }
}

void handleButton() {
  bool reading = digitalRead(BUTTON_PIN);

  if (reading != buttonLastReading) {
    debounceTime = millis();
  }

  if (millis() - debounceTime >= DEBOUNCE_MS) {
    if (reading != buttonStableState) {
      buttonStableState = reading;

      if (buttonStableState == LOW) {
        buttonPressed = true;
        buttonPressTime = millis();
      } else if (buttonPressed) {
        unsigned long held = millis() - buttonPressTime;
        buttonPressed = false;

        if (held >= LONG_PRESS_MS) {
          setState(SOS_ALERT);
          Serial.println("MANUAL SOS TRIGGERED");
        } else if (state == VERIFYING ||
                   state == FALL_ALERT ||
                   state == SOS_ALERT) {
          setState(NORMAL);
          Serial.println("Alert cancelled");
        }
      }
    }
  }

  buttonLastReading = reading;
}

void setup() {
  Serial.begin(115200);

  pinMode(LED_PIN, OUTPUT);
  pinMode(BUTTON_PIN, INPUT_PULLUP);

  Wire.begin(SDA_PIN, SCL_PIN);
  Wire.setClock(100000);

  lcd.init();
  lcd.backlight();

  showLines("SafeGuard", "Starting...");

  // Wake up MPU6050
  if (!mpuWrite(0x6B, 0x00)) {
    showLines("MPU6050 ERROR", "Check wiring");
    Serial.println("MPU6050 not found!");
    while (true) {
      digitalWrite(LED_PIN, !digitalRead(LED_PIN));
      delay(250);
    }
  }

  // Accelerometer: +/- 2g; Gyroscope: +/- 250 degrees/sec
  mpuWrite(0x1C, 0x00);
  mpuWrite(0x1B, 0x00);

  delay(1000);

  setState(NORMAL);

  Serial.println("SafeGuard started");
  Serial.println("Short press: cancel alert");
  Serial.println("Long press: manual SOS");
}

void loop() {
  handleButton();

  if (!readMPU()) {
    digitalWrite(LED_PIN, HIGH);
    showLines("MPU READ ERROR", "Check sensor");
    delay(100);
    return;
  }

  unsigned long now = millis();

  // Detect a sudden acceleration spike
  if (state == NORMAL &&
      accMagnitude >= IMPACT_THRESHOLD_G) {
    impactTime = now;
    stillStart = 0;
    setState(VERIFYING);
    Serial.println("Impact detected");
  }

  // Check for low movement after the impact
  else if (state == VERIFYING) {
    bool nearGravity =
      accMagnitude >= STILL_MIN_G &&
      accMagnitude <= STILL_MAX_G;

    bool lowRotation = gyroMagnitude <= STILL_GYRO_DPS;

    if (nearGravity && lowRotation) {
      if (stillStart == 0) {
        stillStart = now;
      }

      if (now - stillStart >= STILL_TIME) {
        setState(FALL_ALERT);
        Serial.println("Suspected fall alert");
      }
    } else {
      stillStart = 0;
    }

    if (now - impactTime >= VERIFY_TIMEOUT) {
      setState(NORMAL);
      Serial.println("Verification timed out");
    }
  }

  // Blink LED for an active alert
  if (state == FALL_ALERT || state == SOS_ALERT) {
    digitalWrite(LED_PIN, (now / 250) % 2);
  }

  // Send readings to Serial Monitor
  if (now - lastSerial >= 250) {
    lastSerial = now;

    Serial.print("Accel: ");
    Serial.print(accMagnitude, 2);
    Serial.print(" g | Gyro: ");
    Serial.print(gyroMagnitude, 1);
    Serial.print(" dps | State: ");
    Serial.println((int)state);
  }

  // Refresh LCD without blocking sensor readings
  if (now - lastDisplay >= 500) {
    lastDisplay = now;

    if (state == NORMAL) {
      char row2[17];
      snprintf(row2, sizeof(row2),
               "Motion:%4.1fg", accMagnitude);
      showLines("SafeGuard READY", row2);
    } else if (state == VERIFYING) {
      int remaining = 8 -
        (int)((now - impactTime) / 1000);

      if (remaining < 0) remaining = 0;

      char row2[17];
      snprintf(row2, sizeof(row2),
               "Check... %ds", remaining);

      showLines("Possible fall!", row2);
    } else if (state == FALL_ALERT) {
      showLines("FALL ALERT!", "Press to cancel");
    } else if (state == SOS_ALERT) {
      showLines("MANUAL SOS!", "Help requested");
    }
  }

  delay(10);
}
