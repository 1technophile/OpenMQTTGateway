#!/usr/bin/env bash
# Run after building heltec-wifi-lora-32-v2, or set ARDUINOJSON_INCLUDE.
set -euo pipefail
cd "$(dirname "$0")/../.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
json=${ARDUINOJSON_INCLUDE:-.pio/libdeps/heltec-wifi-lora-32-v2/ArduinoJson/src}

# Compile the production validators without the radio driver or NVS.
sed -n '/^static bool parseLoRaInteger(/,/^void LORAConfig_fromJson(/{ /^void LORAConfig_fromJson(/!p; }' main/gatewayLORA.cpp > "$tmp/settings.h"
"${CXX:-c++}" -std=c++17 -I"$tmp" -I"$json" -o "$tmp/test" -x c++ - <<'CPP'
#include <ArduinoJson.h>
#include <cassert>
#include <string>
int errors = 0;
#define THEENGS_LOG_ERROR(...) ++errors
struct { long signalBandwidth = 125000; } LORAConfig;
#include "settings.h"

int main() {
  StaticJsonDocument<1024> doc;
  auto data = doc.to<JsonObject>();
  for (auto value : {7800, 10400, 15600, 20800, 31250, 41700, 62500, 125000, 250000, 500000}) {
    data["signalbandwidth"] = value;
    checkLoRaBandwidth(data);
    assert(data["signalbandwidth"] == value);
  }
  data["signalbandwidth"] = "15500";
  checkLoRaBandwidth(data);
  assert(data["signalbandwidth"] == 15600);
  data["preamblelength"] = "65535";
  checkLoRaRange(data, "preamblelength", 6, 65535, 8);
  assert(data["preamblelength"].as<long>() == 65535);
  data["spreadingfactor"] = "12";
  checkLoRaRange(data, "spreadingfactor", 7, 12, 7);
  assert(data["spreadingfactor"].as<int>() == 12 && !errors);
  for (auto json : {"99", "6", "8.5", "true", "null", "\"\"", "\"7x\"", "\" 8\""}) {
    auto input = std::string("{\"spreadingfactor\":") + json + ",\"signalbandwidth\":90000,\"codingrate\":5}";
    assert(!deserializeJson(doc, input));
    data = doc.as<JsonObject>();
    errors = 0;
    checkLoRaRange(data, "spreadingfactor", 7, 12, 7);
    checkLoRaBandwidth(data);
    checkLoRaRange(data, "codingrate", 5, 8, 8);
    assert(errors == 2 && data.size() == 1 && data["codingrate"] == 5);
  }
}
CPP
"$tmp/test"
