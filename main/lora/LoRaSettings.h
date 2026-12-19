#pragma once

#include <ArduinoJson.h>

#include <cerrno>
#include <climits>
#include <cstdlib>
#include <cstring>
#include <initializer_list>

#include "LoRaRadioConfig.h"

// Numeric MQTT values and decimal form fields share one strict parser.
template <typename T>
inline bool readLoRaInteger(JsonObject data, const char* key, T& out) {
  if (!data.containsKey(key)) return true;
  JsonVariant field = data[key];
  if (field.is<T>()) {
    out = field.as<T>();
    return true;
  }
  const char* text = field.as<const char*>();
  if (!text || !*text) return false;
  const char* digits = *text == '-' ? text + 1 : text;
  if (!*digits || digits[strspn(digits, "0123456789")]) return false;
  errno = 0;
  long value = strtol(text, nullptr, 10);
  if (errno == ERANGE || value < INT32_MIN || value > INT32_MAX) return false;
  out = static_cast<T>(value);
  return true;
}

inline bool LORAConfig_fromJson(JsonObject data, LORAConfig_s& cfg) {
  if (!readLoRaInteger(data, "frequency", cfg.frequency) ||
      !readLoRaInteger(data, "txpower", cfg.txPower) ||
      !readLoRaInteger(data, "spreadingfactor", cfg.spreadingFactor) ||
      !readLoRaInteger(data, "signalbandwidth", cfg.signalBandwidth) ||
      !readLoRaInteger(data, "codingrate", cfg.codingRateDenominator) ||
      !readLoRaInteger(data, "preamblelength", cfg.preambleLength)) return false;

  if (data.containsKey("syncword")) {
    if (data["syncword"].is<uint8_t>()) {
      // Legacy MQTT commands interpret decimal digits as hex, even for JSON numbers.
      const uint8_t value = data["syncword"].as<uint8_t>();
      cfg.syncWord = static_cast<uint8_t>((value / 10 % 10) * 16 + value % 10);
    } else {
      const char* hex = data["syncword"].as<const char*>();
      if (!hex) return false;
      if (hex[0] == '0' && (hex[1] == 'x' || hex[1] == 'X')) hex += 2;
      const size_t digits = strspn(hex, "0123456789abcdefABCDEF");
      if (!digits || digits > 2 || hex[digits]) return false;
      cfg.syncWord = static_cast<uint8_t>(strtol(hex, nullptr, 16));
    }
  }

  for (const char* key : {"enablecrc", "invertiq", "onlyknown", "load", "init", "save", "erase"}) {
    if (data.containsKey(key) && !data[key].is<bool>()) return false;
  }
  cfg.crc = data["enablecrc"] | cfg.crc;
  cfg.invertIQ = data["invertiq"] | cfg.invertIQ;
  cfg.onlyKnown = data["onlyknown"] | cfg.onlyKnown;
#if defined(LORA_RADIO_SX1262)
  if (data.containsKey("rxboostedgain") && !data["rxboostedgain"].is<bool>()) return false;
  cfg.rxBoostedGain = data["rxboostedgain"] | cfg.rxBoostedGain;
  return validateSX1262Config(cfg);
#else
  // Preserve PA_BOOST clamping, including migration of old 0/1 dBm settings.
  if (cfg.txPower < LORA_TX_POWER_MIN) cfg.txPower = LORA_TX_POWER_MIN;
  if (cfg.txPower > LORA_TX_POWER_MAX) cfg.txPower = LORA_TX_POWER_MAX;
  return cfg.frequency >= LORA_FREQUENCY_MIN && cfg.frequency <= LORA_FREQUENCY_MAX;
#endif
}

inline void LORAConfig_toJson(const LORAConfig_s& config, JsonObject LORAdata) {
  LORAdata["frequency"] = config.frequency;
  LORAdata["txpower"] = config.txPower;
  LORAdata["spreadingfactor"] = config.spreadingFactor;
  LORAdata["signalbandwidth"] = config.signalBandwidth;
  LORAdata["codingrate"] = config.codingRateDenominator;
  LORAdata["preamblelength"] = config.preambleLength;
  char syncWordHex[5];
  snprintf(syncWordHex, sizeof(syncWordHex), "0x%02X", config.syncWord);
  LORAdata["syncword"] = syncWordHex;
  LORAdata["enablecrc"] = config.crc;
  LORAdata["invertiq"] = config.invertIQ;
  LORAdata["onlyknown"] = config.onlyKnown;
#if defined(LORA_RADIO_SX1262)
  LORAdata["rxboostedgain"] = config.rxBoostedGain;
#endif
}
