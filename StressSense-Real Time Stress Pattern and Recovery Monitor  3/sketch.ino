


#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include <math.h>

// ========== PIN CONFIGURATION ==========

// TFT ILI9341
#define TFT_CS   5
#define TFT_DC   2
#define TFT_RST  4
#define TFT_MOSI 23
#define TFT_MISO 19
#define TFT_SCK  18

// Potentiometers
#define BPM_PIN 34
#define HRV_PIN 35

// RGB LED (common cathode)
#define RED_PIN   25
#define GREEN_PIN 26
#define BLUE_PIN  27

// Buzzer
#define BUZZER 32

Adafruit_ILI9341 tft(TFT_CS, TFT_DC, TFT_RST);

// ========== VARIABLES ==========

int heartRate = 0;
int hrv = 0;
int stressScore = 0;

String statusText;
String suggestion;

unsigned long lastSensorUpdate = 0;
unsigned long lastWaveUpdate = 0;
unsigned long lastBeep = 0;

int graphX = 0;
int previousY = 175;
unsigned long sampleNumber = 0;

const int GRAPH_TOP = 130;
const int GRAPH_BOTTOM = 220;
const int GRAPH_CENTER = 175;

// ========== RGB LED ==========

void setLED(bool r, bool g, bool b) {
  digitalWrite(RED_PIN, r);
  digitalWrite(GREEN_PIN, g);
  digitalWrite(BLUE_PIN, b);
}

// ========== STRESS CALCULATION ==========

void calculateStress() {

  int bpmRaw = analogRead(BPM_PIN);
  int hrvRaw = analogRead(HRV_PIN);

  heartRate = map(bpmRaw, 0, 4095, 55, 130);
  hrv = map(hrvRaw, 0, 4095, 15, 100);

  int heartScore = constrain(heartRate - 70, 0, 40);
  int hrvScore = constrain(((60 - hrv) * 4) / 5, 0, 40);

  stressScore = constrain(heartScore + hrvScore, 0, 100);

  if (stressScore < 25) {
    statusText = "LOW";
    suggestion = "Maintain your routine";
    setLED(LOW, HIGH, LOW);
  }
  else if (stressScore < 50) {
    statusText = "MODERATE";
    suggestion = "Take a short break";
    setLED(HIGH, HIGH, LOW);
  }
  else {
    statusText = "ELEVATED";
    suggestion = "Try slow breathing";
    setLED(HIGH, LOW, LOW);
  }
}

// ========== DASHBOARD ==========

void drawDashboard() {

  tft.fillRect(0, 0, 320, 125, ILI9341_BLACK);

  tft.setTextSize(2);
  tft.setTextColor(ILI9341_CYAN);
  tft.setCursor(10, 5);
  tft.print("STRESS MONITOR");

  tft.drawFastHLine(5, 30, 310, ILI9341_DARKGREY);

  tft.setTextColor(ILI9341_WHITE);

  tft.setCursor(10, 42);
  tft.print("BPM: ");
  tft.print(heartRate);

  tft.setCursor(170, 42);
  tft.print("HRV: ");
  tft.print(hrv);

  tft.setCursor(10, 72);
  tft.print("SCORE: ");
  tft.print(stressScore);

  tft.setCursor(10, 100);
  tft.print("STATUS: ");

  uint16_t statusColor;

  if (stressScore < 25)
    statusColor = ILI9341_GREEN;
  else if (stressScore < 50)
    statusColor = ILI9341_YELLOW;
  else
    statusColor = ILI9341_RED;

  tft.setTextColor(statusColor);
  tft.print(statusText);

  // Stress level bar
  tft.drawRect(205, 72, 105, 16, ILI9341_WHITE);
  tft.fillRect(207, 74, stressScore, 12, statusColor);

  tft.setTextSize(1);
  tft.setTextColor(ILI9341_WHITE);
  tft.setCursor(10, 120);
  tft.print(suggestion);
}

// ========== GRAPH GRID ==========

void drawGraphGrid() {

  tft.fillRect(0, GRAPH_TOP, 320, 110, ILI9341_BLACK);

  for (int x = 0; x < 320; x += 20) {
    tft.drawFastVLine(x, GRAPH_TOP, 90, 0x2104);
  }

  for (int y = GRAPH_TOP; y <= GRAPH_BOTTOM; y += 15) {
    tft.drawFastHLine(0, y, 320, 0x2104);
  }

  tft.setTextSize(1);
  tft.setTextColor(ILI9341_GREEN);
  tft.setCursor(8, 230);
  tft.print("SIMULATED ECG WAVEFORM");

  graphX = 0;
  previousY = GRAPH_CENTER;
}

// ========== ECG WAVEFORM ==========

float ecgWave(float phase) {

  float wave = 0;

  // P wave
  wave += 8 * exp(-pow((phase - 0.18) / 0.035, 2));

  // Q wave
  wave -= 12 * exp(-pow((phase - 0.39) / 0.018, 2));

  // R wave
  wave += 55 * exp(-pow((phase - 0.42) / 0.012, 2));

  // S wave
  wave -= 20 * exp(-pow((phase - 0.45) / 0.018, 2));

  // T wave
  wave += 18 * exp(-pow((phase - 0.68) / 0.08, 2));

  return wave;
}

void updateWaveform() {

  int samplesPerBeat = 60000 / (heartRate * 10);

  float phase =
    (sampleNumber % samplesPerBeat) /
    (float)samplesPerBeat;

  int amplitude = 35;

  int y = GRAPH_CENTER -
          (int)(ecgWave(phase) * amplitude / 55.0);

  y = constrain(y, GRAPH_TOP + 3, GRAPH_BOTTOM - 3);

  tft.drawLine(
    graphX,
    previousY,
    graphX + 1,
    y,
    ILI9341_GREEN
  );

  previousY = y;
  graphX++;
  sampleNumber++;

  if (graphX >= 319) {
    drawGraphGrid();
  }
}

// ========== BUZZER ==========

void updateBuzzer() {

  if (stressScore >= 50 &&
      millis() - lastBeep >= 1500) {

    tone(BUZZER, 2000, 150);
    lastBeep = millis();
  }
}

// ========== SETUP ==========

void setup() {

  Serial.begin(115200);

  analogReadResolution(12);

  pinMode(RED_PIN, OUTPUT);
  pinMode(GREEN_PIN, OUTPUT);
  pinMode(BLUE_PIN, OUTPUT);
  pinMode(BUZZER, OUTPUT);

  setLED(LOW, LOW, LOW);

  SPI.begin(TFT_SCK, TFT_MISO, TFT_MOSI, TFT_CS);

  tft.begin();
  tft.setRotation(1);
  tft.fillScreen(ILI9341_BLACK);

  calculateStress();
  drawDashboard();
  drawGraphGrid();

  Serial.println("STRESS MONITOR STARTED");
}

// ========== MAIN LOOP ==========

void loop() {

  // Update readings every 500 ms
  if (millis() - lastSensorUpdate >= 500) {

    lastSensorUpdate = millis();

    calculateStress();
    drawDashboard();

    Serial.print("BPM:");
    Serial.print(heartRate);

    Serial.print(",HRV:");
    Serial.print(hrv);

    Serial.print(",STRESS:");
    Serial.println(stressScore);
  }

  // Draw waveform every 10 ms
  if (millis() - lastWaveUpdate >= 10) {

    lastWaveUpdate = millis();

    updateWaveform();
  }

  updateBuzzer();
}

