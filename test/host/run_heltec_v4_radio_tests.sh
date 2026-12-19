#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "${BASH_SOURCE[0]}")/../.."
build_dir="$(mktemp -d)"
trap 'rm -rf "$build_dir"' EXIT
json="${ARDUINOJSON_INCLUDE:-.pio/libdeps/heltec-wifi-lora-32-v4/ArduinoJson/src}"
if [[ ! -f "$json/ArduinoJson.h" ]]; then
  echo "Build heltec-wifi-lora-32-v4 first or set ARDUINOJSON_INCLUDE" >&2
  exit 1
fi

flags=(-std=c++17 -Wall -Wextra -Werror -Itest/host/fakes -Imain -I"$json")
run_test() {
  local name="$1"
  shift
  c++ "${flags[@]}" "test/host/$name.cpp" "$@" -o "$build_dir/$name"
  "$build_dir/$name"
}

run_test heltec_v4_radio_config_test -DLORA_RADIO_SX1262 main/lora/LoRaRadioConfig.cpp
run_test lora_payload_codec_test main/lora/LoRaPayloadCodec.cpp
# Non-LoRa builds must not require either radio library.
c++ -std=c++17 -Wall -Wextra -Werror -c main/lora/LoRaRadio.cpp -o "$build_dir/disabled.o"

# A user may enable LoRa only in User_config.h, without a build flag.
echo '#define ZgatewayLORA "LORA"' > "$build_dir/User_config.h"
run_test lora_radio_facade_test -DARDUINO -iquote "$build_dir" main/lora/LoRaRadio.cpp main/lora/LoRaRadioConfig.cpp

radio=(-DZgatewayLORA main/lora/LoRaRadio.cpp main/lora/LoRaRadioConfig.cpp)
test_profile() {
  run_test lora_radio_facade_test "${radio[@]}" "$@"
  run_test lora_gateway_config_test main/lora/LoRaPayloadCodec.cpp "${radio[@]}" "$@"
}

test_profile
test_profile -DLORA_RADIO_SX1262 -DLORA_KCT8103L \
  -DLORA_SCK=9 -DLORA_MISO=11 -DLORA_MOSI=10 -DLORA_SS=8 \
  -DLORA_RST=12 -DLORA_DIO1=14 -DLORA_BUSY=13 \
  -DLORA_PA_POWER=7 -DLORA_PA_CSD=2 -DLORA_PA_CTX=5 -DLORA_RX_LNA=0
