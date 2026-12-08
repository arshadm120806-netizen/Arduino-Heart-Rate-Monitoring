#include <LiquidCrystal.h>

LiquidCrystal lcd(12, 11, 5, 4, 3, 2);

const int pulsePin = A0;
const int buzzer = 8;

// ---------- Adjustable Parameters ----------
const int BEAT_THRESHOLD = 550;        // Peak threshold (adjust based on your sensor)
const int MIN_BEAT_INTERVAL = 600;     // 600ms → max 100 BPM
const int MAX_BEAT_INTERVAL = 1000;    // 1000ms → min 60 BPM

// Finger detection using signal variation
const int WINDOW_SIZE = 50;             // Number of samples to analyze
const int MIN_VARIATION = 30;            // Minimum peak-to-peak variation to confirm finger
const int MIN_SIGNAL_LEVEL = 200;        // Too dark → no finger
const int MAX_SIGNAL_LEVEL = 850;        // Too bright/saturated → no finger
const int STABLE_THRESHOLD = 5;          // Consecutive consistent readings to change state
// -------------------------------------------

int buffer[WINDOW_SIZE];
int bufferIndex = 0;
bool bufferFull = false;

bool fingerPresent = false;
int stableCounter = 0;

bool beatDetected = false;
unsigned long lastBeatTime = 0;
int BPM = 0;

void setup() {
  lcd.begin(16, 2);
  pinMode(buzzer, OUTPUT);
  Serial.begin(9600);

  lcd.print("Heart Rate Mon");
  delay(2000);
  lcd.clear();

  int initial = analogRead(pulsePin);
  for (int i = 0; i < WINDOW_SIZE; i++) buffer[i] = initial;
}

void loop() {
  int signal = analogRead(pulsePin);

  // Update circular buffer
  buffer[bufferIndex] = signal;
  bufferIndex = (bufferIndex + 1) % WINDOW_SIZE;
  if (bufferIndex == 0) bufferFull = true;

  // --- Finger Presence Detection ---
  int minVal = signal, maxVal = signal;
  long sum = 0;
  int samples = bufferFull ? WINDOW_SIZE : bufferIndex;

  for (int i = 0; i < samples; i++) {
    int val = buffer[i];
    if (val < minVal) minVal = val;
    if (val > maxVal) maxVal = val;
    sum += val;
  }
  int avg = sum / samples;
  int range = maxVal - minVal;

  bool newFingerPresent = (range > MIN_VARIATION) &&
                          (avg > MIN_SIGNAL_LEVEL) &&
                          (avg < MAX_SIGNAL_LEVEL);

  // Debounce state change
  if (newFingerPresent == fingerPresent) {
    stableCounter = 0;
  } else {
    stableCounter++;
    if (stableCounter >= STABLE_THRESHOLD) {
      fingerPresent = newFingerPresent;
      stableCounter = 0;
      if (!fingerPresent) {
        // Reset BPM when finger is removed
        BPM = 0;
        beatDetected = false;
        lastBeatTime = 0;
      }
    }
  }

  // --- Handle Display Based on Finger Presence ---
  if (!fingerPresent) {
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Finger not");
    lcd.setCursor(0, 1);
    lcd.print("detected");
    Serial.println("Finger not detected");
    delay(200);
    return;   // Skip heartbeat detection
  }

  // --- Finger Present: Heartbeat Detection ---
  unsigned long now = millis();

  if (signal > BEAT_THRESHOLD && !beatDetected) {
    if (lastBeatTime == 0 || (now - lastBeatTime) > MIN_BEAT_INTERVAL) {
      beatDetected = true;

      if (lastBeatTime != 0) {
        unsigned long interval = now - lastBeatTime;
        // Only accept intervals that yield 60-100 BPM
        if (interval >= MIN_BEAT_INTERVAL && interval <= MAX_BEAT_INTERVAL) {
          int tempBPM = 60000 / interval;
          // Smooth by averaging with previous value
          BPM = (BPM == 0) ? tempBPM : (BPM + tempBPM) / 2;
        }
      }
      lastBeatTime = now;

      // Short beep on each beat
      digitalWrite(buzzer, HIGH);
      delay(50);
      digitalWrite(buzzer, LOW);
    }
  }

  if (signal < BEAT_THRESHOLD) {
    beatDetected = false;
  }

  // --- Update LCD (only BPM, no raw value) ---
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Heart Rate:");

  lcd.setCursor(0, 1);
  if (BPM > 0) {
    lcd.print(BPM);
    lcd.print(" BPM");
  } else {
    lcd.print("Measuring...");
  }

  // Serial output
  Serial.print("Heart Rate: ");
  if (BPM > 0) {
    Serial.print(BPM);
    Serial.println(" BPM");
  } else {
    Serial.println("Measuring...");
  }

  delay(200);
}
