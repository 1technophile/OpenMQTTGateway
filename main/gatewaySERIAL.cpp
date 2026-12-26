/*  
  Theengs OpenMQTTGateway - We Unite Sensors in One Open-Source Interface

   Act as a wifi or ethernet gateway between your SERIAL device and a MQTT broker 
   Send and receiving command by MQTT
 
  This gateway enables to:
 - receive MQTT data from a topic and send SERIAL signal corresponding to the received MQTT data
 - publish MQTT data to a different topic related to received SERIAL signal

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

#ifdef ZgatewaySERIAL
#  include "TheengsCommon.h"
#  include "config_SERIAL.h"

#  ifndef SERIAL_UART // software serial mode
#    include <SoftwareSerial.h>
SoftwareSerial SERIALSoftSerial(SERIAL_RX_GPIO, SERIAL_TX_GPIO); // RX, TX
#  endif

#  ifdef ESP32
SemaphoreHandle_t serialSemaphore = NULL;
const TickType_t semaphoreTimeout = pdMS_TO_TICKS(1000); // 1 second timeout
#    undef SEMAPHORE_SERIAL
#    undef SEMAPHORE_SERIAL_GIVE
#    define SEMAPHORE_SERIAL      xSemaphoreTake(serialSemaphore, semaphoreTimeout) == pdTRUE
#    define SEMAPHORE_SERIAL_GIVE xSemaphoreGive(serialSemaphore)
#  else
#    undef SEMAPHORE_SERIAL
#    undef SEMAPHORE_SERIAL_GIVE
#    define SEMAPHORE_SERIAL true
#    define SEMAPHORE_SERIAL_GIVE
#  endif

extern void receivingDATA(const char* topicOri, const char* datacallback);

// use pointer to stream class for serial communication to make code
// compatible with both softwareSerial as hardwareSerial.
Stream* SERIALStream = NULL;
//unsigned long msgCount = 0;

bool receiverReady = false;
unsigned long lastHeartbeatReceived = 0;
unsigned long lastHeartbeatAckReceived = 0;
unsigned long lastHeartbeatSent = 0;
unsigned long lastHeartbeatAckReceivedCheck = 0;
const unsigned long heartbeatTimeout = 15000; // 15 seconds timeout for ack
const unsigned long heartbeatAckCheckInterval = 5000; // Check for ack every 5 seconds
const unsigned long maxHeartbeatInterval = 60000; // Maximum interval of 1 minute
unsigned long heartbeatInterval = 5000; // 5 seconds
bool isOverflow = false;

static void sendHeartbeat();
static void sendHeartbeatAck();
static void handleHeartbeat();

void setupSERIAL() {
//Initalize serial port
#  ifdef SERIAL_UART // Hardware serial
#    if SERIAL_UART == 0 // init UART0
  Serial.end(); // stop if already initialized
#      ifdef ESP32
  Serial.begin(SERIALBaud, SERIAL_CONFIG, SERIAL_RX_GPIO, SERIAL_TX_GPIO);
#      else
  Serial.begin(SERIALBaud, SERIAL_CONFIG);
#      endif
#      if defined(ESP8266) && defined(SERIAL_UART0_SWAP)
  Serial.swap(); // swap UART0 ports from (GPIO1,GPIO3) to (GPIO15,GPIO13)
#      endif
  SERIALStream = &Serial;
  THEENGS_LOG_NOTICE(F("SERIAL HW UART0" CR));

#    elif SERIAL_UART == 1 // init UART1
  Serial1.end(); // stop if already initialized
#      ifdef ESP32
  Serial1.begin(SERIALBaud, SERIAL_CONFIG, SERIAL_RX_GPIO, SERIAL_TX_GPIO);
#      else
  Serial1.begin(SERIALBaud, SERIAL_CONFIG);
#      endif
  SERIALStream = &Serial1;
  THEENGS_LOG_NOTICE(F("SERIAL HW UART1" CR));

#    elif SERIAL_UART == 2 // init UART2
  Serial2.end(); // stop if already initialized
#      ifdef ESP32
  Serial2.begin(SERIALBaud, SERIAL_CONFIG, SERIAL_RX_GPIO, SERIAL_TX_GPIO);
#      else
  Serial2.begin(SERIALBaud, SERIAL_CONFIG);
#      endif
  SERIALStream = &Serial2;
  THEENGS_LOG_NOTICE(F("SERIAL HW UART2" CR));

#    elif SERIAL_UART == 3 // init UART3
  Serial3.end(); // stop if already initialized
  Serial3.begin(SERIALBaud, SERIAL_CONFIG);
  SERIALStream = &Serial3;
  THEENGS_LOG_NOTICE(F("SERIAL HW UART3" CR));
#    endif

#  else // Software serial
  // define pin modes for RX, TX:
  pinMode(SERIAL_RX_GPIO, INPUT);
  pinMode(SERIAL_TX_GPIO, OUTPUT);
  SERIALSoftSerial.begin(SERIALBaud);
  SERIALStream = &SERIALSoftSerial; // get stream of serial

  THEENGS_LOG_NOTICE(F("SERIAL_RX_GPIO: %d" CR), SERIAL_RX_GPIO);
  THEENGS_LOG_NOTICE(F("SERIAL_TX_GPIO: %d" CR), SERIAL_TX_GPIO);
#  endif

#  ifdef ESP32
  serialSemaphore = xSemaphoreCreateMutex();
  if (serialSemaphore == NULL) {
    THEENGS_LOG_ERROR(F("Failed to create serialSemaphore" CR));
  }
#  endif

  // Flush all bytes in the "link" serial port buffer
  while (SERIALStream->available() > 0)
    SERIALStream->read();

  THEENGS_LOG_NOTICE(F("SERIALBaud: %d" CR), SERIALBaud);
  THEENGS_LOG_TRACE(F("gatewaySERIAL setup done" CR));
}

#  if SERIALtoMQTTmode == 0 // Convert received data to single MQTT topic
void SERIALtoX() {
  // Send all SERIAL output (up to SERIALInPost char revieved) as MQTT message
  //This function is Blocking, but there should only ever be a few bytes, usually an ACK or a NACK.
  if (SERIALStream->available()) {
    THEENGS_LOG_TRACE(F("SERIALtoMQTT" CR));
    static char SERIALdata[MAX_INPUT];
    static unsigned int input_pos = 0;
    char inChar = 0;
    unsigned long lastReadTime = millis();
    const unsigned long serialReadTimeout = 100; // ms idle timeout between bytes
    do {
      if (SERIALStream->available()) {
        inChar = SERIALStream->read();
        SERIALdata[input_pos] = inChar;
        input_pos++;
        lastReadTime = millis();
      } else if (millis() - lastReadTime >= serialReadTimeout) {
        THEENGS_LOG_WARNING(F("SERIAL read timeout" CR));
        break;
      } else {
        delay(1);
      }
    } while (inChar != SERIALInPost && input_pos < MAX_INPUT - 1);
    SERIALdata[input_pos] = '\0';

    const size_t prefixLen = sizeof(SERIALPre) - 1;
    char* output = (input_pos >= prefixLen && prefixLen < MAX_INPUT) ? (SERIALdata + prefixLen) : SERIALdata;
    input_pos = 0;
    THEENGS_LOG_NOTICE(F("SERIAL data: %s" CR), output);
    pub(subjectSERIALtoMQTT, output);
  }
}

#  elif SERIALtoMQTTmode == 1 // Convert received JSON data to one or multiple MQTT topics
void sendHeartbeat() {
  if (SEMAPHORE_SERIAL) {
    SERIALStream->print(SERIALPre);
    SERIALStream->print("{\"type\":\"heartbeat\"}");
    SERIALStream->print(SERIALPost);
    SERIALStream->flush();
    THEENGS_LOG_NOTICE(F("Sent Serial heartbeat" CR));
    SEMAPHORE_SERIAL_GIVE;
  } else {
    THEENGS_LOG_ERROR(F("Failed to take serialSemaphore" CR));
  }
}

void sendHeartbeatAck() {
  if (SEMAPHORE_SERIAL) {
    SERIALStream->print(SERIALPre);
    SERIALStream->print("{\"type\":\"heartbeat_ack\"}");
    SERIALStream->print(SERIALPost);
    SERIALStream->flush();
    THEENGS_LOG_NOTICE(F("Sent heartbeat ack" CR));
    SEMAPHORE_SERIAL_GIVE;
  } else {
    THEENGS_LOG_ERROR(F("Failed to take serialSemaphore" CR));
  }
}

void SERIALtoX() {
  static String buffer = ""; // Static buffer to store incomplete messages
  unsigned long currentTime = millis();

#    ifdef SENDER_SERIAL_HEARTBEAT
  // Check if it's time to send a heartbeat and we're not in overflow
  if (!isOverflow && currentTime - lastHeartbeatSent > heartbeatInterval) {
    sendHeartbeat();
    lastHeartbeatSent = currentTime;
  }
  if (currentTime - lastHeartbeatAckReceivedCheck > heartbeatAckCheckInterval) {
    lastHeartbeatAckReceivedCheck = currentTime;
    // Check if we received an ack for the last heartbeat
    if (currentTime - lastHeartbeatAckReceived > heartbeatTimeout) {
      // No ack received, increase the interval (with a maximum limit)
      unsigned long newHeartbeatInterval = heartbeatInterval * 1.25;
      heartbeatInterval = min(newHeartbeatInterval, maxHeartbeatInterval);
      THEENGS_LOG_WARNING(F("No heartbeat ack received. Increasing interval to %lu ms" CR), heartbeatInterval);
      receiverReady = false;
    } else {
      // Ack received, reset the interval
      heartbeatInterval = 5000;
    }
  }
#    else
  receiverReady = true;
#    endif
  while (SERIALStream->available()) {
    unsigned long now = millis();
    char c = SERIALStream->read();
    buffer += c;

    // Check if we have a complete message
    if (buffer.startsWith(SERIALPre) && buffer.endsWith(SERIALPost)) {
      isOverflow = false;
      // Remove prefix and postfix
      String jsonString = buffer.substring(strlen(SERIALPre), buffer.length() - strlen(SERIALPost));

      // Allocate the JSON document
      StaticJsonDocument<JSON_MSG_BUFFER> SERIALBuffer;
      JsonObject SERIALdata = SERIALBuffer.to<JsonObject>();

      // Deserialize the JSON string
      DeserializationError err = deserializeJson(SERIALBuffer, jsonString);

      if (err == DeserializationError::Ok) {
        // Check if this is a heartbeat message
        const char* msgType = SERIALdata["type"].as<const char*>();
        if (msgType != nullptr && strcmp(msgType, "heartbeat") == 0) {
          handleHeartbeat();
        } else if (msgType != nullptr && strcmp(msgType, "heartbeat_ack") == 0) {
          lastHeartbeatAckReceived = now;
          receiverReady = true;
          THEENGS_LOG_NOTICE(F("Heartbeat ack received" CR));
        } else {
          // Process normal messages
          THEENGS_LOG_NOTICE(F("SERIAL msg received: %s" CR), jsonString.c_str());
#    if jsonPublishing
          if (SERIALdata.containsKey("target")) {
            receivingDATA("", jsonString.c_str());
          } else {
            // send as json
            if (SERIALdata.containsKey("origin") || SERIALdata.containsKey("topic")) {
#      ifdef SecondaryModule
              // We need to assign the discovery message to the primary module instead of the secondary module
              if (SERIALdata.containsKey("device") && SERIALdata["device"].containsKey("via_device")) {
                SERIALdata["device"]["via_device"] = gateway_name;
              }
#      endif
              enqueueJsonObject(SERIALdata);
            } else {
              SERIALdata["origin"] = subjectSERIALtoMQTT;
              enqueueJsonObject(SERIALdata);
            }
          }
#    endif
#    if simplePublishing
          // send as MQTT topics
          char topic[mqtt_topic_max_size + 1] = subjectSERIALtoMQTT;
          sendMQTTfromNestedJson(SERIALBuffer.as<JsonVariant>(), topic, 0, SERIALmaxJSONlevel);
#    endif
        }
      } else {
        // Print error to serial log
        THEENGS_LOG_ERROR(F("Error in SERIALJSONtoMQTT, deserializeJson() returned %s" CR), err.c_str());
      }

      // Clear the buffer for the next message
      buffer = "";
    } else if (buffer.endsWith(SERIALPost)) {
      // If the buffer ends with the postfix but does not start with the prefix, clear it
      THEENGS_LOG_ERROR(F("Buffer error, clearing buffer. Partial content: %s" CR), buffer.c_str());
      buffer = "";
    } else if (buffer.length() > JSON_MSG_BUFFER) {
      // If the buffer gets too large without finding a complete message, clear it
      THEENGS_LOG_ERROR(F("Buffer overflow, clearing buffer. Partial content: %s" CR), buffer.c_str());
      buffer = "";
      isOverflow = true;
    }
  }
}

void sendMQTTfromNestedJson(JsonVariant obj, char* topic, int level, int maxLevel) {
  // recursively step through JSON data and send MQTT messages
  if (level < maxLevel && obj.is<JsonObject>()) {
    int topicLength = strlen(topic);
    // loop over fields
    for (JsonPair pair : obj.as<JsonObject>()) {
      // check if new key still fits in topic cstring
      const char* key = pair.key().c_str();
      THEENGS_LOG_TRACE(F("level=%d, key='%s'" CR), level, pair.key().c_str());
      if (topicLength + 2 + strlen(key) <= mqtt_topic_max_size) {
        // add new level to existing topic cstring
        topic[topicLength] = '/'; // add slash
        topic[topicLength + 1] = '\0'; // terminate
        strncat(topic + topicLength, key, mqtt_topic_max_size - topicLength - 2);

        // step recursively into next level
        sendMQTTfromNestedJson(pair.value(), topic, level + 1, maxLevel);

        // restore topic
        topic[topicLength] = '\0';
      } else {
        THEENGS_LOG_ERROR(F("Nested key '%s' at level %d does not fit within max topic length of %d, skipping"),
                          key, level, mqtt_topic_max_size);
      }
    }

  } else {
    // output value at current json level
    char output[MAX_INPUT + 1];
    serializeJson(obj, output, MAX_INPUT);
    THEENGS_LOG_NOTICE(F("level=%d, topic=%s, value: %s\n"), level, topic, output);

    // send MQTT message
    pub(topic, &output[0]);
  }
}
#  endif

bool XtoSERIAL(const char* topicOri, JsonObject& SERIALdata) {
  bool res = false;
  if (SEMAPHORE_SERIAL) {
    if (receiverReady && (cmpToMainTopic(topicOri, subjectMQTTtoSERIAL) ||
                          (SYSConfig.serial && SERIALdata.containsKey("origin") && SERIALdata["origin"].is<const char*>()) ||
                          (SYSConfig.serial && SERIALdata.containsKey("topic") && SERIALdata["topic"].is<const char*>()))) {
      THEENGS_LOG_TRACE(F("XtoSERIAL" CR));
      // Prepare the data string
      std::string data;
      if (SYSConfig.serial ||
          (SERIALdata.containsKey("origin") && SERIALdata["origin"].is<const char*>()) || // Module like BT to SERIAL
          (SERIALdata.containsKey("target") && SERIALdata["target"].is<const char*>())) { // Command to send to a specific target example MQTTtoBT through SERIAL
        //SERIALdata["msgcount"] = msgCount++;
        serializeJson(SERIALdata, data);
      } else if (SERIALdata.containsKey("value")) {
        data = SERIALdata["value"].as<std::string>();
      }

      // Send the message
      const char* prefix = SERIALdata["prefix"] | SERIALPre;
      const char* postfix = SERIALdata["postfix"] | SERIALPost;
      SERIALStream->print(prefix);
      SERIALStream->print(data.c_str());
      SERIALStream->print(postfix);
      SERIALStream->flush();

      THEENGS_LOG_NOTICE(F("[ OMG->SERIAL ] data sent: %s" CR), data.c_str());
      res = true;
      delay(100);
    }
    SEMAPHORE_SERIAL_GIVE;
  } else {
    THEENGS_LOG_ERROR(F("Failed to take serialSemaphore" CR));
  }
  return res;
}

bool isSerialReady() {
  return receiverReady;
}

// This function should be called when a heartbeat is received from the emitter
void handleHeartbeat() {
  lastHeartbeatReceived = millis();
  if (gatewayState == GatewayState::BROKER_CONNECTED) {
    sendHeartbeatAck();
  }
}
#endif