#include "candles.h"
#include "gamma.h"
#include <math.h>

namespace
{
    struct CandleParams
    {
        int8_t baseBias;
        float ampMul;
        float f1;
        float f2;
        uint16_t phaseMs1;
        uint16_t phaseMs2;
        uint8_t jitterRange;
    };

    struct CandleState
    {
        uint8_t brightness;
        int8_t jitter;
        uint32_t lastJitterMs;
    };

    // Configuration constants
    static constexpr uint8_t BASE_BRIGHTNESS = 100;
    static constexpr uint8_t AMP_BRIGHTNESS = 55;
    static constexpr uint8_t SMOOTH_SHIFT = 3;
    static constexpr uint16_t FRAME_MS = 15;
    static constexpr uint16_t JITTER_PERIOD_MS = 64;
    static constexpr float WIND_F1 = 0.0045f;
    static constexpr float WIND_F2 = 0.0110f;
    static constexpr float LOCAL_F1_BASE = 0.0050f;
    static constexpr float LOCAL_F2_BASE = 0.0130f;
    static constexpr float WIND_MIX = 0.40f;

    uint8_t *pinTable = nullptr;
    uint8_t candleCount = 0;
    CandleParams *params = nullptr;
    CandleState *state = nullptr;
    uint32_t lastFrameMs = 0;

    static inline float globalWind(uint32_t time)
    {
        return 0.65f * sinf(time * WIND_F1) + 0.35f * sinf(time * WIND_F2);
    }

    static inline float localTurbulence(uint8_t index, uint32_t time)
    {
        const CandleParams &p = params[index];
        return 0.65f * sinf((time + p.phaseMs1) * p.f1) + 0.35f * sinf((time + p.phaseMs2) * p.f2);
    }

    static inline uint8_t stepCandle(uint8_t index, uint32_t time, float wind)
    {
        CandleParams &p = params[index];
        CandleState &s = state[index];

        if (time - s.lastJitterMs >= JITTER_PERIOD_MS)
        {
            s.lastJitterMs = time;
            const long range = static_cast<long>(p.jitterRange);
            s.jitter = static_cast<int8_t>(random(-range, range + 1));
        }

        const float local = localTurbulence(index, time);
        const float combined = (WIND_MIX * wind) + ((1.0f - WIND_MIX) * local);

        const int target = static_cast<int>(BASE_BRIGHTNESS) + static_cast<int>(p.baseBias) +
                           static_cast<int>((static_cast<float>(AMP_BRIGHTNESS) * p.ampMul * combined)) +
                           static_cast<int>(s.jitter);

        const int brightness = static_cast<int>(s.brightness) + ((target - static_cast<int>(s.brightness)) >> SMOOTH_SHIFT);
        s.brightness = static_cast<uint8_t>(constrain(brightness, 0, 255));
        return s.brightness;
    }

    static void releaseResources()
    {
        if (params)
        {
            delete[] params;
            params = nullptr;
        }
        if (state)
        {
            delete[] state;
            state = nullptr;
        }
        if (pinTable)
        {
            delete[] pinTable;
            pinTable = nullptr;
        }
        candleCount = 0;
    }

    static void allocateResources(uint8_t count)
    {
        releaseResources();

        pinTable = new uint8_t[count];
        params = new CandleParams[count];
        state = new CandleState[count];
        candleCount = count;
    }

    static void initCandle(uint8_t index)
    {
        CandleState &s = state[index];
        s.brightness = BASE_BRIGHTNESS;
        s.jitter = 0;
        s.lastJitterMs = 0;

        const int8_t baseBias = static_cast<int8_t>(random(-6, 7));
        const float ampMul = 0.90f + (static_cast<float>(random(0, 41)) / 100.0f);
        const float fMul1 = 0.90f + (static_cast<float>(random(0, 31)) / 100.0f);
        const float fMul2 = 0.90f + (static_cast<float>(random(0, 31)) / 100.0f);
        const float jitterBase = 0.8f + (static_cast<float>(random(0, 41)) / 100.0f);

        CandleParams &p = params[index];
        p.baseBias = baseBias;
        p.ampMul = ampMul;
        p.f1 = LOCAL_F1_BASE * fMul1;
        p.f2 = LOCAL_F2_BASE * fMul2;
        p.phaseMs1 = static_cast<uint16_t>(random(0, 2000));
        p.phaseMs2 = static_cast<uint16_t>(random(0, 2000));
        p.jitterRange = static_cast<uint8_t>(constrain(static_cast<int>(6 * jitterBase), 2, 10));
    }
} // namespace

void candlesInit(const uint8_t *pins, uint8_t count)
{
    if (!pins || count == 0)
    {
        releaseResources();
        return;
    }

    allocateResources(count);

    for (uint8_t i = 0; i < count; ++i)
    {
        pinTable[i] = pins[i];
        pinMode(pinTable[i], OUTPUT);
    }

    randomSeed(analogRead(A0));

    for (uint8_t i = 0; i < candleCount; ++i)
    {
        initCandle(i);
    }

    lastFrameMs = 0;
}

void candlesUpdate()
{
    if (!pinTable || candleCount == 0)
    {
        return;
    }

    const uint32_t time = millis();
    if (time - lastFrameMs < FRAME_MS)
    {
        return;
    }
    lastFrameMs = time;

    const float wind = globalWind(time);

    for (uint8_t i = 0; i < candleCount; ++i)
    {
        const uint8_t brightness = stepCandle(i, time, wind);
        const uint8_t correctedBrightness = CorrectGamma_Table8(brightness);
        analogWrite(pinTable[i], correctedBrightness);
    }
}
