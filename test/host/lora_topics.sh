#!/usr/bin/env bash
# Run with bash test/host/lora_topics.sh. No board or broker required.
set -euo pipefail
cd "$(dirname "$0")/../.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

# Compile the production matchers without pulling in the Arduino runtime.
sed -n '/^bool cmpToMainTopic(/,/^}/p; /^bool cmpToMainTopicExact(/,/^}/p' main/main.cpp > "$tmp/matchers.h"
sed -n '/^#define subjectMQTTtoLORA/p' main/config_LORA.h >> "$tmp/matchers.h"
"${CXX:-c++}" -std=c++11 -I"$tmp" -o "$tmp/test" -x c++ - <<'CPP'
#include <cassert>
#include <cstring>
#include <string>
char mqtt_topic[] = "home/";
char gateway_name[] = "gate";
#include "matchers.h"

int main() {
  for (std::string prefix : {"", "home/gate"}) {
    auto tx = prefix + subjectMQTTtoLORA;
    auto config = prefix + subjectMQTTtoLORAset;
    assert(cmpToMainTopicExact(tx.c_str(), subjectMQTTtoLORA));
    assert(cmpToMainTopicExact(config.c_str(), subjectMQTTtoLORAset));
    assert(!cmpToMainTopicExact(config.c_str(), subjectMQTTtoLORA));
    assert(!cmpToMainTopicExact(tx.c_str(), subjectMQTTtoLORAset));
    assert(!cmpToMainTopicExact((tx + "/foo").c_str(), subjectMQTTtoLORA));
    assert(!cmpToMainTopicExact((config + "/foo").c_str(), subjectMQTTtoLORAset));
  }
  assert(!cmpToMainTopicExact("home/peer" subjectMQTTtoLORA, subjectMQTTtoLORA));
  assert(cmpToMainTopic("home/gate" subjectMQTTtoLORAset, subjectMQTTtoLORA));
}
CPP
"$tmp/test"
