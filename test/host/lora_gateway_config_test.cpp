#define ARDUINOJSON_ENABLE_ARDUINO_STRING 0
#define ARDUINOJSON_ENABLE_ARDUINO_STREAM 0
#define ARDUINOJSON_USE_LONG_LONG         1
#define ARDUINOJSON_ENABLE_STD_STRING     1
#include <ArduinoJson.h>

#include <algorithm>
#if defined(LORA_RADIO_SX1262)
#  include <RadioLib.h>
#else
#  include <LoRa.h>
#endif
#include "lora/LoRaRadio.h"
#define MQTT_SERVER  "localhost"
#define MQTT_PORT    "1883"
#define MQTT_USER    ""
#define Gateway_Name "test"
#include <cassert>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <map>
#include <string>

#include "config_WebContent.h"

using String = std::string;
#define JSON_MSG_BUFFER    2048
#define Gateway_Short_Name "test"
#define CR                 ""
#define F(value)           value
template <typename... Args>
void testLog(Args&&...) {}
#define THEENGS_LOG_NOTICE(...)  testLog(__VA_ARGS__)
#define THEENGS_LOG_WARNING(...) testLog(__VA_ARGS__)
#define THEENGS_LOG_ERROR(...)   testLog(__VA_ARGS__)

struct TestPreferences {
  std::map<std::string, std::string> records;
  bool failOpen = false;
  bool failWrite = false;
  bool begin(const char*, bool) { return !failOpen; }
  void end() {}
  bool isKey(const char* key) { return records.count(key) != 0; }
  String getString(const char* key, const char* fallback) { return isKey(key) ? records[key] : fallback; }
  size_t putString(const char* key, const String& value) {
    if (failWrite) return 0;
    records[key] = value;
    return value.size();
  }
  int remove(const char* key) { return !failWrite && records.erase(key); }
} preferences;

String publishedState;
bool enqueueJsonObject(JsonObject& data) {
  publishedState.clear();
  serializeJson(data, publishedState);
  return true;
}

// Compile the actual gateway, including its MQTT entry points.
#define user_config_h
#define jsonReceiving          1
#define THEENGS_LOG_TRACE(...) testLog(__VA_ARGS__)
using boolean = bool;
void buildTopicFromId(JsonObject&, const char*) {}
bool cmpToMainTopic(const char* topic, const char* expected) {
  return std::strcmp(topic, expected) == 0;
}
uint32_t fakeMillis = 0;
uint32_t millis() { return fakeMillis; }
#include "gatewayLORA.cpp"

struct TestServer {
  std::map<std::string, std::string> arguments;
  std::string page;
  bool hasArg(const char* key) { return arguments.count(key) != 0; }
  String arg(const char* key) { return arguments.at(key); }
  void sendContent(const char* text) { page += text; }
} server;
char gateway_name[] = "test";
void modulesHeading(char* out, size_t) { out[0] = 0; }
#define WEBUI_TRACE_LOG(...) ((void)0)
#define WEBUI_SECURE
void beginChunkedResponse() { server.page.clear(); }
void sendHeaderChunk(const char*) {}
void sendFooterChunk() {}
void sendBodyChunk(const char* format, ...) {
  char chunk[3000];
  va_list args;
  va_start(args, format);
  const int length = vsnprintf(chunk, sizeof(chunk), format, args);
  va_end(args);
  assert(length >= 0 && static_cast<size_t>(length) < sizeof(chunk));
  server.sendContent(chunk);
}
#include "lora/LoRaWeb.h"

bool command(const char* json) {
  StaticJsonDocument<JSON_MSG_BUFFER> doc;
  assert(!deserializeJson(doc, json));
  JsonObject data = doc.as<JsonObject>();
  assert(hasLORAConfig(data));
  return LORAConfig_update(data);
}

int main() {
#if defined(LORA_RADIO_SX1262)
  fake_radiolib::reset();
  LORAConfig_init();
  assert(!LORAConfig.rxBoostedGain);
  assert(OMGLoRaRadio.begin(LORAConfig));
  assert(command("{\"rxboostedgain\":true,\"save\":true}"));
  assert(LORAConfig.rxBoostedGain && fake_radiolib::boostedGain);
  StaticJsonDocument<JSON_MSG_BUFFER> stored;
  assert(!deserializeJson(stored, preferences.records.at("LORAConfig")));
  assert(stored["rxboostedgain"].is<bool>() && stored["rxboostedgain"].as<bool>());
  const auto saved = preferences.records.at("LORAConfig");
  assert(command("{\"txpower\":28}"));
  assert(LORAConfig.rxBoostedGain); // Partial updates preserve an existing gain setting.
  assert(!command("{\"rxboostedgain\":\"false\",\"save\":true}"));
  assert(!command("{\"frequency\":433000000,\"save\":true}"));
  assert(preferences.records.at("LORAConfig") == saved);
  assert(LORAConfig.rxBoostedGain && LORAConfig.frequency == 868000000);

  fake_radiolib::bandwidthFailureOnce = -66;
  assert(!command("{\"signalbandwidth\":250000,\"rxboostedgain\":false,\"save\":true}"));
  assert(LORAConfig.signalBandwidth == 125000 && LORAConfig.rxBoostedGain);
  assert(fake_radiolib::bandwidth == 125.0f && fake_radiolib::boostedGain);
  assert(preferences.records.at("LORAConfig") == saved);

  assert(command("{\"rxboostedgain\":false}"));
  assert(!LORAConfig.rxBoostedGain && !fake_radiolib::boostedGain);
  assert(command("{\"load\":true}"));
  assert(LORAConfig.rxBoostedGain && fake_radiolib::boostedGain);
  preferences.records["LORAConfig"] = "{\"frequency\":915000000}"; // Pre-feature NVS.
  assert(command("{\"load\":true}"));
  assert(!LORAConfig.rxBoostedGain && !fake_radiolib::boostedGain);
  assert(LORAConfig.frequency == 915000000);
  assert(command("{\"rxboostedgain\":true}"));
  assert(command("{\"init\":true}"));
  assert(!LORAConfig.rxBoostedGain && LORAConfig.frequency == 868000000);
  assert(command("{\"save\":true}"));
  assert(command("{\"erase\":true,\"save\":true}"));
  assert(!preferences.isKey("LORAConfig"));
  assert(command("{\"rxboostedgain\":true}"));
  const String state = stateLORAMeasures();
  assert(state == publishedState);
  assert(!deserializeJson(stored, state));
  assert(stored["rxboostedgain"].as<bool>());
  assert(stored["origin"] == "/LORAtoMQTT");
#else
  LoRa.reset();
  LORAConfig_init();
  assert(OMGLoRaRadio.begin(LORAConfig));
  assert(command("{\"frequency\":433000000,\"txpower\":14,\"save\":true}"));
  assert(LORAConfig.frequency == 433000000 && LoRa.frequency == 433000000);
  StaticJsonDocument<JSON_MSG_BUFFER> stored;
  assert(!deserializeJson(stored, preferences.records.at("LORAConfig")));
  assert(!stored.containsKey("rxboostedgain"));
  assert(!deserializeJson(stored, stateLORAMeasures()));
  assert(!stored.containsKey("rxboostedgain"));
#endif

  assert(command(R"({"spreadingfactor":11,"signalbandwidth":15500,"codingrate":7})"));
  handleLA();
  assert(server.page.find("selected value='11'") != std::string::npos);
  assert(server.page.find("selected value='15600'") != std::string::npos);
  assert(server.page.find("selected value='7'>4/7") != std::string::npos);
  assert(command(R"({"spreadingfactor":7,"signalbandwidth":125000,"codingrate":5})"));

  // Render the actual firmware handler and exercise checked/unchecked saves.
  handleLA();
  assert(server.page.find("name='save'") != std::string::npos);
  assert(server.page.find("</form></fieldset>") != std::string::npos);
#if defined(LORA_RADIO_SX1262)
  assert(command("{\"frequency\":869525000,\"txpower\":21,\"save\":true}"));
  server.arguments.clear();
  handleLA();
  assert(server.page.find("name='lf' min='863000000' max='928000000' list='lfl' value='869525000'") != std::string::npos);
  server.arguments = {{"save", ""}, {"lf", "869525000"}, {"lt", "18"}};
  handleLA();
  assert(LORAConfig.frequency == 869525000 && LORAConfig.txPower == 18);
  assert(std::fabs(fake_radiolib::frequency - 869.525f) < 0.001f);
  assert(!deserializeJson(stored, preferences.records.at("LORAConfig")));
  assert(stored["frequency"] == 869525000 && stored["txpower"] == 18);
  for (const char* invalid : {"", "869.525", "869525000x", "999999999999", "433000000"}) {
    const auto before = preferences.records.at("LORAConfig");
    server.arguments = {{"save", ""}, {"lf", invalid}, {"lt", "19"}};
    handleLA();
    assert(LORAConfig.frequency == 869525000 && LORAConfig.txPower == 18);
    assert(preferences.records.at("LORAConfig") == before);
    assert(server.page.find("LoRa configuration rejected") != std::string::npos);
  }
  fake_radiolib::bandwidthFailureOnce = -66;
  server.arguments = {{"save", ""}, {"lf", "869525000"}, {"lb", "250000"}, {"lt", "19"}};
  handleLA();
  assert(LORAConfig.frequency == 869525000 && LORAConfig.txPower == 18);
  assert(server.page.find("LoRa configuration rejected") != std::string::npos);
  assert(command("{\"txpower\":18,\"save\":true}"));
  LORAConfig_init();
  assert(command("{\"load\":true}"));
  assert(LORAConfig.frequency == 869525000 && LORAConfig.txPower == 18);
  assert(command("{\"frequency\":868000000,\"txpower\":21,\"rxboostedgain\":true,\"save\":true}"));
  server.arguments.clear();
  handleLA();
  assert(server.page.find("value='433000000'") == std::string::npos);
  assert(server.page.find("value='5'>SF5") != std::string::npos);
  assert(server.page.find("name='lt' min='4' max='28' value='21'") != std::string::npos);
  assert(server.page.find("name='bg' checked") != std::string::npos);
  server.arguments = {{"save", ""}, {"bg", "on"}, {"lt", "28"}, {"ls", "5"}};
  handleLA();
  assert(LORAConfig.rxBoostedGain && LORAConfig.txPower == 28 && LORAConfig.spreadingFactor == 5);
  assert(server.page.find("name='lt' min='4' max='28' value='28'") != std::string::npos);
  assert(server.page.find("selected value='5'>SF5") != std::string::npos);
  server.arguments = {{"save", ""}};
  handleLA();
  assert(!LORAConfig.rxBoostedGain && !fake_radiolib::boostedGain);
  assert(!deserializeJson(stored, preferences.records.at("LORAConfig")));
  assert(stored["rxboostedgain"].is<bool>() && !stored["rxboostedgain"].as<bool>());
#else
  assert(server.page.find("value='433000000'") != std::string::npos);
  assert(server.page.find("value='5'>SF5") == std::string::npos);
  assert(server.page.find("name='bg'") == std::string::npos);
  assert(server.page.find("name='lf' min='137000000' max='1020000000'") != std::string::npos);
  assert(server.page.find("name='lt' min='2' max='20'") != std::string::npos);
  server.arguments = {{"save", ""}, {"lt", "0"}, {"lf", "903900000"}};
  handleLA();
  assert(LORAConfig.txPower == 2 && LoRa.txPower == 2);
  assert(LORAConfig.frequency == 903900000);
  assert(command(R"({"txpower":99})"));
  assert(LORAConfig.txPower == 20 && LoRa.txPower == 20);
  assert(!command(R"({"frequency":1020000001})"));
  preferences.records["LORAConfig"] = R"({"txpower":1})";
  assert(command(R"({"load":true})") && LORAConfig.txPower == 2);
#endif

  assert(command(R"({"syncword":"0xAB","txpower":14,"save":true})"));
  assert(LORAConfig.syncWord == 0xAB);
  const auto original = preferences.records;
  for (const char* invalid : {R"({"syncword":"bogus"})", R"({"syncword":"0x"})",
                              R"({"syncword":"100"})", R"({"syncword":256})",
                              R"({"txpower":12.8})", R"({"txpower":"12dBm"})",
                              R"({"frequency":"429496729600"})", R"({"txpower":true})"}) {
    assert(!command(invalid));
  }
  assert(LORAConfig.syncWord == 0xAB && LORAConfig.txPower == 14);
  StaticJsonDocument<512> tx;
  assert(!deserializeJson(tx, R"({"frequency":915000000,"txpower":10,"save":true,"hex":"INVALID"})"));
  auto data = tx.as<JsonObject>();
  XtoLORA(subjectMQTTtoLORA, data);
  assert(LORAConfig.txPower == 14 && preferences.records == original);
  assert(!deserializeJson(tx, R"({"hex":"00FF","txpower":12})"));
  data = tx.as<JsonObject>();
  XtoLORA(subjectMQTTtoLORA, data);
  assert(LORAConfig.txPower == 12);
#if defined(LORA_RADIO_SX1262)
  assert(fake_radiolib::transmitted == std::vector<uint8_t>({0, 255}));
  fake_radiolib::deliver(std::vector<uint8_t>(255, 0xFE));
#else
  assert(LoRa.transmitted == std::vector<uint8_t>({0, 255}));
  LoRa.deliver(std::vector<uint8_t>(255, 0xFE));
#endif
  LORAtoX();
  assert(!deserializeJson(stored, publishedState));
  assert(stored["packetSize"] == 255 && stored["hex"].as<String>().size() == 510);
  assert(command(R"({"load":true})") && LORAConfig.txPower == 14);
  preferences.failOpen = true;
  assert(!command(R"({"txpower":11,"save":true})"));
  assert(!command(R"({"load":true})"));
  preferences.failOpen = false;
  preferences.failWrite = true;
  assert(!command(R"({"txpower":10,"erase":true})"));
  server.arguments = {{"save", ""}, {"lt", "11"}};
  handleLA();
  assert(server.page.find("LoRa configuration rejected") != std::string::npos);
  assert(preferences.records == original && LORAConfig.txPower == 14);
#if defined(LORA_RADIO_SX1262)
  assert(fake_radiolib::outputPower == heltecV4RadioOutputPower(14));
#else
  assert(LoRa.txPower == 14);
#endif
  preferences.failWrite = false;
  assert(command(R"({"syncword":255})") && LORAConfig.syncWord == 0x55);
  assert(command(R"({"syncword":18})") && LORAConfig.syncWord == 0x18);
  assert(command(R"({"syncword":"0x12"})") && LORAConfig.syncWord == 0x12);
  assert(command(R"({"load":true})") && LORAConfig.syncWord == 0xAB);
#if defined(LORA_RADIO_SX1262)
  fake_radiolib::receiveResult = -70;
  publishedState.clear();
  fake_radiolib::deliver({65});
  LORAtoX();
  assert(!OMGLoRaRadio.ready());
  assert(!deserializeJson(stored, publishedState));
  assert(stored["message"] == "A" && stored["packetSize"] == 1);
  fakeMillis = 30000;
  LORAtoX();
  const int attempts = fake_radiolib::receiveCalls;
  fake_radiolib::receiveResult = 0;
  fakeMillis = 59999;
  LORAtoX();
  assert(!OMGLoRaRadio.ready() && fake_radiolib::receiveCalls == attempts);
  fakeMillis = 60000;
  LORAtoX();
  assert(OMGLoRaRadio.ready() && fake_radiolib::syncWord == 0xAB);
  fake_radiolib::receiveResult = -70;
  publishedState.clear();
  assert(!deserializeJson(tx, R"({"message":"abc"})"));
  data = tx.as<JsonObject>();
  XtoLORA(subjectMQTTtoLORA, data);
  assert(fake_radiolib::transmitted == std::vector<uint8_t>({'a', 'b', 'c'}));
  assert(!deserializeJson(stored, publishedState));
  assert(stored["message"] == "abc" && stored["origin"] == subjectGTWLORAtoMQTT);
  fake_radiolib::receiveResult = 0;
  assert(!OMGLoRaRadio.ready() && command(R"({"init":true})"));
  assert(OMGLoRaRadio.ready() && fake_radiolib::syncWord == LORA_SYNC_WORD);
  publishedState.clear();
  fake_radiolib::transmitResult = -71;
  XtoLORA(subjectMQTTtoLORA, data);
  assert(publishedState.empty() && OMGLoRaRadio.ready());
#endif
  std::cout << "LoRa production JSON/NVS/state tests passed\n";
  std::cout << "LoRa production WebUI handler/chunk tests passed (" << OMGLoRaRadio.family() << ")\n";
}
