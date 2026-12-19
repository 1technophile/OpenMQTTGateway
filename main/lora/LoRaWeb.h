#pragma once

// Included by the WebUI and the host test with the same template and form handler.
void handleLA() {
  WEBUI_TRACE_LOG(F("handleLA: uri: %s, args: %d, method: %d" CR), server.uri(), server.args(), server.method());
  WEBUI_SECURE
  bool rejected = false;
  if (server.hasArg("save")) {
    StaticJsonDocument<JSON_MSG_BUFFER> document;
    JsonObject settings = document.to<JsonObject>();
    if (server.hasArg("lf")) settings["frequency"] = server.arg("lf");
    if (server.hasArg("lt")) settings["txpower"] = server.arg("lt");
    if (server.hasArg("ls")) settings["spreadingfactor"] = server.arg("ls");
    if (server.hasArg("lb")) settings["signalbandwidth"] = server.arg("lb");
    if (server.hasArg("lc")) settings["codingrate"] = server.arg("lc");
    if (server.hasArg("ll")) settings["preamblelength"] = server.arg("ll");
    if (server.hasArg("lw")) settings["syncword"] = server.arg("lw");
    settings["enablecrc"] = server.hasArg("lr");
    settings["invertiq"] = server.hasArg("li");
    settings["onlyknown"] = server.hasArg("ok");
#if defined(LORA_RADIO_SX1262)
    settings["rxboostedgain"] = server.hasArg("bg");
#endif
    settings["save"] = true;
    rejected = document.overflowed() || !LORAConfig_update(settings);
    if (!rejected) stateLORAMeasures();
  }
  char jsonChar[100];
  modulesHeading(jsonChar, sizeof(jsonChar));
  beginChunkedResponse();
  sendHeaderChunk((String(gateway_name) + " - Configure LORA").c_str());
  server.sendContent(script);
  server.sendContent(style);
  if (rejected) server.sendContent("<p>LoRa configuration rejected</p>");
  sendBodyChunk(config_lora_body, jsonChar, gateway_name,
                LORA_FREQUENCY_MIN, LORA_FREQUENCY_MAX, static_cast<int>(LORAConfig.frequency),
                LORA_TX_POWER_MIN, LORA_TX_POWER_MAX, LORAConfig.txPower);
  sendBodyChunk(config_lora_modulation,
#if defined(LORA_RADIO_SX1262)
                LORAConfig.spreadingFactor == 5 ? "selected" : "",
                LORAConfig.spreadingFactor == 6 ? "selected" : "",
#endif
                LORAConfig.spreadingFactor == 7 ? "selected" : "",
                LORAConfig.spreadingFactor == 8 ? "selected" : "",
                LORAConfig.spreadingFactor == 9 ? "selected" : "",
                LORAConfig.spreadingFactor == 10 ? "selected" : "",
                LORAConfig.spreadingFactor == 11 ? "selected" : "",
                LORAConfig.spreadingFactor == 12 ? "selected" : "",
                LORAConfig.signalBandwidth == 7800 ? "selected" : "",
                LORAConfig.signalBandwidth == 10400 ? "selected" : "",
                (LORAConfig.signalBandwidth == 15600 || LORAConfig.signalBandwidth == 15500) ? "selected" : "",
                LORAConfig.signalBandwidth == 20800 ? "selected" : "",
                LORAConfig.signalBandwidth == 31250 ? "selected" : "",
                LORAConfig.signalBandwidth == 41700 ? "selected" : "",
                LORAConfig.signalBandwidth == 62500 ? "selected" : "",
                LORAConfig.signalBandwidth == 125000 ? "selected" : "",
                LORAConfig.signalBandwidth == 250000 ? "selected" : "",
                LORAConfig.signalBandwidth == 500000 ? "selected" : "",
                LORAConfig.codingRateDenominator == 5 ? "selected" : "",
                LORAConfig.codingRateDenominator == 6 ? "selected" : "",
                LORAConfig.codingRateDenominator == 7 ? "selected" : "",
                LORAConfig.codingRateDenominator == 8 ? "selected" : "",
                LORAConfig.preambleLength,
                LORAConfig.syncWord,
                LORAConfig.crc ? "checked" : "",
                LORAConfig.invertIQ ? "checked" : "",
                LORAConfig.onlyKnown ? "checked" : ""
#if defined(LORA_RADIO_SX1262)
                ,
                LORAConfig.rxBoostedGain ? "checked" : ""
#endif
  );
  sendFooterChunk();
}
