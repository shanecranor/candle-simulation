#include "Arduino.h"
#include "candles.h"

namespace
{
    const uint8_t LED_PINS[] = {3, 5, 6, 9};
}

void setup()
{
    candlesInit(LED_PINS, static_cast<uint8_t>(sizeof(LED_PINS) / sizeof(LED_PINS[0])));
}

void loop()
{
    candlesUpdate();
}
