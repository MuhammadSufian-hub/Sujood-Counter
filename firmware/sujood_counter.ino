// Sujood Counter, ESP32-S2
// Two FSRs on a prayer mat detect the head touching down (sujood).
// Both sensors must trip together for a contact to count, debounced and
// sustained for SUSTAIN_MS. Every 2 contacts lights one LED, four LEDs
// equals a 4 rakat prayer, then a celebration flash and reset.
//
// Detection is polarity agnostic on baseline delta so the same firmware
// runs whether the FSR sits above or below baseline at rest.
// Baseline drifts slowly when idle to absorb temperature and creep.

#define ADC_PIN_1   A5
#define ADC_PIN_2   A2
#define LED1        5
#define LED2        6
#define LED3        9
#define LED4        10

#define NUM_SAMPLES        16
#define CALIB_SAMPLES      80
#define PRESS_DELTA_1      300
#define PRESS_DELTA_2      300
#define RELEASE_DELTA_1    150
#define RELEASE_DELTA_2    150
#define CONFIRM_PRESS_N    4
#define CONFIRM_RELEASE_N  4
#define SUSTAIN_MS         250
#define MAX_PRESS_MS       3000
#define BASELINE_DRIFT_MS  3000
#define LOOP_DELAY_MS      20
#define LOG_INTERVAL_MS    200

static int leds[] = {LED1, LED2, LED3, LED4};

static int baseline1 = 0;
static int baseline2 = 0;
static int contactCount = 0;
static int ledCount = 0;
static int pressStreak = 0;
static int releaseStreak = 0;

enum State { IDLE, PRESSING, CONFIRMED };
static State state = IDLE;
static unsigned long pressStartTime = 0;
static unsigned long lastReleaseTime = 0;

static uint32_t readMvAveraged(int pin) {
  uint64_t sum = 0;
  for (int i = 0; i < NUM_SAMPLES; i++) {
    sum += analogReadMilliVolts(pin);
    delayMicroseconds(100);
  }
  return (uint32_t)(sum / NUM_SAMPLES);
}

static void updateLEDs() {
  for (int i = 0; i < 4; i++) digitalWrite(leds[i], i < ledCount ? HIGH : LOW);
}

static void flashAllLEDs() {
  for (int f = 0; f < 3; f++) {
    for (int i = 0; i < 4; i++) digitalWrite(leds[i], HIGH);
    delay(200);
    for (int i = 0; i < 4; i++) digitalWrite(leds[i], LOW);
    delay(200);
  }
}

static void calibrateBaseline() {
  Serial.println("Calibrating, keep sensors unpressed for ~1 second");
  uint64_t s1 = 0, s2 = 0;
  for (int i = 0; i < CALIB_SAMPLES; i++) {
    s1 += readMvAveraged(ADC_PIN_1);
    s2 += readMvAveraged(ADC_PIN_2);
    delay(10);
  }
  baseline1 = s1 / CALIB_SAMPLES;
  baseline2 = s2 / CALIB_SAMPLES;
  Serial.printf("Baseline A5=%d mV  A2=%d mV\n", baseline1, baseline2);
}

void setup() {
  Serial.begin(115200);
  delay(300);

  analogReadResolution(12);
  analogSetPinAttenuation(ADC_PIN_1, ADC_11db);
  analogSetPinAttenuation(ADC_PIN_2, ADC_11db);

  for (int i = 0; i < 4; i++) {
    pinMode(leds[i], OUTPUT);
    digitalWrite(leds[i], LOW);
  }

  for (int i = 0; i < 20; i++) {
    analogReadMilliVolts(ADC_PIN_1);
    analogReadMilliVolts(ADC_PIN_2);
    delay(10);
  }

  calibrateBaseline();
  lastReleaseTime = millis();
  Serial.println("Ready, waiting for sujood");
}

void loop() {
  uint32_t mv1 = readMvAveraged(ADC_PIN_1);
  uint32_t mv2 = readMvAveraged(ADC_PIN_2);

  int d1 = (int)mv1 - baseline1;
  int d2 = (int)mv2 - baseline2;
  int ad1 = abs(d1);
  int ad2 = abs(d2);

  bool pressHit   = (ad1 >= PRESS_DELTA_1)   && (ad2 >= PRESS_DELTA_2);
  bool releaseHit = (ad1 <= RELEASE_DELTA_1) && (ad2 <= RELEASE_DELTA_2);

  if (pressHit)        { pressStreak++;   releaseStreak = 0; }
  else if (releaseHit) { releaseStreak++; pressStreak   = 0; }

  static unsigned long lastLog = 0;
  if (millis() - lastLog >= LOG_INTERVAL_MS) {
    lastLog = millis();
    Serial.printf("A5:%4u(d%+5d) A2:%4u(d%+5d) st:%d ps:%d rs:%d C:%d L:%d\n",
                  mv1, d1, mv2, d2, state, pressStreak, releaseStreak,
                  contactCount, ledCount);
  }

  switch (state) {
    case IDLE:
      if (pressStreak >= CONFIRM_PRESS_N) {
        state = PRESSING;
        pressStartTime = millis();
      } else if (releaseStreak > 0 &&
                 millis() - lastReleaseTime > BASELINE_DRIFT_MS) {
        baseline1 = (baseline1 * 31 + (int)mv1) / 32;
        baseline2 = (baseline2 * 31 + (int)mv2) / 32;
      }
      break;

    case PRESSING:
      if (releaseStreak >= CONFIRM_RELEASE_N) {
        state = IDLE;
        lastReleaseTime = millis();
      } else if (millis() - pressStartTime > MAX_PRESS_MS) {
        state = IDLE;
        lastReleaseTime = millis();
      } else if (millis() - pressStartTime >= SUSTAIN_MS && pressHit) {
        contactCount++;
        if (contactCount % 2 == 0) {
          ledCount++;
          if (ledCount >= 4) {
            updateLEDs();
            delay(300);
            flashAllLEDs();
            ledCount = 0;
            contactCount = 0;
          }
          updateLEDs();
        }
        state = CONFIRMED;
      }
      break;

    case CONFIRMED:
      if (releaseStreak >= CONFIRM_RELEASE_N) {
        state = IDLE;
        lastReleaseTime = millis();
      }
      break;
  }

  delay(LOOP_DELAY_MS);
}
