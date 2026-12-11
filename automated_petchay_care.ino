#include <Servo.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <DHT.h>
#include <math.h>
#include <string.h>
#include <stdio.h>


// =====================================================
// PIN & HARDWARE CONFIGURATION
// =====================================================


#define DHTPIN 2
#define DHTTYPE DHT22


const int PIN_LDR_L = A0;
const int PIN_LDR_R = A1;


// Arduino Nano I2C pins
const uint8_t PIN_SDA = A4;
const uint8_t PIN_SCL = A5;


// Servo pins
const int PIN_SERVO_TRAY = 9;   // MG996R / MG995
const int PIN_SERVO_SHADE = 11; // SG90


// =====================================================
// GENERAL SETTINGS
// =====================================================


const int DIR_SIGN = 1;


// true = fast classroom testing
// false = real-time 30-minute temperature projection
const bool DEMO_FAST_MODE = true;


// =====================================================
// DETECTION & TRACKING PARAMETERS
// =====================================================


const unsigned long DETECT_CYCLE_MS = 150UL;
const unsigned long TRAY_STEP_MS = 35UL;
const unsigned long SHADE_STEP_MS = 25UL;
const int SHADE_STEP_DEG = 3;
const int TRAY_STEP_DEG = 3;


const float LOW_LIGHT_THRESHOLD = 75.0f;
const float SEEK_START_DIFF = 18.0f;
const float HOLD_STOP_DIFF = 7.0f;


// =====================================================
// TEMPERATURE PARAMETERS
// =====================================================


const int TEMP_BUF_LEN = 12;
const int SHIFT_K = 3;


const unsigned long TEMP_TS_REAL_MS = 10000;
const unsigned long TEMP_TS_DEMO_MS = 2000;


const float COMFORT_TEMP_C = 32.0f;
const float FORECAST_MINS = 30.0f;


// Original shade activation/deactivation requirement
const int CONSECUTIVE_COUNT_REQ = 5;


// Tray suspension parameters
const int TRAY_SUSPEND_COUNT = 3;
const int TRAY_RESUME_COUNT = 5;


// =====================================================
// SERVO ANGLES
// =====================================================


const int SHADE_OPEN_DEG = 140;
const int SHADE_CLOSED_DEG = 0;


const int TRAY_CENTER_DEG = 90;
const int TRAY_MIN_DEG = 30;
const int TRAY_MAX_DEG = 150;


// =====================================================
// OBJECTS
// =====================================================


DHT dht(DHTPIN, DHTTYPE);


LiquidCrystal_I2C lcd(0x27, 16, 2);


Servo trayServo;
Servo shadeServo;


// =====================================================
// TIMERS
// =====================================================


unsigned long lastDetectMs = 0;
unsigned long lastTrayStepMs = 0;
unsigned long lastShadeStepMs = 0;
unsigned long lastTempMs = 0;
unsigned long lastLcdMs = 0;


// =====================================================
// TEMPERATURE VARIABLES
// =====================================================


float tempValBuf[TEMP_BUF_LEN] = {0.0f};
unsigned long tempTimeMs[TEMP_BUF_LEN] = {0};


int tempCount = 0;


float currentTempC = 27.0f;
float tempRateCPerMin = 0.0f;
float projectedTempC = 27.0f;


// Original shade-control states
bool shadeActive = false;


int aboveComfortPredStreak = 0;
int belowComfortPredStreak = 0;


// =====================================================
// NEW: TRAY SUSPENSION STATES
// =====================================================


bool traySuspended = false;


int highTempStreak = 0;
int cooldownReadings = 0;


// =====================================================
// SERVO POSITION VARIABLES
// =====================================================


int targetTrayAngle = TRAY_CENTER_DEG;
int currentTrayAngle = TRAY_CENTER_DEG;


int targetShadeAngle = SHADE_OPEN_DEG;
int currentShadeAngle = SHADE_OPEN_DEG;


// =====================================================
// LDR VARIABLES
// =====================================================


float lastDiffLR = 0.0f;


int lastValL = 0;
int lastValR = 0;


// =====================================================
// LCD VARIABLES
// =====================================================


const char *activeStatus = "HOLD";


char prevLcdLine0[17] = "";
char prevLcdLine1[17] = "";


// =====================================================
// SERIAL MONITOR REPORTING FUNCTIONS
// =====================================================


void printTemperatureBuffer()
{
  Serial.println(F("  TEMPERATURE ARRAY (oldest -> newest):"));


  if (tempCount == 0)
  {
    Serial.println(F("    [empty]"));
    return;
  }


  for (int i = 0; i < tempCount; i++)
  {
    Serial.print(F("    ["));
    Serial.print(i);
    Serial.print(F("] Temp="));
    Serial.print(tempValBuf[i], 2);
    Serial.print(F(" C | Timestamp="));
    Serial.print(tempTimeMs[i]);
    Serial.println(F(" ms"));
  }


  Serial.print(F("  Buffer count: "));
  Serial.print(tempCount);
  Serial.print(F(" / "));
  Serial.println(TEMP_BUF_LEN);
}


void printThermalReport(float rawTempC, unsigned long readingTime)
{
  Serial.println();
  Serial.println(F("================ TEMPERATURE INPUT ================"));
  Serial.print(F("DHT22 raw temperature: "));
  Serial.print(rawTempC, 2);
  Serial.println(F(" C"));


  Serial.print(F("Reading timestamp: "));
  Serial.print(readingTime);
  Serial.println(F(" ms"));


  printTemperatureBuffer();


  Serial.println(F("---------------- TEMPERATURE PROCESSING ------------"));
  Serial.print(F("Current temperature: "));
  Serial.print(currentTempC, 2);
  Serial.println(F(" C"));


  Serial.print(F("Temperature rate: "));
  Serial.print(tempRateCPerMin, 4);
  Serial.println(F(" C/min"));


  Serial.print(F("Forecast horizon: "));
  Serial.print(FORECAST_MINS, 1);
  Serial.println(F(" minutes"));


  Serial.print(F("Projected temperature: "));
  Serial.print(projectedTempC, 2);
  Serial.println(F(" C"));


  Serial.print(F("Comfort threshold: "));
  Serial.print(COMFORT_TEMP_C, 1);
  Serial.println(F(" C"));


  Serial.print(F("Above-comfort streak: "));
  Serial.print(aboveComfortPredStreak);
  Serial.print(F(" / "));
  Serial.println(CONSECUTIVE_COUNT_REQ);


  Serial.print(F("Below-comfort streak: "));
  Serial.print(belowComfortPredStreak);
  Serial.print(F(" / "));
  Serial.println(CONSECUTIVE_COUNT_REQ);


  Serial.print(F("Shade active: "));
  Serial.println(shadeActive ? F("YES") : F("NO"));


  Serial.print(F("Tray high-temperature streak: "));
  Serial.print(highTempStreak);
  Serial.print(F(" / "));
  Serial.println(TRAY_SUSPEND_COUNT);


  Serial.print(F("Tray suspended: "));
  Serial.println(traySuspended ? F("YES") : F("NO"));


  Serial.print(F("Cooldown readings: "));
  Serial.print(cooldownReadings);
  Serial.print(F(" / "));
  Serial.println(TRAY_RESUME_COUNT);


  Serial.println(F("===================================================="));
}


void printLdrReport(int leftValue, int rightValue)
{
  float difference = (float)leftValue - (float)rightValue;


  Serial.println();
  Serial.println(F("==================== LDR INPUT ====================="));
  Serial.print(F("Left LDR (A0): "));
  Serial.println(leftValue);
  Serial.print(F("Right LDR (A1): "));
  Serial.println(rightValue);


  Serial.println(F("-------------------- LDR PROCESSING ----------------"));
  Serial.print(F("Left - Right difference: "));
  Serial.println(difference, 2);
  Serial.print(F("Absolute difference: "));
  Serial.println(fabs(difference), 2);
  Serial.print(F("Low-light threshold: "));
  Serial.println(LOW_LIGHT_THRESHOLD, 2);
  Serial.print(F("Seek-start difference: "));
  Serial.println(SEEK_START_DIFF, 2);
  Serial.print(F("Hold-stop difference: "));
  Serial.println(HOLD_STOP_DIFF, 2);
  Serial.print(F("Tracking status: "));
  Serial.println(activeStatus);


  Serial.println(F("-------------------- TARGET OUTPUT -----------------"));
  Serial.print(F("Target tray angle: "));
  Serial.print(targetTrayAngle);
  Serial.println(F(" degrees"));
  Serial.print(F("Target shade angle: "));
  Serial.print(targetShadeAngle);
  Serial.println(F(" degrees"));
  Serial.println(F("===================================================="));
}


void printOutputReport()
{
  Serial.println();
  Serial.println(F("==================== OUTPUT DATA ==================="));
  Serial.print(F("System status: "));
  Serial.println(activeStatus);


  Serial.print(F("Tray servo current angle: "));
  Serial.print(currentTrayAngle);
  Serial.println(F(" degrees"));


  Serial.print(F("Tray servo target angle: "));
  Serial.print(targetTrayAngle);
  Serial.println(F(" degrees"));


  Serial.print(F("Shade servo current angle: "));
  Serial.print(currentShadeAngle);
  Serial.println(F(" degrees"));


  Serial.print(F("Shade servo target angle: "));
  Serial.print(targetShadeAngle);
  Serial.println(F(" degrees"));


  Serial.print(F("Shade movement direction: "));
  if (currentShadeAngle > targetShadeAngle)
    Serial.println(F("CLOSING"));
  else if (currentShadeAngle < targetShadeAngle)
    Serial.println(F("OPENING"));
  else
    Serial.println(F("STOPPED"));


  Serial.print(F("Tray suspension: "));
  Serial.println(traySuspended ? F("ACTIVE") : F("INACTIVE"));


  Serial.println(F("===================================================="));
}


// =====================================================
// TEMPERATURE FORECAST FUNCTION
// =====================================================


void updateThermalForecast(float newTempC, unsigned long nowMs)
{
  // Save latest temperature
  currentTempC = newTempC;


  // Store temperature readings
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


  // Calculate temperature rate
  if (tempCount > SHIFT_K)
  {
    int latestIdx = tempCount - 1;
    int pastIdx = latestIdx - SHIFT_K;


    float dtMinutes =
      (tempTimeMs[latestIdx] - tempTimeMs[pastIdx]) / 60000.0f;


    if (DEMO_FAST_MODE)
    {
      dtMinutes *= 30.0f;
    }


    Serial.println();
    Serial.println(F("------------ TIME-SHIFT RATE CALCULATION ------------"));
    Serial.print(F("Latest array index (t): "));
    Serial.println(latestIdx);
    Serial.print(F("Past array index (t-k): "));
    Serial.println(pastIdx);
    Serial.print(F("SHIFT_K: "));
    Serial.println(SHIFT_K);
    Serial.print(F("Latest temperature (T_t): "));
    Serial.print(tempValBuf[latestIdx], 2);
    Serial.println(F(" C"));
    Serial.print(F("Past temperature (T_t-k): "));
    Serial.print(tempValBuf[pastIdx], 2);
    Serial.println(F(" C"));


    Serial.println(F("Current + previous 3 temperature readings (oldest -> newest):"));
    Serial.print(F("  "));
    for (int i = latestIdx - SHIFT_K; i <= latestIdx; i++)
    {
      Serial.print(tempValBuf[i], 2);
      if (i < latestIdx)
      {
        Serial.print(F(" -> "));
      }
    }
    Serial.println(F(" C"));


    Serial.println(F("Time-shift calculation (using oldest and newest readings):"));
    Serial.print(F("  Temperature change = "));
    Serial.print(tempValBuf[latestIdx], 2);
    Serial.print(F(" - "));
    Serial.print(tempValBuf[pastIdx], 2);
    Serial.print(F(" = "));
    Serial.print(tempValBuf[latestIdx] - tempValBuf[pastIdx], 2);
    Serial.println(F(" C"));


    Serial.println(F("TIME DIFFERENCE COMPUTATION:"));
    Serial.print(F("  Latest timestamp - past timestamp = "));
    Serial.print(tempTimeMs[latestIdx]);
    Serial.print(F(" - "));
    Serial.print(tempTimeMs[pastIdx]);
    Serial.print(F(" = "));
    Serial.print(tempTimeMs[latestIdx] - tempTimeMs[pastIdx]);
    Serial.println(F(" ms"));


    Serial.print(F("  Convert milliseconds to minutes: "));
    Serial.print(tempTimeMs[latestIdx] - tempTimeMs[pastIdx]);
    Serial.print(F(" / 60000 = "));
    Serial.print(
      (tempTimeMs[latestIdx] - tempTimeMs[pastIdx]) / 60000.0f,
      4
    );
    Serial.println(F(" minutes"));


    if (DEMO_FAST_MODE)
    {
      Serial.print(F("  Demo time scaling: "));
      Serial.print(
        (tempTimeMs[latestIdx] - tempTimeMs[pastIdx]) / 60000.0f,
        4
      );
      Serial.print(F(" * 30 = "));
      Serial.print(dtMinutes, 4);
      Serial.println(F(" minutes"));
    }
    else
    {
      Serial.print(F("  Real-time mode: dtMinutes = "));
      Serial.print(dtMinutes, 4);
      Serial.println(F(" minutes (no scaling)"));
    }


    if (dtMinutes > 0.001f)
    {
      tempRateCPerMin =
        (tempValBuf[latestIdx] - tempValBuf[pastIdx]) / dtMinutes;


      Serial.println(F("Condition: dtMinutes > 0.001 (TRUE)"));
      Serial.print(F("RATE COMPUTATION: ("));
      Serial.print(tempValBuf[latestIdx], 2);
      Serial.print(F(" - "));
      Serial.print(tempValBuf[pastIdx], 2);
      Serial.print(F(") / "));
      Serial.print(dtMinutes, 4);
      Serial.print(F(" = "));
      Serial.print(tempRateCPerMin, 4);
      Serial.println(F(" C/min"));


      Serial.print(F("Calculated temperature rate: "));
      Serial.print(tempRateCPerMin, 4);
      Serial.println(F(" C/min"));
    }
    else
    {
      tempRateCPerMin = 0.0f;
      Serial.println(F("Condition: dtMinutes > 0.001 (FALSE)"));
      Serial.println(F("Temperature rate set to 0.0000 C/min"));
    }


  }
  else
  {
    tempRateCPerMin = 0.0f;
  }


  // Calculate projected temperature
  projectedTempC =
    currentTempC + (tempRateCPerMin * FORECAST_MINS);


  // Display the projected-temperature computation in Serial Monitor.
  Serial.println(F("PROJECTED TEMPERATURE COMPUTATION:"));
  Serial.print(F("  Current temperature = "));
  Serial.print(currentTempC, 2);
  Serial.println(F(" C"));
  Serial.print(F("  Temperature rate = "));
  Serial.print(tempRateCPerMin, 4);
  Serial.println(F(" C/min"));
  Serial.print(F("  Forecast horizon = "));
  Serial.print(FORECAST_MINS, 1);
  Serial.println(F(" minutes"));
  Serial.print(F("  Projected temperature = Current temperature + (Rate * Forecast horizon)"));
  Serial.println();
  Serial.print(F("  Projected temperature = "));
  Serial.print(currentTempC, 2);
  Serial.print(F(" + ("));
  Serial.print(tempRateCPerMin, 4);
  Serial.print(F(" * "));
  Serial.print(FORECAST_MINS, 1);
  Serial.print(F(") = "));
  Serial.print(projectedTempC, 2);
  Serial.println(F(" C"));
  Serial.print(F("Projected temperature: "));
  Serial.print(projectedTempC, 2);
  Serial.println(F(" C"));
  Serial.println(F("-----------------------------------------------------"));


  // =================================================
  // ORIGINAL SHADE CONTROL LOGIC
  // =================================================


  // Five consecutive predicted readings above comfort
  // while temperature is rising
  if (projectedTempC > COMFORT_TEMP_C &&
      tempRateCPerMin > 0.0f)
  {
    aboveComfortPredStreak++;
  }
  else
  {
    aboveComfortPredStreak = 0;
  }


  // Five consecutive predicted readings below comfort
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


  // =================================================
  // NEW: TRAY SUSPENSION AND COOLDOWN LOGIC
  // =================================================


  // If the tray is already suspended, count this
  // successful DHT reading toward the five-reading cooldown.
  if (traySuspended)
  {
    cooldownReadings++;


    // Resume after five additional valid DHT readings
    if (cooldownReadings >= TRAY_RESUME_COUNT)
    {
      traySuspended = false;


      cooldownReadings = 0;
      highTempStreak = 0;


      // Keep the tray centered until the next LDR cycle
      targetTrayAngle = TRAY_CENTER_DEG;


      activeStatus = "HOLD";


      Serial.println("TRAY RESUMED: LDR tracking enabled");
    }
  }
  else
  {
    // Check for three consecutive high projected-temperature
    // readings while temperature is rising.
    if (projectedTempC > COMFORT_TEMP_C &&
        tempRateCPerMin > 0.0f)
    {
      highTempStreak++;
    }
    else
    {
      highTempStreak = 0;
    }


    // Suspend tray after three consecutive qualifying readings
    if (highTempStreak >= TRAY_SUSPEND_COUNT)
    {
      traySuspended = true;


      cooldownReadings = 0;
      highTempStreak = 0;


      // Command tray to return to its center position
      targetTrayAngle = TRAY_CENTER_DEG;


      activeStatus = "SUSP";


      Serial.println("TRAY SUSPENDED: Returning to 90 degrees");
    }
  }
  // Print all temperature inputs, calculations, and thermal states.
  printThermalReport(newTempC, nowMs);
}


// =====================================================
// LDR AND SERVO TARGET FUNCTION
// =====================================================


void computeTargetAngles(int valL, int valR)
{
  lastValL = valL;
  lastValR = valR;


  // Shade control remains independent of tray suspension
  if (shadeActive)
  {
    targetShadeAngle = SHADE_CLOSED_DEG;
  }
  else
  {
    targetShadeAngle = SHADE_OPEN_DEG;
  }


  // If tray is suspended, keep it at 90 degrees.
  // Do not execute LDR tracking.
  if (traySuspended)
  {
    targetTrayAngle = TRAY_CENTER_DEG;
    activeStatus = "SUSP";
    return;
  }


  // Original behavior when shade is active
  if (shadeActive)
  {
    activeStatus = "HOT";
    targetTrayAngle = TRAY_CENTER_DEG;
  }
  else
  {
    float diffLR = (float)valL - (float)valR;
    float absDiff = fabs(diffLR);


    lastDiffLR = diffLR;


    // 1. Both LDRs detect low light
    // Move tray toward center
    if (valL < LOW_LIGHT_THRESHOLD &&
        valR < LOW_LIGHT_THRESHOLD)
    {
      activeStatus = "C90";


      if (targetTrayAngle < TRAY_CENTER_DEG)
      {
        targetTrayAngle =
          min(TRAY_CENTER_DEG, targetTrayAngle + TRAY_STEP_DEG);
      }
      else if (targetTrayAngle > TRAY_CENTER_DEG)
      {
        targetTrayAngle =
          max(TRAY_CENTER_DEG, targetTrayAngle - TRAY_STEP_DEG);
      }
    }


    // 2. Hysteresis lock
    else if (strcmp(activeStatus, "HOLD") == 0 &&
             absDiff < SEEK_START_DIFF)
    {
      activeStatus = "HOLD";
    }


    // 3. Stop seeking when difference is small
    else if (absDiff < HOLD_STOP_DIFF)
    {
      activeStatus = "HOLD";
    }


    // 4. Move toward brighter side
    else
    {
      activeStatus = (diffLR > 0.0f) ? "SK_L" : "SK_R";


      int stepDir =
        ((diffLR > 0.0f) ? 1 : -1) * DIR_SIGN;


      targetTrayAngle = constrain(
        targetTrayAngle + (stepDir * TRAY_STEP_DEG),
        TRAY_MIN_DEG,
        TRAY_MAX_DEG
      );
    }


    targetTrayAngle = constrain(
      targetTrayAngle,
      TRAY_MIN_DEG,
      TRAY_MAX_DEG
    );
  }
}


// =====================================================
// TRAY SERVO MOVEMENT
// =====================================================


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
      currentTrayAngle = min(
        targetTrayAngle,
        currentTrayAngle + TRAY_STEP_DEG
      );
    }
    else
    {
      currentTrayAngle = max(
        targetTrayAngle,
        currentTrayAngle - TRAY_STEP_DEG
      );
    }


    trayServo.write(currentTrayAngle);
  }
}


// =====================================================
// SHADE SERVO MOVEMENT
// =====================================================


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
      currentShadeAngle = min(
        targetShadeAngle,
        currentShadeAngle + SHADE_STEP_DEG
      );
    }
    else
    {
      currentShadeAngle = max(
        targetShadeAngle,
        currentShadeAngle - SHADE_STEP_DEG
      );
    }


    shadeServo.write(currentShadeAngle);
  }
}


// LCD DISPLAY FUNCTION
// =====================================================


void refreshLcd()
{
  char line0[17];
  char line1[17];


  int tWhole = (int)currentTempC;
  int tTenths = abs((int)((currentTempC - tWhole) * 10.0f));


  int pWhole = (int)projectedTempC;
  int pTenths = abs((int)((projectedTempC - pWhole) * 10.0f));


  snprintf(
    line0,
    sizeof(line0),
    "T:%-4d.%d P:%-3d.%d",
    tWhole,
    tTenths,
    pWhole,
    pTenths
  );


  line0[16] = '\0';


  snprintf(
    line1,
    sizeof(line1),
    "%-4s T:%3d S:%3d ",
    activeStatus,
    currentTrayAngle,
    currentShadeAngle
  );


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


// =====================================================
// SETUP
// =====================================================


void setup()
{
  Serial.begin(115200);


  Serial.println();
  Serial.println(F("===================================================="));
  Serial.println(F("          PECHAY DSP TRAY - SERIAL MONITOR"));
  Serial.println(F("===================================================="));
  Serial.println(F("Baud rate: 115200"));
  Serial.println(F("Report groups: INPUT DATA | PROCESSING | OUTPUT DATA"));
  Serial.println();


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


  // Attach servos
  trayServo.attach(PIN_SERVO_TRAY);
  shadeServo.attach(PIN_SERVO_SHADE);


  trayServo.write(currentTrayAngle);
  shadeServo.write(currentShadeAngle);


  // Initial temperature reading
  float t0 = dht.readTemperature();


  if (!isnan(t0))
  {
    updateThermalForecast(t0, millis());
  }


  // Initial LDR readings
  unsigned long initNow = millis();


  int initL = analogRead(PIN_LDR_L);
  int initR = analogRead(PIN_LDR_R);


  computeTargetAngles(initL, initR);
  printLdrReport(initL, initR);


  // Initialize servo positions
  currentTrayAngle = targetTrayAngle;
  currentShadeAngle = targetShadeAngle;


  trayServo.write(currentTrayAngle);
  shadeServo.write(currentShadeAngle);


  // Initialize timers
  lastDetectMs = initNow;
  lastTrayStepMs = initNow;
  lastShadeStepMs = initNow;
  lastTempMs = initNow;


  delay(800);


  lcd.clear();
}


// =====================================================
// MAIN LOOP
// =====================================================


void loop()
{
  unsigned long now = millis();


  unsigned long tempInterval =
    DEMO_FAST_MODE ? TEMP_TS_DEMO_MS : TEMP_TS_REAL_MS;


  // ================================================
  // TEMPERATURE READING
  // ================================================


  if (now - lastTempMs >= tempInterval)
  {
    lastTempMs = now;


    float tRead = dht.readTemperature();


    // Only successful DHT readings are processed.
    // Failed readings do not count toward cooldown.
    if (!isnan(tRead))
    {
      updateThermalForecast(tRead, now);
    }
    else
    {
      Serial.println();
      Serial.println(F("================ TEMPERATURE INPUT ================"));
      Serial.println(F("DHT22 read failed: NaN"));
      Serial.println(F("Reading ignored; temperature array and counters unchanged."));
      Serial.println(F("===================================================="));
    }
  }


  // ================================================
  // LDR DETECTION
  // ================================================


  if (now - lastDetectMs >= DETECT_CYCLE_MS)
  {
    lastDetectMs = now;


    int valL = analogRead(PIN_LDR_L);
    int valR = analogRead(PIN_LDR_R);


    computeTargetAngles(valL, valR);
    printLdrReport(valL, valR);
  }


  // ================================================
  // SERVO MOVEMENT
  // ================================================


  stepTrayServo(now);
  stepShadeServo(now);


  // ================================================
  // LCD AND SERIAL MONITOR UPDATE
  // ================================================


  if (now - lastLcdMs >= 600)
  {
    lastLcdMs = now;


    refreshLcd();


    printOutputReport();
  }
}
