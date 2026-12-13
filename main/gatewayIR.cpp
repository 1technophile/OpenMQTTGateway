/*
  OpenMQTTGateway  - ESP8266 or Arduino program for home automation

   Act as a gateway between your 433mhz, infrared IR, BLE, LoRa signal and one interface like an MQTT broker
   Send and receiving command by MQTT

  This gateway enables to:
 - receive MQTT data from a topic and send IR signal corresponding to the received MQTT data
 - publish MQTT data to a different topic related to received IR signal

    Copyright: (c)Florian ROBERT

    This file is part of OpenMQTTGateway.

    OpenMQTTGateway is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    OpenMQTTGateway is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/
#include "User_config.h"

#ifdef ZgatewayIR
#  include <IRrecv.h> // Needed if you want to receive IR commands.
#  include <IRremoteESP8266.h>
#  include <IRsend.h> // Needed if you want to send IR commands.
#  include <IRutils.h>

#  include "TheengsCommon.h"
#  include "config_IR.h"
#  ifdef DumpMode // in dump mode we increase the size of the buffer to catch big codes
IRrecv irrecv(IR_RECEIVER_GPIO, 1024, 15U, true);
#  else
IRrecv irrecv(IR_RECEIVER_GPIO);
#  endif
IRsend irsend(IR_EMITTER_GPIO, IR_EMITTER_INVERTED);

// IR protocol bits definition for Arduino (for ESP8266 they are defined in IRRemoteESP8266.h)
#  ifndef NEC_BITS
#    define NEC_BITS 32U
#  endif
#  ifndef SAMSUNG_BITS
#    define SAMSUNG_BITS 32U
#  endif
#  ifndef SHARP_BITS
#    define SHARP_ADDRESS_BITS 5U
#    define SHARP_COMMAND_BITS 8U
#    define SHARP_BITS         (SHARP_ADDRESS_BITS + SHARP_COMMAND_BITS + 2) // 15U
#  endif
#  ifndef RC5_BITS
#    define RC5_RAW_BITS 14U
#    define RC5_BITS     RC5_RAW_BITS - 2U
#  endif
#  ifndef DISH_BITS
#    define DISH_BITS 16U
#  endif
#  ifndef SONY_20_BITS
#    define SONY_20_BITS 20
#  endif
#  ifndef SONY_12_BITS
#    define SONY_12_BITS 12U
#  endif
#  ifndef LG_BITS
#    define LG_BITS 28U
#  endif
#  ifndef WHYNTER_BITS
#    define WHYNTER_BITS 32U
#  endif

static uint8_t hexCharToNibble(char c) {
  if (isdigit((unsigned char)c))
    return (uint8_t)(c - '0'); // '0' .. '9'
  if (isupper((unsigned char)c))
    return (uint8_t)(c - 'A' + 10); // 'A' .. 'F'
  return (uint8_t)(c - 'a' + 10); // 'a' .. 'f'
}

// The function below comes from IRMQTTServer.INO on IRremoteESP8266 project from @crankyoldgit
uint64_t getUInt64fromHex(char const* str) {
  uint64_t result = 0;
  uint16_t offset = 0;
  // Skip any leading '0x' or '0X' prefix.
  if (str[0] == '0' && (str[1] == 'x' || str[1] == 'X')) offset = 2;
  for (; isxdigit((unsigned char)str[offset]); offset++) {
    result *= 16;
    result += hexCharToNibble(str[offset]);
  }
  return result;
}

static size_t getBytesFromHex(const char* str, uint8_t* out, size_t maxBytes, bool* valid = nullptr) {
  if (valid)
    *valid = true;
  if (!str)
    return 0;
  size_t offset = 0;
  // Skip any leading '0x' or '0X' prefix.
  if (str[0] == '0' && (str[1] == 'x' || str[1] == 'X'))
    offset = 2;
  size_t count = 0;
  while (count < maxBytes && isxdigit((unsigned char)str[offset])) {
    uint8_t hi = hexCharToNibble(str[offset++]);
    if (isxdigit((unsigned char)str[offset])) {
      uint8_t lo = hexCharToNibble(str[offset++]);
      out[count++] = (uint8_t)((hi << 4) | lo);
    } else {
      out[count++] = hi;
    }
  }
  if (valid && str[offset] != '\0' && count < maxBytes) {
    *valid = false;
  }
  return count;
}

static bool validateStatePayload(const char* protocol_name, unsigned int nbytes, size_t maxBytes, const char* hex, size_t parsedBytes, bool hexValid) {
  if (nbytes > maxBytes) {
    THEENGS_LOG_ERROR(F("IR %s byte length (%u) exceeds maximum (%u)" CR), protocol_name, nbytes, (unsigned int)maxBytes);
    return false;
  }
  if (hex) {
    if (!hexValid) {
      THEENGS_LOG_WARNING(F("IR %s hex payload contains invalid characters; parsed %u of %u bytes" CR), protocol_name, (unsigned int)parsedBytes, nbytes);
    } else if (parsedBytes < nbytes) {
      THEENGS_LOG_WARNING(F("IR %s hex payload shorter (%u bytes) than expected (%u bytes)" CR), protocol_name, (unsigned int)parsedBytes, nbytes);
    }
  }
  return true;
}

void setupIR() {
  //IR init parameters
  irsend.begin();

  irrecv.enableIRIn(); // Start the receiver

  THEENGS_LOG_NOTICE(F("IR_EMITTER_GPIO: %d " CR), IR_EMITTER_GPIO);
  THEENGS_LOG_NOTICE(F("IR_RECEIVER_GPIO: %d " CR), IR_RECEIVER_GPIO);
  THEENGS_LOG_TRACE(F("gatewayIR setup done " CR));
}

void IRtoX() {
  decode_results results;

  if (irrecv.decode(&results)) {
    THEENGS_LOG_TRACE(F("Creating IR buffer" CR));
    StaticJsonDocument<JSON_MSG_BUFFER> IRdataBuffer;
    JsonObject IRdata = IRdataBuffer.to<JsonObject>();

    THEENGS_LOG_TRACE(F("Rcv. IR" CR));
#  ifdef ESP32
    THEENGS_LOG_TRACE(F("IR Task running on core :%d" CR), xPortGetCoreID());
#  endif
    IRdata["value"] = uint64_t(results.value);
    IRdata["protocol"] = (int)(results.decode_type);
    IRdata["bits"] = (int)(results.bits);
    IRdata["hex"] = resultToHexidecimal(&results);
    IRdata["protocol_name"] = typeToString(results.decode_type, false);
    String rawCode = "";
    // Dump data
    for (uint16_t i = 1; i < results.rawlen; i++) {
      if (i % 100 == 0)
        yield(); // Preemptive yield every 100th entry to feed the WDT.
      rawCode = rawCode + (results.rawbuf[i] * RAWTICK);
      if (i < results.rawlen - 1)
        rawCode = rawCode + ","; // ',' not needed on last one
    }
    IRdata["raw"] = rawCode;
// if needed we directly resend the raw code
#  ifdef RawDirectForward
    uint16_t rawsend[results.rawlen];
    for (uint16_t i = 1; i < results.rawlen; i++) {
      if (i % 100 == 0)
        yield(); // Preemptive yield every 100th entry to feed the WDT.
      rawsend[i] = results.rawbuf[i];
    }
    irsend.sendRaw(rawsend, results.rawlen, RawFrequency);
    THEENGS_LOG_TRACE(F("raw redirected" CR));
#  endif
    irrecv.resume(); // Receive the next value
    uint64_t MQTTvalue = IRdata["value"].as<uint64_t>();
    //trc(MQTTvalue);
    if ((pubIRunknownPrtcl == false && IRdata["protocol"].as<int>() == -1)) { // don't publish unknown IR protocol
      THEENGS_LOG_NOTICE(F("--no pub unknwn prt--" CR));
    } else if (!isAduplicateSignal(MQTTvalue) && MQTTvalue != 0) { // conditions to avoid duplications of IR -->MQTT
      THEENGS_LOG_TRACE(F("Adv data IRtoMQTT" CR));
      IRdata["origin"] = subjectIRtoMQTT;
      enqueueJsonObject(IRdata);
      THEENGS_LOG_TRACE(F("Store val: %D" CR), MQTTvalue);
      storeSignalValue(MQTTvalue);
      if (repeatIRwMQTT) {
        THEENGS_LOG_TRACE(F("Pub. IR for rpt" CR));
        pubMQTT(subjectForwardMQTTtoIR, MQTTvalue);
      }
    }
  }
}

bool sendIdentifiedProtocol(const char* protocol_name, uint64_t data, const char* hex, unsigned int valueBITS, uint16_t valueRPT);

#  if jsonReceiving
void XtoIR(const char* topicOri, JsonObject& IRdata) {
  if (cmpToMainTopic(topicOri, subjectMQTTtoIR)) {
    THEENGS_LOG_TRACE(F("MQTTtoIR json" CR));
    uint64_t data = IRdata["value"];
    const char* raw = IRdata["raw"];
    const char* hex = IRdata["hex"];
    if (hex) { // we privilegiate the hex usage over the value one (less risk of error)
      THEENGS_LOG_TRACE(F("hex: %s" CR), hex);
      data = getUInt64fromHex(hex);
    }
    if (data != 0 || raw) {
      THEENGS_LOG_TRACE(F("MQTTtoIR value || raw  detected" CR));
      irrecv.disableIRIn();
      bool signalSent = false;
      const char* protocol_name = IRdata["protocol_name"];
      unsigned int valueBITS = IRdata["bits"] | 0;
      uint16_t valueRPT = IRdata["repeat"] | repeatIRwNumber;

      if (raw) {
        THEENGS_LOG_TRACE(F("Raw: %s" CR), raw);
        unsigned int s = strlen(raw);
        //number of "," value count
        int count = 0;
        for (int i = 0; i < s; i++) {
          if (raw[i] == ',') {
            count++;
          }
        }
#    ifdef IR_GC
        if (strcmp(protocol_name, "GC") == 0) { // sending GC data from https://irdb.globalcache.com
          THEENGS_LOG_TRACE(F("GC" CR));
          //buffer allocation from char datacallback
          uint16_t GC[count + 1];
          String value = "";
          int j = 0;
          for (int i = 0; i < s; i++) {
            if (raw[i] != ',') {
              value = value + String(raw[i]);
            }
            if ((raw[i] == ',') || (i == s - 1)) {
              GC[j] = value.toInt();
              value = "";
              j++;
            }
          }
          irsend.sendGC(GC, j);
          signalSent = true;
        }
#    endif
#    ifdef IR_RAW
        if (strcmp(protocol_name, "Raw") == 0) { // sending Raw data
          THEENGS_LOG_TRACE(F("Raw" CR));
          //buffer allocation from char datacallback
          uint16_t Raw[count + 1];
          String value = "";
          int j = 0;
          for (int i = 0; i < s; i++) {
            if (raw[i] != ',') {
              value = value + String(raw[i]);
            }
            if ((raw[i] == ',') || (i == s - 1)) {
              Raw[j] = value.toInt();
              value = "";
              j++;
            }
          }
          irsend.sendRaw(Raw, j, RawFrequency);
          signalSent = true;
        }
#    endif
      } else if (protocol_name && (strcmp(protocol_name, "NEC") != 0)) {
        THEENGS_LOG_TRACE(F("Using Identified Protocol: %s  bits: %d repeat: %d" CR), protocol_name, valueBITS, valueRPT);
        signalSent = sendIdentifiedProtocol(protocol_name, data, hex, valueBITS, valueRPT);
      } else {
        THEENGS_LOG_TRACE(F("Using NEC protocol" CR));
        THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
        if (valueBITS == 0)
          valueBITS = NEC_BITS;
        irsend.sendNEC(data, valueBITS, valueRPT);
        signalSent = true;
      }
      if (signalSent) { // we acknowledge the sending by publishing the value to an acknowledgement topic, for the moment even if it is a signal repetition we acknowledge also
        THEENGS_LOG_NOTICE(F("MQTTtoIR OK" CR));
        IRdata["origin"] = subjectGTWIRtoMQTT;
        enqueueJsonObject(IRdata);
      }
      irrecv.enableIRIn(); // ReStart the IR receiver (if not restarted it is not able to receive data)
    } else {
      THEENGS_LOG_ERROR(F("MQTTtoIR failed json read" CR));
    }
  }
}
#  endif

bool sendIdentifiedProtocol(const char* protocol_name, uint64_t data, const char* hex, unsigned int valueBITS, uint16_t valueRPT) {
  uint8_t dataarray[kStateSizeMax] = {0};
  bool hexValid = true;
  size_t parsedBytes = getBytesFromHex(hex, dataarray, sizeof(dataarray), &hexValid);
  for (size_t i = 0; i < parsedBytes; i++) {
    THEENGS_LOG_TRACE(F("%x"), dataarray[i]);
  }
#  ifdef IR_WHYNTER
  if (strcmp(protocol_name, "WHYNTER") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = WHYNTER_BITS;
    irsend.sendWhynter(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_LG
  if (strcmp(protocol_name, "LG") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = LG_BITS;
    irsend.sendLG(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_SONY
  if (strcmp(protocol_name, "SONY") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = SONY_20_BITS;
    irsend.sendSony(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_DISH
  if (strcmp(protocol_name, "DISH") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = DISH_BITS;
    irsend.sendDISH(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_RC5
  if (strcmp(protocol_name, "RC5") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = RC5_BITS;
    irsend.sendRC5(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_RC6
  if (strcmp(protocol_name, "RC6") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = RC6_MODE0_BITS;
    irsend.sendRC6(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_SHARP
  if (strcmp(protocol_name, "SHARP") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = SHARP_BITS;
    irsend.sendSharpRaw(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_SAMSUNG
  if (strcmp(protocol_name, "SAMSUNG") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = SAMSUNG_BITS;
    irsend.sendSAMSUNG(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_JVC
  if (strcmp(protocol_name, "JVC") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = JVC_BITS;
    irsend.sendJVC(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_PANASONIC
  if (strcmp(protocol_name, "PANASONIC") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = PANASONIC_BITS;
    irsend.sendPanasonic(PanasonicAddress, data, valueBITS, valueRPT);
    return true;
  }
#  endif

#  ifdef IR_COOLIX
  if (strcmp(protocol_name, "COOLIX") == 0) {
    THEENGS_LOG_TRACE(F("Sending %s:" CR), protocol_name);
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kCoolixBits;
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kCoolixDefaultRepeat);
    irsend.sendCOOLIX(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_RCMM
  if (strcmp(protocol_name, "RCMM") == 0) {
    THEENGS_LOG_TRACE(F("Sending %s:" CR), protocol_name);
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kRCMMBits;
    irsend.sendRCMM(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_DENON
  if (strcmp(protocol_name, "DENON") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = DENON_BITS;
    irsend.sendDenon(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_GICABLE
  if (strcmp(protocol_name, "GICABLE") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kGicableBits;
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kGicableMinRepeat);
    irsend.sendGICable(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_SHERWOOD
  if (strcmp(protocol_name, "SHERWOOD") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kSherwoodBits;
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kSherwoodMinRepeat);
    irsend.sendSherwood(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_MITSUBISHI
  if (strcmp(protocol_name, "MITSUBISHI") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kMitsubishiBits;
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kMitsubishiMinRepeat);
    irsend.sendMitsubishi(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_NIKAI
  if (strcmp(protocol_name, "NIKAI") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kNikaiBits;
    irsend.sendNikai(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_MIDEA
  if (strcmp(protocol_name, "MIDEA") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kMideaBits;
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kMideaMinRepeat);
    irsend.sendMidea(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_MAGIQUEST
  if (strcmp(protocol_name, "MAGIQUEST") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kMagiquestBits;
    irsend.sendMagiQuest(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_LASERTAG
  if (strcmp(protocol_name, "LASERTAG") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kLasertagBits;
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kLasertagMinRepeat);
    irsend.sendLasertag(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_CARRIER_AC
  if (strcmp(protocol_name, "CARRIER_AC") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kCarrierAcBits;
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kCarrierAcMinRepeat);
    irsend.sendCarrierAC(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_MITSUBISHI2
  if (strcmp(protocol_name, "MITSUBISHI2") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kMitsubishiBits;
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kMitsubishiMinRepeat);
    irsend.sendMitsubishi2(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_AIWA_RC_T501
  if (strcmp(protocol_name, "AIWA_RC_T501") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kAiwaRcT501Bits;
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kAiwaRcT501MinRepeats);
    irsend.sendAiwaRCT501(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_DAIKIN
  if (strcmp(protocol_name, "DAIKIN") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kDaikinStateLength;
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kDaikinDefaultRepeat);
    if (!validateStatePayload(protocol_name, valueBITS, sizeof(dataarray), hex, parsedBytes, hexValid))
      return false;
    irsend.sendDaikin(dataarray, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_KELVINATOR
  if (strcmp(protocol_name, "KELVINATOR") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kKelvinatorStateLength;
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kKelvinatorDefaultRepeat);
    if (!validateStatePayload(protocol_name, valueBITS, sizeof(dataarray), hex, parsedBytes, hexValid))
      return false;
    irsend.sendKelvinator(dataarray, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_MITSUBISHI_AC
  if (strcmp(protocol_name, "MITSUBISHI_AC") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kMitsubishiACStateLength;
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kMitsubishiACMinRepeat);
    if (!validateStatePayload(protocol_name, valueBITS, sizeof(dataarray), hex, parsedBytes, hexValid))
      return false;
    irsend.sendMitsubishiAC(dataarray, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_SANYO
  if (strcmp(protocol_name, "SANYOLC7461") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kSanyoLC7461Bits;
    irsend.sendSanyoLC7461(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_GREE
  if (strcmp(protocol_name, "GREE") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kGreeStateLength;
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kGreeDefaultRepeat);
    irsend.sendGree(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_ARGO
  if (strcmp(protocol_name, "ARGO") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kArgoStateLength;
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kArgoDefaultRepeat);
    if (!validateStatePayload(protocol_name, valueBITS, sizeof(dataarray), hex, parsedBytes, hexValid))
      return false;
    irsend.sendArgo(dataarray, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_TROTEC
  if (strcmp(protocol_name, "TROTEC") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kTrotecStateLength;
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kTrotecDefaultRepeat);
    if (!validateStatePayload(protocol_name, valueBITS, sizeof(dataarray), hex, parsedBytes, hexValid))
      return false;
    irsend.sendTrotec(dataarray, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_TOSHIBA_AC
  if (strcmp(protocol_name, "TOSHIBA_AC") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kToshibaACStateLength;
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kToshibaACMinRepeat);
    if (!validateStatePayload(protocol_name, valueBITS, sizeof(dataarray), hex, parsedBytes, hexValid))
      return false;
    irsend.sendToshibaAC(dataarray, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_FUJITSU_AC
  if (strcmp(protocol_name, "FUJITSU_AC") == 0) {
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kFujitsuAcMinRepeat);
    if (!validateStatePayload(protocol_name, valueBITS, sizeof(dataarray), hex, parsedBytes, hexValid))
      return false;
    irsend.sendFujitsuAC(dataarray, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_HAIER_AC
  if (strcmp(protocol_name, "HAIER_AC") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kHaierACStateLength;
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kHaierAcDefaultRepeat);
    if (!validateStatePayload(protocol_name, valueBITS, sizeof(dataarray), hex, parsedBytes, hexValid))
      return false;
    irsend.sendHaierAC(dataarray, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_HITACHI_AC
  if (strcmp(protocol_name, "HITACHI_AC") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kHitachiAcStateLength;
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kHitachiAcDefaultRepeat);
    if (!validateStatePayload(protocol_name, valueBITS, sizeof(dataarray), hex, parsedBytes, hexValid))
      return false;
    irsend.sendHitachiAC(dataarray, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_HITACHI_AC1
  if (strcmp(protocol_name, "HITACHI_AC1") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kHitachiAc1StateLength;
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kHitachiAcDefaultRepeat);
    if (!validateStatePayload(protocol_name, valueBITS, sizeof(dataarray), hex, parsedBytes, hexValid))
      return false;
    irsend.sendHitachiAC1(dataarray, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_HITACHI_AC2
  if (strcmp(protocol_name, "HITACHI_AC2") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kHitachiAc2StateLength;
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kHitachiAcDefaultRepeat);
    if (!validateStatePayload(protocol_name, valueBITS, sizeof(dataarray), hex, parsedBytes, hexValid))
      return false;
    irsend.sendHitachiAC2(dataarray, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_HAIER_AC_YRW02
  if (strcmp(protocol_name, "HAIER_AC_YRW02") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kHaierACYRW02StateLength;
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kHaierAcYrw02DefaultRepeat);
    if (!validateStatePayload(protocol_name, valueBITS, sizeof(dataarray), hex, parsedBytes, hexValid))
      return false;
    irsend.sendHaierACYRW02(dataarray, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_WHIRLPOOL_AC
  if (strcmp(protocol_name, "WHIRLPOOL_AC") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kWhirlpoolAcStateLength;
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kWhirlpoolAcDefaultRepeat);
    if (!validateStatePayload(protocol_name, valueBITS, sizeof(dataarray), hex, parsedBytes, hexValid))
      return false;
    irsend.sendWhirlpoolAC(dataarray, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_SAMSUNG_AC
  if (strcmp(protocol_name, "SAMSUNG_AC") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kSamsungAcStateLength;
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kSamsungAcDefaultRepeat);
    if (!validateStatePayload(protocol_name, valueBITS, sizeof(dataarray), hex, parsedBytes, hexValid))
      return false;
    irsend.sendSamsungAC(dataarray, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_LUTRON
  if (strcmp(protocol_name, "LUTRON") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kLutronBits;
    irsend.sendLutron(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_ELECTRA_AC
  if (strcmp(protocol_name, "ELECTRA_AC") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kElectraAcStateLength;
    if (!validateStatePayload(protocol_name, valueBITS, sizeof(dataarray), hex, parsedBytes, hexValid))
      return false;
    irsend.sendElectraAC(dataarray, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_PANASONIC_AC
  if (strcmp(protocol_name, "PANASONIC_AC") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kPanasonicAcStateLength;
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kPanasonicAcDefaultRepeat);
    if (!validateStatePayload(protocol_name, valueBITS, sizeof(dataarray), hex, parsedBytes, hexValid))
      return false;
    irsend.sendPanasonicAC(dataarray, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_PIONEER
  if (strcmp(protocol_name, "PIONEER") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kPioneerBits;
    irsend.sendPioneer(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_LG2
  if (strcmp(protocol_name, "LG2") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kLgBits;
    irsend.sendLG2(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_MWM
  if (strcmp(protocol_name, "MWM") == 0) {
    if (!validateStatePayload(protocol_name, valueBITS, sizeof(dataarray), hex, parsedBytes, hexValid))
      return false;
    irsend.sendMWM(dataarray, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_DAIKIN2
  if (strcmp(protocol_name, "DAIKIN2") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kDaikin2StateLength;
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kDaikin2DefaultRepeat);
    if (!validateStatePayload(protocol_name, valueBITS, sizeof(dataarray), hex, parsedBytes, hexValid))
      return false;
    irsend.sendDaikin2(dataarray, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_VESTEL_AC
  if (strcmp(protocol_name, "VESTEL_AC") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kVestelAcBits;
    irsend.sendVestelAc(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_SAMSUNG36
  if (strcmp(protocol_name, "SAMSUNG36") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kSamsung36Bits;
    irsend.sendSamsung36(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_TCL112AC
  if (strcmp(protocol_name, "TCL112AC") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kTcl112AcStateLength;
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kTcl112AcDefaultRepeat);
    if (!validateStatePayload(protocol_name, valueBITS, sizeof(dataarray), hex, parsedBytes, hexValid))
      return false;
    irsend.sendTcl112Ac(dataarray, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_TECO
  if (strcmp(protocol_name, "TECO") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kTecoBits;
    irsend.sendTeco(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_LEGOPF
  if (strcmp(protocol_name, "LEGOPF") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kLegoPfBits;
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kLegoPfMinRepeat);
    irsend.sendLegoPf(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_MITSUBISHIHEAVY88
  if (strcmp(protocol_name, "MITSUBISHIHEAVY88") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kMitsubishiHeavy88StateLength;
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kMitsubishiHeavy88MinRepeat);
    if (!validateStatePayload(protocol_name, valueBITS, sizeof(dataarray), hex, parsedBytes, hexValid))
      return false;
    irsend.sendMitsubishiHeavy88(dataarray, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_MITSUBISHIHEAVY152
  if (strcmp(protocol_name, "MITSUBISHIHEAVY152") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kMitsubishiHeavy152StateLength;
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kMitsubishiHeavy152MinRepeat);
    if (!validateStatePayload(protocol_name, valueBITS, sizeof(dataarray), hex, parsedBytes, hexValid))
      return false;
    irsend.sendMitsubishiHeavy152(dataarray, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_DAIKIN216
  if (strcmp(protocol_name, "DAIKIN216") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kDaikin216StateLength;
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kDaikin216DefaultRepeat);
    if (!validateStatePayload(protocol_name, valueBITS, sizeof(dataarray), hex, parsedBytes, hexValid))
      return false;
    irsend.sendDaikin216(dataarray, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_SHARP_AC
  if (strcmp(protocol_name, "SHARP_AC") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kSharpAcStateLength;
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kSharpAcDefaultRepeat);
    if (!validateStatePayload(protocol_name, valueBITS, sizeof(dataarray), hex, parsedBytes, hexValid))
      return false;
    irsend.sendSharpAc(dataarray, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_GOODWEATHER
  if (strcmp(protocol_name, "GOODWEATHER_AC") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kGoodweatherBits;
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kGoodweatherMinRepeat);
    irsend.sendGoodweather(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_INAX
  if (strcmp(protocol_name, "INAX") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kInaxBits;
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kInaxMinRepeat);
    irsend.sendInax(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_DAIKIN160
  if (strcmp(protocol_name, "DAIKIN160") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kDaikin160StateLength;
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kDaikin160DefaultRepeat);
    if (!validateStatePayload(protocol_name, valueBITS, sizeof(dataarray), hex, parsedBytes, hexValid))
      return false;
    irsend.sendDaikin160(dataarray, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_NEOCLIMA
  if (strcmp(protocol_name, "NEOCLIMA") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kNeoclimaStateLength;
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kNeoclimaMinRepeat);
    if (!validateStatePayload(protocol_name, valueBITS, sizeof(dataarray), hex, parsedBytes, hexValid))
      return false;
    irsend.sendNeoclima(dataarray, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_DAIKIN176
  if (strcmp(protocol_name, "DAIKIN176") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kDaikin176StateLength;
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kDaikin176DefaultRepeat);
    if (!validateStatePayload(protocol_name, valueBITS, sizeof(dataarray), hex, parsedBytes, hexValid))
      return false;
    irsend.sendDaikin176(dataarray, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_DAIKIN128
  if (strcmp(protocol_name, "DAIKIN128") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kDaikin128StateLength;
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kDaikin128DefaultRepeat);
    if (!validateStatePayload(protocol_name, valueBITS, sizeof(dataarray), hex, parsedBytes, hexValid))
      return false;
    irsend.sendDaikin128(dataarray, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_AMCOR
  if (strcmp(protocol_name, "AMCOR") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kAmcorStateLength;
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kAmcorDefaultRepeat);
    if (!validateStatePayload(protocol_name, valueBITS, sizeof(dataarray), hex, parsedBytes, hexValid))
      return false;
    irsend.sendAmcor(dataarray, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_DAIKIN152
  if (strcmp(protocol_name, "DAIKIN152") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kDaikin152StateLength;
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kDaikin152DefaultRepeat);
    if (!validateStatePayload(protocol_name, valueBITS, sizeof(dataarray), hex, parsedBytes, hexValid))
      return false;
    irsend.sendDaikin152(dataarray, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_MITSUBISHI136
  if (strcmp(protocol_name, "MITSUBISHI136") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kMitsubishi136StateLength;
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kMitsubishi136MinRepeat);
    if (!validateStatePayload(protocol_name, valueBITS, sizeof(dataarray), hex, parsedBytes, hexValid))
      return false;
    irsend.sendMitsubishi136(dataarray, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_MITSUBISHI112
  if (strcmp(protocol_name, "MITSUBISHI112") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kMitsubishi112StateLength;
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kMitsubishi112MinRepeat);
    if (!validateStatePayload(protocol_name, valueBITS, sizeof(dataarray), hex, parsedBytes, hexValid))
      return false;
    irsend.sendMitsubishi112(dataarray, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_HITACHI_AC424
  if (strcmp(protocol_name, "HITACHI_AC424") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kHitachiAc424StateLength;
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kHitachiAcDefaultRepeat);
    if (!validateStatePayload(protocol_name, valueBITS, sizeof(dataarray), hex, parsedBytes, hexValid))
      return false;
    irsend.sendHitachiAc424(dataarray, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_SONY_38K
  if (strcmp(protocol_name, "SONY_38K") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, (uint16_t)(kSonyMinRepeat + 1));
    if (valueBITS == 0)
      valueBITS = kSony20Bits;
    irsend.sendSony38(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_EPSON
  if (strcmp(protocol_name, "EPSON") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kEpsonMinRepeat);
    if (valueBITS == 0)
      valueBITS = kEpsonBits;
    irsend.sendEpson(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_SYMPHONY
  if (strcmp(protocol_name, "SYMPHONY") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kSymphonyDefaultRepeat);
    if (valueBITS == 0)
      valueBITS = kSymphonyBits;
    irsend.sendSymphony(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_HITACHI_AC3
  if (strcmp(protocol_name, "HITACHI_AC3") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kHitachiAcDefaultRepeat);
    if (valueBITS == 0)
      THEENGS_LOG_ERROR(F("For this protocol you should have a BIT number as there is no default one defined" CR));
    if (!validateStatePayload(protocol_name, valueBITS, sizeof(dataarray), hex, parsedBytes, hexValid))
      return false;
    irsend.sendHitachiAc3(dataarray, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_DAIKIN64
  if (strcmp(protocol_name, "DAIKIN64") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kDaikin64DefaultRepeat);
    if (valueBITS == 0)
      valueBITS = kDaikin64Bits;
    irsend.sendDaikin64(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_AIRWELL
  if (strcmp(protocol_name, "AIRWELL") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kAirwellMinRepeats);
    if (valueBITS == 0)
      valueBITS = kAirwellBits;
    irsend.sendAirwell(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_DELONGHI_AC
  if (strcmp(protocol_name, "DELONGHI_AC") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kDelonghiAcDefaultRepeat);
    if (valueBITS == 0)
      valueBITS = kDelonghiAcBits;
    irsend.sendDelonghiAc(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_DOSHISHA
  if (strcmp(protocol_name, "DOSHISHA") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kDoshishaBits;
    irsend.sendDoshisha(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_CARRIER_AC40
  if (strcmp(protocol_name, "CARRIER_AC40") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kCarrierAc40MinRepeat);
    if (valueBITS == 0)
      valueBITS = kCarrierAc40Bits;
    irsend.sendCarrierAC40(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_CARRIER_AC64
  if (strcmp(protocol_name, "CARRIER_AC64") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kCarrierAc64MinRepeat);
    if (valueBITS == 0)
      valueBITS = kCarrierAc64Bits;
    irsend.sendCarrierAC64(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_HITACHI_AC344
  if (strcmp(protocol_name, "HITACHI_AC344") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kHitachiAc344StateLength;
    if (!validateStatePayload(protocol_name, valueBITS, sizeof(dataarray), hex, parsedBytes, hexValid))
      return false;
    irsend.sendHitachiAc344(dataarray, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_CORONA_AC
  if (strcmp(protocol_name, "CORONA_AC") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kCoronaAcStateLength;
    if (!validateStatePayload(protocol_name, valueBITS, sizeof(dataarray), hex, parsedBytes, hexValid))
      return false;
    irsend.sendCoronaAc(dataarray, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_MIDEA24
  if (strcmp(protocol_name, "MIDEA24") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kMidea24MinRepeat);
    if (valueBITS == 0)
      valueBITS = kMidea24Bits;
    irsend.sendMidea24(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_ZEPEAL
  if (strcmp(protocol_name, "EPEAL") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kZepealMinRepeat);
    if (valueBITS == 0)
      valueBITS = kZepealBits;
    irsend.sendZepeal(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_SANYO_AC
  if (strcmp(protocol_name, "SANYO_AC") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kSanyoAcStateLength;
    if (!validateStatePayload(protocol_name, valueBITS, sizeof(dataarray), hex, parsedBytes, hexValid))
      return false;
    irsend.sendSanyoAc(dataarray, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_VOLTAS
  if (strcmp(protocol_name, "VOLTAS") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kVoltasStateLength;
    if (!validateStatePayload(protocol_name, valueBITS, sizeof(dataarray), hex, parsedBytes, hexValid))
      return false;
    irsend.sendVoltas(dataarray, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_METZ
  if (strcmp(protocol_name, "METZ") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kMetzMinRepeat);
    if (valueBITS == 0)
      valueBITS = kMetzBits;
    irsend.sendMetz(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_TRANSCOLD
  if (strcmp(protocol_name, "TRANSCOLD") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kTranscoldDefaultRepeat);
    if (valueBITS == 0)
      valueBITS = kTranscoldBits;
    irsend.sendTranscold(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_TECHNIBEL_AC
  if (strcmp(protocol_name, "TECHNIBELAC") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kTechnibelAcDefaultRepeat);
    if (valueBITS == 0)
      valueBITS = kTechnibelAcBits;
    irsend.sendTechnibelAc(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_MIRAGE
  if (strcmp(protocol_name, "MIRAGE") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kMirageMinRepeat);
    if (valueBITS == 0)
      valueBITS = kMirageStateLength;
    if (!validateStatePayload(protocol_name, valueBITS, sizeof(dataarray), hex, parsedBytes, hexValid))
      return false;
    irsend.sendMirage(dataarray, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_ELITESCREENS
  if (strcmp(protocol_name, "ELITESCREENS") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kEliteScreensDefaultRepeat);
    if (valueBITS == 0)
      valueBITS = kEliteScreensBits;
    irsend.sendElitescreens(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_PANASONIC_AC32
  if (strcmp(protocol_name, "PANASONIC_AC32") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kPioneerBits;
    irsend.sendPanasonicAC32(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_MILESTAG2
  if (strcmp(protocol_name, "MILESTAG2") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueRPT == repeatIRwNumber)
      valueRPT = std::max(valueRPT, kMilesMinRepeat);
    if (valueBITS == 0)
      valueBITS = kMilesTag2ShotBits;
    irsend.sendMilestag2(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_ECOCLIM
  if (strcmp(protocol_name, "ECOCLIM") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kEcoclimBits;
    irsend.sendEcoclim(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_XMP
  if (strcmp(protocol_name, "XMP") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kXmpBits;
    irsend.sendXmp(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_KELON168
  if (strcmp(protocol_name, "KELON168") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kKelon168StateLength;
    if (!validateStatePayload(protocol_name, valueBITS, sizeof(dataarray), hex, parsedBytes, hexValid))
      return false;
    irsend.sendKelon168(dataarray, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_TEKNOPOINT
  if (strcmp(protocol_name, "TEKNOPOINT") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kTeknopointStateLength;
    if (!validateStatePayload(protocol_name, valueBITS, sizeof(dataarray), hex, parsedBytes, hexValid))
      return false;
    irsend.sendTeknopoint(dataarray, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_HAIER_AC176
  if (strcmp(protocol_name, "HAIER_AC176") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kHaierAC176StateLength;
    if (!validateStatePayload(protocol_name, valueBITS, sizeof(dataarray), hex, parsedBytes, hexValid))
      return false;
    irsend.sendHaierAC176(dataarray, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_BOSE
  if (strcmp(protocol_name, "BOSE") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kBoseBits;
    irsend.sendBose(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_SANYO_AC88
  if (strcmp(protocol_name, "SANYO_AC88") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kSanyoAc88StateLength;
    if (!validateStatePayload(protocol_name, valueBITS, sizeof(dataarray), hex, parsedBytes, hexValid))
      return false;
    irsend.sendSanyoAc88(dataarray, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_TROTEC_3550
  if (strcmp(protocol_name, "TROTEC_3550") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kTrotecStateLength;
    if (!validateStatePayload(protocol_name, valueBITS, sizeof(dataarray), hex, parsedBytes, hexValid))
      return false;
    irsend.sendTrotec3550(dataarray, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_ARRIS
  if (strcmp(protocol_name, "ARRIS") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kArrisBits;
    irsend.sendArris(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_RHOSS
  if (strcmp(protocol_name, "RHOSS") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kRhossStateLength;
    if (!validateStatePayload(protocol_name, valueBITS, sizeof(dataarray), hex, parsedBytes, hexValid))
      return false;
    irsend.sendRhoss(dataarray, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_AIRTON
  if (strcmp(protocol_name, "AIRTON") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kAirtonBits;
    irsend.sendAirton(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_COOLIX48
  if (strcmp(protocol_name, "COOLIX48") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kCoolix48Bits;
    irsend.sendCoolix48(data, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_HITACHI_AC264
  if (strcmp(protocol_name, "HITACHI_AC264") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kHitachiAc264StateLength;
    if (!validateStatePayload(protocol_name, valueBITS, sizeof(dataarray), hex, parsedBytes, hexValid))
      return false;
    irsend.sendHitachiAc264(dataarray, valueBITS, valueRPT);
    return true;
  }
#  endif
#  ifdef IR_HITACHI_AC296
  if (strcmp(protocol_name, "HITACHI_AC296") == 0) {
    THEENGS_LOG_NOTICE(F("Sending IR signal with %s" CR), protocol_name);
    if (valueBITS == 0)
      valueBITS = kHitachiAc296StateLength;
    if (!validateStatePayload(protocol_name, valueBITS, sizeof(dataarray), hex, parsedBytes, hexValid))
      return false;
    irsend.sendHitachiAc296(dataarray, valueBITS, valueRPT);
    return true;
  }
#  endif
  THEENGS_LOG_WARNING(F("Unknown IR protocol" CR));
  return false;
}
#endif
