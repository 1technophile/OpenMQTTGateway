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
  const auto sf = [](int value) { return LORAConfig.spreadingFactor == value ? "selected" : ""; };
  const auto cr = [](int value) { return LORAConfig.codingRateDenominator == value ? "selected" : ""; };
  const auto bw = [](int value) {
    const int bandwidth = LORAConfig.signalBandwidth == 15500 ? 15600 : LORAConfig.signalBandwidth;
    return bandwidth == value ? "selected" : "";
  };
  sendBodyChunk(config_lora_modulation,
#if defined(LORA_RADIO_SX1262)
                sf(5), sf(6),
#endif
                sf(7), sf(8), sf(9), sf(10), sf(11), sf(12),
                bw(7800), bw(10400), bw(15600), bw(20800), bw(31250),
                bw(41700), bw(62500), bw(125000), bw(250000), bw(500000),
                cr(5), cr(6), cr(7), cr(8),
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
