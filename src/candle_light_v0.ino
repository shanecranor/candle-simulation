#include "Arduino.h"
const uint8_t NUM_LED_PINS = 4;
uint8_t led_pins[NUM_LED_PINS] = {3, 5, 6, 9};
void setup()
{
  // put your setup code here, to run once:
  for (uint8_t i = 0; i < NUM_LED_PINS; i++)
  {
    pinMode(led_pins[i], OUTPUT);
  }
  // Serial.begin(9600);
  initCandles();
}

// Configuration settings
static constexpr uint8_t BASE_BRIGHTNESS = 100;  // (0..255)
static constexpr uint8_t AMP_BRIGHTNESS = 55;    // amplitude of flicker
static constexpr uint8_t SMOOTH_SHIFT = 3;       // 2=lively, 3=calm, 4=very calm, affects sharpness of change
static constexpr uint16_t FRAME_MS = 15;         // full update frequency (ms)
static constexpr uint16_t JITTER_PERIOD_MS = 64; // jitter update frequency (ms)

// Shared room turbulence (typically slower) wind periods
static constexpr float WIND_F1 = 0.0045f;
static constexpr float WIND_F2 = 0.0110f;

// Candle local turbulence base speeds
static constexpr float LOCAL_F1_BASE = 0.0050f;
static constexpr float LOCAL_F2_BASE = 0.0130f;

// Mix between global wind and local turbulence
static constexpr float WIND_MIX = 0.40f; // (0..1)

// Candle data structures
struct CandleParams
{
  int8_t baseBias;   // small baseline offset
  float ampMul;      // amplitude multiplier
  float f1, f2;      // local frequencies
  uint16_t phaseMs1; // phase offsets (ms)
  uint16_t phaseMs2;
  uint8_t jitterRange;
};

struct CandleState
{
  uint8_t brightness;
  int8_t jitter;
  uint32_t lastJitterMs;
};

static CandleParams params[NUM_LED_PINS];
static CandleState state[NUM_LED_PINS];

// Candle simulation helpers
static inline float globalWind(uint32_t time)
{
  // ~[-1..1], wind shared by all candles
  return 0.65f * sinf(time * WIND_F1) + 0.35f * sinf(time * WIND_F2);
}

static inline float localTurbulence(uint8_t i, uint32_t time)
{
  const CandleParams &p = params[i];
  // ~[-1..1], candle-specific turbulence
  return 0.65f * sinf((time + p.phaseMs1) * p.f1) + 0.35f * sinf((time + p.phaseMs2) * p.f2);
}

static inline uint8_t stepCandle(uint8_t i, uint32_t time, float wind)
{
  CandleParams &p = params[i];
  CandleState &s = state[i];

  // Update jitter at a slower cadence (cheap + avoids "sparkle")
  if (time - s.lastJitterMs >= JITTER_PERIOD_MS)
  {
    s.lastJitterMs = time;
    s.jitter = (int8_t)random(-(int)p.jitterRange, (int)p.jitterRange + 1);
  }

  const float local = localTurbulence(i, time);
  const float combined = (WIND_MIX * wind) + ((1.0f - WIND_MIX) * local);

  const int target =
      (int)BASE_BRIGHTNESS + (int)p.baseBias + (int)((float)AMP_BRIGHTNESS * p.ampMul * combined) + (int)s.jitter;

  // Thermal inertia lowpass
  const int brightness = (int)s.brightness + ((target - (int)s.brightness) >> SMOOTH_SHIFT);
  s.brightness = (uint8_t)constrain(brightness, 0, 255);
  return s.brightness;
}

static void initCandles()
{
  randomSeed(analogRead(A0));

  for (uint8_t i = 0; i < NUM_LED_PINS; i++)
  {
    state[i] = CandleState{
        .brightness = BASE_BRIGHTNESS,
        .jitter = 0,
        .lastJitterMs = 0,
    };

    // per candle randomization
    const int8_t baseBias = (int8_t)random(-6, 7);         // -6..+6
    const float ampMul = 0.90f + (random(0, 41) / 100.0f); // 0.90..1.30
    const float fMul1 = 0.90f + (random(0, 31) / 100.0f);  // 0.90..1.20
    const float fMul2 = 0.90f + (random(0, 31) / 100.0f);

    params[i] = CandleParams{
        .baseBias = baseBias,
        .ampMul = ampMul,
        .f1 = LOCAL_F1_BASE * fMul1,
        .f2 = LOCAL_F2_BASE * fMul2,
        .phaseMs1 = (uint16_t)random(0, 2000), // 0..2s
        .phaseMs2 = (uint16_t)random(0, 2000),
        .jitterRange = (uint8_t)constrain((int)(6 * (0.8f + (random(0, 41) / 100.0f))), 2, 10), // ~2..10
    };
  }
}

void loop()
{
  const uint32_t time = millis();

  static uint32_t lastFrameMs = 0;
  if (time - lastFrameMs < FRAME_MS)
    return;
  lastFrameMs = time;

  const float wind = globalWind(time);

  for (uint8_t i = 0; i < NUM_LED_PINS; i++)
  {
    const uint8_t brightness = stepCandle(i, time, wind);
    analogWrite(led_pins[i], brightness);
  }
}
