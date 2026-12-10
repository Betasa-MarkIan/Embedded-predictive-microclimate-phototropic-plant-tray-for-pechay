#include <Servo.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <DHT.h>
#include <math.h>
#include <string.h>
#include <stdio.h>

// Pin & Hardware Config
#define DHTPIN 2
#define DHTTYPE DHT22
const int PIN_LDR_L = A0;
const int PIN_LDR_R = A1;

// Explicit I2C LCD pins (Arduino Nano hardware I2C: A4 = SDA, A5 = SCL)
const uint8_t PIN_SDA = A4;
const uint8_t PIN_SCL = A5;

const int PIN_SERVO_TRAY = 9;   // MG996R/MG995 servo
const int PIN_SERVO_SHADE = 11; // SG90 servo

// Set to +1 or -1 so increasing angle moves toward the brighter LDR
const int DIR_SIGN = 1;

// Set to true for fast classroom testing (~1 sec = 1 min of forecast)
// Set to false for real-time 30-minute projection
const bool DEMO_FAST_MODE = true;

// Detection & Tracking Parameters ---------------------
const unsigned long DETECT_CYCLE_MS = 150UL; // Overall detection & cycle time stays 150 ms
const unsigned long TRAY_STEP_MS = 35UL;     // Smooth step interval for MG996R tray servo
const unsigned long SHADE_STEP_MS = 25UL;    // Faster smooth step interval for SG90 shade servo
const int SHADE_STEP_DEG = 3;                // Slightly brisker step while staying smooth
const float LOW_LIGHT_THRESHOLD = 75.0f;     // Both below threshold -> move toward 90 deg
const float SEEK_START_DIFF = 18.0f;         // Difference needed to start seeking from HOLD
const float HOLD_STOP_DIFF = 7.0f;           // Difference low enough to lock into HOLD
const int TRAY_STEP_DEG = 3;                 // Smooth step size for MG996R (including return to 90 deg)
const int TEMP_BUF_LEN = 12;
const int SHIFT_K = 3;
const unsigned long TEMP_TS_REAL_MS = 10000;
const unsigned long TEMP_TS_DEMO_MS = 2000; // 2 sec DHT22 interval (>= 2000 ms)
const float COMFORT_TEMP_C = 32.0f;
const float FORECAST_MINS = 30.0f;
const int CONSECUTIVE_COUNT_REQ = 5;
const int SHADE_OPEN_DEG = 30;
const int SHADE_CLOSED_DEG = 150;
const int TRAY_CENTER_DEG = 90;
const int TRAY_MIN_DEG = 30;
const int TRAY_MAX_DEG = 150;

// ---------------- Objects & State ----------------
DHT dht(DHTPIN, DHTTYPE);
LiquidCrystal_I2C lcd(0x27, 16, 2); // Change to 0x3F if your I2C module uses 0x3F
Servo trayServo;
Servo shadeServo;
unsigned long lastDetectMs = 0;
unsigned long lastTrayStepMs = 0;
unsigned long lastShadeStepMs = 0;
unsigned long lastTempMs = 0;
unsigned long lastLcdMs = 0;
float tempValBuf[TEMP_BUF_LEN] = {0.0f};
unsigned long tempTimeMs[TEMP_BUF_LEN] = {0};
int tempCount = 0;
float currentTempC = 27.0f;
float tempRateCPerMin = 0.0f;
float projectedTempC = 27.0f;
bool shadeActive = false;
int aboveComfortPredStreak = 0;
int belowComfortPredStreak = 0;
int targetTrayAngle = 90;
int currentTrayAngle = 90;
int targetShadeAngle = SHADE_OPEN_DEG;
int currentShadeAngle = SHADE_OPEN_DEG;
float lastDiffLR = 0.0f;
int lastValL = 0;
int lastValR = 0;
const char *activeStatus = "HOLD";
char prevLcdLine0[17] = "";
char prevLcdLine1[17] = "";

// ---------------- Helper Functions ----------------
void updateThermalForecast(float newTempC, unsigned long nowMs)
{
  currentTempC = newTempC;
  if (tempCount < TEMP_BUF_LEN)
  {
    tempValBuf[tempCount] = newTempC;
    tempTimeMs[tempCount] = nowMs;
    tempCount++;
  }
  else
  {
    for (int i = 0; i < TEMP_BUF_LEN - 1; i++)
    {
      tempValBuf[i] = tempValBuf[i + 1];
      tempTimeMs[i] = tempTimeMs[i + 1];
    }
    tempValBuf[TEMP_BUF_LEN - 1] = newTempC;
    tempTimeMs[TEMP_BUF_LEN - 1] = nowMs;
  }
  if (tempCount > SHIFT_K)
  {
    int latestIdx = tempCount - 1;
    int pastIdx = latestIdx - SHIFT_K;
    float dtMinutes = (tempTimeMs[latestIdx] - tempTimeMs[pastIdx]) / 60000.0f;
    if (DEMO_FAST_MODE)
    {
      dtMinutes *= 30.0f;
    }
    if (dtMinutes > 0.001f)
    {
      tempRateCPerMin = (tempValBuf[latestIdx] - tempValBuf[pastIdx]) / dtMinutes;
    }
    else
    {
      tempRateCPerMin = 0.0f;
    }
  }
  else
  {
    tempRateCPerMin = 0.0f;
  }
  projectedTempC = currentTempC + (tempRateCPerMin * FORECAST_MINS);
  // Track 5 consecutive predicted-temp readings above comfort (rising) to close shade
  if (projectedTempC > COMFORT_TEMP_C && tempRateCPerMin > 0.0f)
  {
    aboveComfortPredStreak++;
  }
  else
  {
    aboveComfortPredStreak = 0;
  }
  // Track 5 consecutive predicted-temp readings below comfort to open shade
  if (projectedTempC < COMFORT_TEMP_C)
  {
    belowComfortPredStreak++;
  }
  else
  {
    belowComfortPredStreak = 0;
  }
  if (!shadeActive)
  {
    if (aboveComfortPredStreak >= CONSECUTIVE_COUNT_REQ)
    {
      shadeActive = true;
      aboveComfortPredStreak = 0;
      belowComfortPredStreak = 0;
    }
  }
  else
  {
    if (belowComfortPredStreak >= CONSECUTIVE_COUNT_REQ)
    {
      shadeActive = false;
      aboveComfortPredStreak = 0;
      belowComfortPredStreak = 0;
    }
  }
}

void computeTargetAngles(int valL, int valR)
{
  lastValL = valL;
  lastValR = valR;
  if (shadeActive)
  {
    targetShadeAngle = SHADE_CLOSED_DEG;
    activeStatus = "HOT";
    targetTrayAngle = TRAY_CENTER_DEG;
  }
  else
  {
    targetShadeAngle = SHADE_OPEN_DEG;
    float diffLR = (float)valL - (float)valR; // Positive: Left brighter; Negative: Right brighter
    float absDiff = fabs(diffLR);
    lastDiffLR = diffLR;
    // 1. Both LDRs in low light -> move toward center 90 degrees
    if (valL < LOW_LIGHT_THRESHOLD && valR < LOW_LIGHT_THRESHOLD)
    {
      activeStatus = "C90";
      if (targetTrayAngle < TRAY_CENTER_DEG)
      {
        targetTrayAngle = min(TRAY_CENTER_DEG, targetTrayAngle + TRAY_STEP_DEG);
      }
      else if (targetTrayAngle > TRAY_CENTER_DEG)
      {
        targetTrayAngle = max(TRAY_CENTER_DEG, targetTrayAngle - TRAY_STEP_DEG);
      }
    }
    // 2. Hysteresis lock: stay in HOLD until difference exceeds SEEK_START_DIFF
    else if (strcmp(activeStatus, "HOLD") == 0 && absDiff < SEEK_START_DIFF)
    {
      activeStatus = "HOLD";
    }
    // 3. Stop seeking once difference drops below HOLD_STOP_DIFF
    else if (absDiff < HOLD_STOP_DIFF)
    {
      activeStatus = "HOLD";
    }
    // 4. Otherwise step toward brighter side within clamped limits
    else
    {
      activeStatus = (diffLR > 0.0f) ? "SK_L" : "SK_R";
      int stepDir = ((diffLR > 0.0f) ? 1 : -1) * DIR_SIGN;
      targetTrayAngle = constrain(targetTrayAngle + (stepDir * TRAY_STEP_DEG), TRAY_MIN_DEG, TRAY_MAX_DEG);
    }
    targetTrayAngle = constrain(targetTrayAngle, TRAY_MIN_DEG, TRAY_MAX_DEG);
  }
}

void stepTrayServo(unsigned long nowMs)
{
  if (currentTrayAngle == targetTrayAngle)
  {
    return;
  }
  if (nowMs - lastTrayStepMs >= TRAY_STEP_MS)
  {
    lastTrayStepMs = nowMs;
    if (currentTrayAngle < targetTrayAngle)
    {
      currentTrayAngle = min(targetTrayAngle, currentTrayAngle + TRAY_STEP_DEG);
    }
    else
    {
      currentTrayAngle = max(targetTrayAngle, currentTrayAngle - TRAY_STEP_DEG);
    }
    trayServo.write(currentTrayAngle);
  }
}

void stepShadeServo(unsigned long nowMs)
{
  if (currentShadeAngle == targetShadeAngle)
  {
    return;
  }
  if (nowMs - lastShadeStepMs >= SHADE_STEP_MS)
  {
    lastShadeStepMs = nowMs;
    if (currentShadeAngle < targetShadeAngle)
    {
      currentShadeAngle = min(targetShadeAngle, currentShadeAngle + SHADE_STEP_DEG);
    }
    else
    {
      currentShadeAngle = max(targetShadeAngle, currentShadeAngle - SHADE_STEP_DEG);
    }
    shadeServo.write(currentShadeAngle);
  }
}

void refreshLcd()
{
  char line0[17];
  char line1[17];
  int tWhole = (int)currentTempC;
  int tTenths = abs((int)((currentTempC - tWhole) * 10.0f));
  int pWhole = (int)projectedTempC;
  int pTenths = abs((int)((projectedTempC - pWhole) * 10.0f));
  snprintf(line0, sizeof(line0), "T:%-4d.%d P:%-3d.%d", tWhole, tTenths, pWhole, pTenths);
  line0[16] = '\0';
  snprintf(line1, sizeof(line1), "%-4s T:%3d S:%3d ", activeStatus, currentTrayAngle, currentShadeAngle);
  line1[16] = '\0';
  if (strcmp(line0, prevLcdLine0) != 0)
  {
    lcd.setCursor(0, 0);
    lcd.print(line0);
    strcpy(prevLcdLine0, line0);
  }
  if (strcmp(line1, prevLcdLine1) != 0)
  {
    lcd.setCursor(0, 1);
    lcd.print(line1);
    strcpy(prevLcdLine1, line1);
  }
}

void setup()
{
  Serial.begin(115200);
  dht.begin();
  pinMode(PIN_SDA, INPUT_PULLUP);
  pinMode(PIN_SCL, INPUT_PULLUP);
  Wire.begin();
  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("Pechay DSP Tray ");
  lcd.setCursor(0, 1);
  lcd.print("Starting... ");
  trayServo.attach(PIN_SERVO_TRAY);
  shadeServo.attach(PIN_SERVO_SHADE);
  trayServo.write(currentTrayAngle);
  shadeServo.write(currentShadeAngle);
  float t0 = dht.readTemperature();
  if (!isnan(t0))
  {
    updateThermalForecast(t0, millis());
  }
  unsigned long initNow = millis();
  int initL = analogRead(PIN_LDR_L);
  int initR = analogRead(PIN_LDR_R);
  computeTargetAngles(initL, initR);
  currentTrayAngle = targetTrayAngle;
  currentShadeAngle = targetShadeAngle;
  trayServo.write(currentTrayAngle);
  shadeServo.write(currentShadeAngle);
  lastDetectMs = initNow;
  lastTrayStepMs = initNow;
  lastShadeStepMs = initNow;
  delay(800);
  lcd.clear();
}

void loop()
{
  unsigned long now = millis();
  unsigned long tempInterval = DEMO_FAST_MODE ? TEMP_TS_DEMO_MS : TEMP_TS_REAL_MS;
  if (now - lastTempMs >= tempInterval)
  {
    lastTempMs = now;
    float tRead = dht.readTemperature();
    if (!isnan(tRead))
    {
      updateThermalForecast(tRead, now);
    }
  }
  // Overall detection cycle remains 150 ms
  if (now - lastDetectMs >= DETECT_CYCLE_MS)
  {
    lastDetectMs = now;
    int valL = analogRead(PIN_LDR_L);
    int valR = analogRead(PIN_LDR_R);
    computeTargetAngles(valL, valR);
  }
  // Non-blocking smooth sweeps for both servos
  stepTrayServo(now);
  stepShadeServo(now);

  if (now - lastLcdMs >= 600)
  {
    lastLcdMs = now;
    refreshLcd();
    Serial.print("L=");
    Serial.print(lastValL);
    Serial.print(" R=");
    Serial.print(lastValR);
    Serial.print(" Diff=");
    Serial.print(lastDiffLR, 1);
    Serial.print(" State=");
    Serial.print(activeStatus);
    Serial.print(" Tray=");
    Serial.print(currentTrayAngle);
    Serial.print(" Shade=");
    Serial.print(currentShadeAngle);
    Serial.print(" T=");
    Serial.print(currentTempC, 1);
    Serial.print(" P=");
    Serial.println(projectedTempC, 1);
  }
}