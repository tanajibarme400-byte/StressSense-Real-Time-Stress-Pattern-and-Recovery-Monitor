
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include <math.h>

/*
  StressSense - Week 2 Firmware
  Board: ESP32 DevKit C V4
  Simulation: Wokwi

  IMPORTANT:
  Potentiometers simulate BPM, HRV and GSR values.
  These are demonstration inputs, not real physiological measurements.
  The score is illustrative and is not a medical assessment.

  Wiring:
  BPM pot SIG -> GPIO 34
  HRV pot SIG -> GPIO 35
  GSR pot SIG -> GPIO 33
  RGB LED R/G/B -> GPIO 25/26/27 (common cathode)
  Buzzer + -> GPIO 32  (move buzzer from GPIO 18 to GPIO 32)
  TFT CS/DC/RST -> GPIO 5/2/4
  TFT MOSI/MISO/SCK -> GPIO 23/19/18
*/

// ---------------- PIN CONFIGURATION ----------------
#define TFT_CS    5
#define TFT_DC    2
#define TFT_RST   4
#define TFT_MOSI 23
#define TFT_MISO 19
#define TFT_SCK  18

#define BPM_PIN 34
#define HRV_PIN 35
#define GSR_PIN 33

#define RED_PIN   25
#define GREEN_PIN 26
#define BLUE_PIN  27

#define BUZZER_PIN 32

Adafruit_ILI9341 tft(TFT_CS, TFT_DC, TFT_RST);

// ---------------- TIMING ----------------
const unsigned long SENSOR_INTERVAL = 500;
const unsigned long WAVE_INTERVAL = 10;
const unsigned long BEEP_INTERVAL = 1500;

unsigned long lastSensorUpdate = 0;
unsigned long lastWaveUpdate = 0;
unsigned long lastBeep = 0;

// ---------------- MEASUREMENTS ----------------
int heartRate = 0;
int hrv = 0;
int gsr = 0;
int stressScore = 0;
int previousStressScore = -1;

String statusText = "STARTING";
String suggestion = "Collecting simulated data";
String recoveryText = "BASELINE";

bool highAlert = false;

// ---------------- GRAPH SETTINGS ----------------
const int GRAPH_TOP = 150;
const int GRAPH_BOTTOM = 220;
const int GRAPH_CENTER = 185;

int graphX = 0;
int previousY = GRAPH_CENTER;
unsigned long sampleNumber = 0;

// ---------------- RGB LED ----------------
// Common-cathode RGB LED: HIGH turns the selected colour on.
void setLED(bool red, bool green, bool blue) {
  digitalWrite(RED_PIN, red ? HIGH : LOW);
  digitalWrite(GREEN_PIN, green ? HIGH : LOW);
  digitalWrite(BLUE_PIN, blue ? HIGH : LOW);
}

// ---------------- ADC READING ----------------
// Average multiple readings to reduce small fluctuations.
int readAverageADC(int pin) {
  long total = 0;
  const int sampleCount = 10;

  for (int i = 0; i < sampleCount; i++) {
    total += analogRead(pin);
    delay(2);
  }

  return total / sampleCount;
}

// ---------------- STRESS CALCULATION ----------------
void calculateStress() {
  int bpmRaw = readAverageADC(BPM_PIN);
  int hrvRaw = readAverageADC(HRV_PIN);
  int gsrRaw = readAverageADC(GSR_PIN);

  // Convert potentiometer positions into illustrative values.
  heartRate = map(bpmRaw, 0, 4095, 55, 130);
  hrv = map(hrvRaw, 0, 4095, 15, 100);
  gsr = map(gsrRaw, 0, 4095, 0, 100);

  // Convert each input to a 0-100 demonstration contribution.
  int bpmContribution =
      map(constrain(heartRate, 60, 120), 60, 120, 0, 100);

  // Lower simulated HRV produces a higher contribution.
  int hrvContribution =
      map(constrain(hrv, 20, 100), 100, 20, 0, 100);

  // Higher simulated GSR produces a higher contribution.
  int gsrContribution = constrain(gsr, 0, 100);

  // Demonstration weighting: BPM 40%, HRV 30%, GSR 30%.
  int newScore = (bpmContribution * 40 +
                  hrvContribution * 30 +
                  gsrContribution * 30) / 100;

  newScore = constrain(newScore, 0, 100);

  // Compare with the previous sample for a simple trend indicator.
  if (previousStressScore < 0) {
    recoveryText = "BASELINE";
  } else if (newScore <= previousStressScore - 3) {
    recoveryText = "IMPROVING";
  } else if (newScore >= previousStressScore + 3) {
    recoveryText = "INCREASING";
  } else {
    recoveryText = "STABLE";
  }

  previousStressScore = newScore;
  stressScore = newScore;

  // Classify score and select an on-screen suggestion.
  if (stressScore < 25) {
    statusText = "LOW";
    suggestion = "Maintain your routine";
    setLED(false, true, false);       // Green
    highAlert = false;
  } else if (stressScore < 50) {
    statusText = "MODERATE";
    suggestion = "Take a short break";
    setLED(true, true, false);        // Yellow
    highAlert = false;
  } else {
    statusText = "ELEVATED";
    suggestion = "Try slow breathing";
    setLED(true, false, false);       // Red
    highAlert = true;
  }
}

// ---------------- TFT DASHBOARD ----------------
void drawDashboard() {
  tft.fillRect(0, 0, 320, 145, ILI9341_BLACK);

  tft.setTextSize(2);
  tft.setTextColor(ILI9341_CYAN);
  tft.setCursor(10, 5);
  tft.print("STRESSSENSE");

  tft.drawFastHLine(5, 30, 310, ILI9341_DARKGREY);

  tft.setTextColor(ILI9341_WHITE);
  tft.setCursor(10, 39);
  tft.print("BPM:");
  tft.print(heartRate);

  tft.setCursor(165, 39);
  tft.print("HRV:");
  tft.print(hrv);

  tft.setCursor(10, 66);
  tft.print("GSR:");
  tft.print(gsr);
  tft.print("%");

  uint16_t statusColor;
  if (stressScore < 25) {
    statusColor = ILI9341_GREEN;
  } else if (stressScore < 50) {
    statusColor = ILI9341_YELLOW;
  } else {
    statusColor = ILI9341_RED;
  }

  tft.setCursor(10, 94);
  tft.setTextColor(ILI9341_WHITE);
  tft.print("SCORE:");
  tft.setTextColor(statusColor);
  tft.print(stressScore);
  tft.print("/100");

  // Score bar is limited to 100 pixels.
  tft.drawRect(205, 94, 105, 16, ILI9341_WHITE);
  int barWidth = map(stressScore, 0, 100, 0, 101);
  tft.fillRect(207, 96, barWidth, 12, statusColor);

  tft.setTextSize(1);
  tft.setCursor(10, 119);
  tft.setTextColor(statusColor);
  tft.print("STATUS: ");
  tft.print(statusText);

  tft.setCursor(165, 119);
  tft.setTextColor(ILI9341_CYAN);
  tft.print("TREND: ");
  tft.print(recoveryText);

  tft.setCursor(10, 134);
  tft.setTextColor(ILI9341_WHITE);
  tft.print(suggestion);
}

// ---------------- GRAPH GRID ----------------
void drawGraphGrid() {
  tft.fillRect(0, GRAPH_TOP, 320, 90, ILI9341_BLACK);

  for (int x = 0; x < 320; x += 20) {
    tft.drawFastVLine(x, GRAPH_TOP, GRAPH_BOTTOM - GRAPH_TOP, 0x2104);
  }

  for (int y = GRAPH_TOP; y <= GRAPH_BOTTOM; y += 15) {
    tft.drawFastHLine(0, y, 320, 0x2104);
  }

  tft.setTextSize(1);
  tft.setTextColor(ILI9341_GREEN);
  tft.setCursor(8, 230);
  tft.print("SIMULATED ECG WAVEFORM - NOT REAL ECG");

  graphX = 0;
  previousY = GRAPH_CENTER;
}

// ---------------- SIMULATED ECG SHAPE ----------------
float ecgWave(float phase) {
  float wave = 0;

  wave += 8  * exp(-pow((phase - 0.18) / 0.035, 2)); // P
  wave -= 12 * exp(-pow((phase - 0.39) / 0.018, 2)); // Q
  wave += 55 * exp(-pow((phase - 0.42) / 0.012, 2)); // R
  wave -= 20 * exp(-pow((phase - 0.45) / 0.018, 2)); // S
  wave += 18 * exp(-pow((phase - 0.68) / 0.08, 2));  // T

  return wave;
}

void updateWaveform() {
  int safeHeartRate = constrain(heartRate, 55, 130);
  int samplesPerBeat = 60000 / (safeHeartRate * 10);

  float phase = (sampleNumber % samplesPerBeat) /
                (float)samplesPerBeat;

  int y = GRAPH_CENTER -
          (int)(ecgWave(phase) * 35 / 55.0);

  y = constrain(y, GRAPH_TOP + 3, GRAPH_BOTTOM - 3);

  tft.drawLine(graphX, previousY, graphX + 1, y, ILI9341_GREEN);

  previousY = y;
  graphX++;
  sampleNumber++;

  if (graphX >= 319) {
    drawGraphGrid();
  }
}

// ---------------- BUZZER ALERT ----------------
void updateBuzzer() {
  if (highAlert) {
    unsigned long now = millis();

    if (now - lastBeep >= BEEP_INTERVAL) {
      tone(BUZZER_PIN, 2000, 150);
      lastBeep = now;
    }
  } else {
    noTone(BUZZER_PIN);
  }
}

// ---------------- SERIAL DEBUGGING ----------------
void printSerialData() {
  Serial.print("BPM: ");
  Serial.print(heartRate);

  Serial.print(" | HRV: ");
  Serial.print(hrv);

  Serial.print(" | GSR: ");
  Serial.print(gsr);

  Serial.print(" | Stress Score: ");
  Serial.print(stressScore);

  Serial.print(" | Status: ");
  Serial.print(statusText);

  Serial.print(" | Trend: ");
  Serial.println(recoveryText);
}

// ---------------- SETUP ----------------
void setup() {
  Serial.begin(115200);

  analogReadResolution(12);

  pinMode(RED_PIN, OUTPUT);
  pinMode(GREEN_PIN, OUTPUT);
  pinMode(BLUE_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);

  setLED(false, false, false);
  noTone(BUZZER_PIN);

  SPI.begin(TFT_SCK, TFT_MISO, TFT_MOSI, TFT_CS);

  tft.begin();
  tft.setRotation(1);
  tft.fillScreen(ILI9341_BLACK);

  tft.setTextColor(ILI9341_CYAN);
  tft.setTextSize(2);
  tft.setCursor(20, 90);
  tft.println("STRESSSENSE");

  tft.setTextSize(1);
  tft.setTextColor(ILI9341_WHITE);
  tft.setCursor(20, 120);
  tft.println("Starting Week 2 firmware...");

  delay(700);

  calculateStress();
  drawDashboard();
  drawGraphGrid();

  Serial.println("STRESSSENSE WEEK 2 FIRMWARE STARTED");
  printSerialData();
}

// ---------------- MAIN LOOP ----------------
void loop() {
  unsigned long now = millis();

  // Read and process simulated sensors every 500 ms.
  if (now - lastSensorUpdate >= SENSOR_INTERVAL) {
    lastSensorUpdate = now;

    calculateStress();
    drawDashboard();
    printSerialData();
  }

  // Draw the simulated ECG-style trace every 10 ms.
  if (now - lastWaveUpdate >= WAVE_INTERVAL) {
    lastWaveUpdate = now;
    updateWaveform();
  }

  // Check alert condition without blocking the main loop.
  updateBuzzer();
}