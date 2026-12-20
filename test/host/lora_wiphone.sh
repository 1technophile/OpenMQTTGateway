#!/usr/bin/env bash
# Run after building heltec-wifi-lora-32-v2, or set ARDUINOJSON_INCLUDE.
set -euo pipefail
cd "$(dirname "$0")/../.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
json=${ARDUINOJSON_INCLUDE:-.pio/libdeps/heltec-wifi-lora-32-v2/ArduinoJson/src}

# Compile the production packet builder without the radio driver.
sed -n '/^#  define WIPHONE_/p; /^typedef struct __attribute__((packed)) {/,/^} wiphone_message;/p; /^static bool parseWiPhoneId(/,/^}/p; /^static size_t buildWiPhonePacket(/,/^}/p' main/gatewayLORA.cpp > "$tmp/packet.h"
"${CXX:-c++}" -std=c++17 -I"$tmp" -I"$json" -o "$tmp/test" -x c++ - <<'CPP'
#include <ArduinoJson.h>
#include <cassert>
#include <cstring>
#include <string>
#define THEENGS_LOG_ERROR(...)
#include "packet.h"

int main() {
  StaticJsonDocument<2048> doc;
  auto data = doc.to<JsonObject>();
  wiphone_message packet;
  memset(&packet, 0xff, sizeof(packet));
  data["from"] = "0xABCDEF";
  data["to"] = "000000";
  assert(!buildWiPhonePacket(data, packet));
  data["message"] = "abc";
  assert(buildWiPhonePacket(data, packet) == 18);
  assert(packet.rh_to == 0xff && packet.rh_from == 0xff && !packet.rh_id && !packet.rh_flags);
  assert(packet.from == 0xabcdef && packet.to == 0 && !strcmp(packet.message, "abc"));
  for (auto key : {"from", "to"}) {
    data.remove(key);
    assert(!buildWiPhonePacket(data, packet));
    for (auto invalid : {"", "oops", "-1", "0x", "1234567", "12 ", "0xABG"}) {
      data[key] = invalid;
      assert(!buildWiPhonePacket(data, packet));
    }
    data[key] = "123abc";
  }
  data["message"] = std::string(229, 'x');
  assert(buildWiPhonePacket(data, packet) == sizeof(packet));
  assert(packet.to == 0x123abc && packet.message[229] == 0);
  data["message"] = std::string(230, 'x');
  assert(!doc.overflowed());
  assert(!buildWiPhonePacket(data, packet));
}
CPP
"$tmp/test"
