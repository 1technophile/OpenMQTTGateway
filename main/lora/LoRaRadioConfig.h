#ifndef LoRaRadioConfig_h
#define LoRaRadioConfig_h

#include <cstdint>

// SX1262 limits refer to the Heltec V4.3 connector, SX127x to PA_BOOST.
constexpr int kV4MinFrequency = 863000000;
constexpr int kV4MaxFrequency = 928000000;
constexpr int kV4MinPower = 4;
constexpr int kV4MaxPower = 28;
#if defined(LORA_RADIO_SX1262)
constexpr int LORA_FREQUENCY_MIN = kV4MinFrequency;
constexpr int LORA_FREQUENCY_MAX = kV4MaxFrequency;
constexpr int LORA_TX_POWER_MIN = kV4MinPower;
constexpr int LORA_TX_POWER_MAX = kV4MaxPower;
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

int8_t heltecV4RadioOutputPower(int requestedPower);
bool validateSX1262Config(const LORAConfig_s& config);

#endif
