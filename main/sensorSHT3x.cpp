/*
  Theengs OpenMQTTGateway - We Unite Sensors in One Open-Source Interface

   This is the SHT3x Climate Addon:
   - Measures Temperature, Humidity
   - Generates Values for: Temperature in degrees C and F, Humidity in %
   - Required Hardware Module: Sensirion SHT30 / SHT31 / SHT35 (I2C)
   - Required Library: none (plain Wire: single shot, high repeatability, no clock stretching,
     Sensirion CRC-8 checked on both words)

   Connection Schemata:
   --------------------

   SHT3x ------> ESP32 / ESP8266
   ===============================
   Vcc ---------> 3v3
   GND ---------> GND
   SCL ---------> 22 / D1
   SDA ---------> 21 / D2
   ADDR --------> GND or open (0x44), 3v3 (0x45, set SHT3x_I2C_ADDR)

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

#ifdef ZsensorSHT3x
#  include <stdint.h>

#  include "TheengsCommon.h"
#  include "Wire.h"
#  include "config_SHT3x.h"

unsigned long timeSHT3x = 0;
static uint8_t sht3xFailures = 0; // consecutive failed reads; after 10 the sensor is re-probed only every 10 minutes

static uint8_t sht3xCrc(const uint8_t* data, int len) {
  uint8_t crc = 0xFF;
  for (int i = 0; i < len; i++) {
    crc ^= data[i];
    for (int b = 0; b < 8; b++) crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x31) : (uint8_t)(crc << 1);
  }
  return crc;
}

static bool sht3xCommand(uint16_t cmd) {
  Wire.beginTransmission(SHT3x_I2C_ADDR);
  Wire.write((uint8_t)(cmd >> 8));
  Wire.write((uint8_t)(cmd & 0xFF));
  return Wire.endTransmission() == 0;
}

static bool sht3xRead(float& tempc, float& hum) {
  if (!sht3xCommand(0x2400)) return false; // single shot, high repeatability, no clock stretching
  delay(20); // max conversion time 15.5 ms
  if (Wire.requestFrom((uint8_t)SHT3x_I2C_ADDR, (uint8_t)6) != 6) return false;
  uint8_t d[6];
  for (int i = 0; i < 6; i++) d[i] = Wire.read();
  if (sht3xCrc(d, 2) != d[2] || sht3xCrc(d + 3, 2) != d[5]) {
    THEENGS_LOG_ERROR(F("SHT3x CRC error" CR));
    return false;
  }
  uint16_t rawT = ((uint16_t)d[0] << 8) | d[1];
  uint16_t rawH = ((uint16_t)d[3] << 8) | d[4];
  tempc = -45.0f + 175.0f * (float)rawT / 65535.0f;
  hum = 100.0f * (float)rawH / 65535.0f;
  return true;
}

void setupZsensorSHT3x() {
  delay(10);
#  if defined(ESP32)
  Wire.begin(SHT3x_I2C_SDA, SHT3x_I2C_SCL);
#  else
  Wire.begin();
#  endif
  sht3xCommand(0x30A2); // soft reset
  delay(5);
  float t, h;
  bool found = sht3xRead(t, h);
  if (found) {
    THEENGS_LOG_NOTICE(F("SHT3x found at 0x%x" CR), SHT3x_I2C_ADDR);
  } else {
    THEENGS_LOG_ERROR(F("SHT3x not found / not answering at 0x%x" CR), SHT3x_I2C_ADDR);
  }
}

void MeasureSHT3xTempHum() {
  unsigned long interval = (sht3xFailures >= 10) ? 600000UL : (unsigned long)TimeBetweenReadingSHT3x;
  if (millis() - timeSHT3x > interval) {
    timeSHT3x = millis();
    static float persisted_t = NAN; // last published values (rounded to 0.1)
    static float persisted_h = NAN;
    float t, h;
    if (!sht3xRead(t, h)) {
      if (sht3xFailures < 255) sht3xFailures++;
      THEENGS_LOG_ERROR(F("Failed to read from SHT3x! (%d in a row)" CR), sht3xFailures);
      return;
    }
    sht3xFailures = 0;
    StaticJsonDocument<JSON_MSG_BUFFER> SHT3xdataBuffer;
    JsonObject SHT3xdata = SHT3xdataBuffer.to<JsonObject>();
    // compare and publish the rounded values; divide by a double so ArduinoJson prints e.g. 21.4, not 21.39999962
    float rt = round(t * 10.0f) / 10.0f;
    float rh = round(h * 10.0f) / 10.0f;
    if (rt != persisted_t || SHT3x_always) {
      SHT3xdata["tempc"] = round(t * 10.0f) / 10.0;
      SHT3xdata["tempf"] = round(convertTemp_CtoF(t) * 10.0f) / 10.0;
      persisted_t = rt;
    }
    if (rh != persisted_h || SHT3x_always) {
      SHT3xdata["hum"] = round(h * 10.0f) / 10.0;
      persisted_h = rh;
    }
    if (SHT3xdata.size() == 0) return; // nothing changed
    SHT3xdata["origin"] = SHT3xTOPIC;
    enqueueJsonObject(SHT3xdata);
  }
}
#endif
