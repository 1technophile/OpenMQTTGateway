#ifndef LoRaRadioConfig_h
#define LoRaRadioConfig_h

#include <cstdint>

// SX1262 limits refer to the Heltec V4.3 connector, SX127x to PA_BOOST.
#if defined(LORA_RADIO_SX1262)
constexpr int LORA_FREQUENCY_MIN = 863000000;
constexpr int LORA_FREQUENCY_MAX = 928000000;
constexpr int LORA_TX_POWER_MIN = 4;
constexpr int LORA_TX_POWER_MAX = 28;
#else
constexpr int LORA_FREQUENCY_MIN = 137000000;
constexpr int LORA_FREQUENCY_MAX = 1020000000;
constexpr int LORA_TX_POWER_MIN = 2;
constexpr int LORA_TX_POWER_MAX = 20;
#endif

struct LORAConfig_s {
  int32_t frequency;
  int txPower;
  int spreadingFactor;
  int32_t signalBandwidth;
  int codingRateDenominator;
  int preambleLength;
  uint8_t syncWord;
  bool crc;
  bool invertIQ;
  bool onlyKnown;
  bool rxBoostedGain = false;
};

#if defined(LORA_RADIO_SX1262)
int8_t heltecV4RadioOutputPower(int requestedPower);
bool validateSX1262Config(const LORAConfig_s& config);
#endif

#endif
