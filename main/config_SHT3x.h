/*
  Theengs OpenMQTTGateway - We Unite Sensors in One Open-Source Interface

  Configuration of the SHT3x (SHT30 / SHT31 / SHT35) climate addon.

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
#ifndef config_SHT3x_h
#define config_SHT3x_h

extern void setupZsensorSHT3x();
extern void MeasureSHT3xTempHum();

#ifndef SHT3x_always
#  define SHT3x_always true // send every reading even if unchanged
#endif
#ifndef TimeBetweenReadingSHT3x
#  define TimeBetweenReadingSHT3x 30000 // ms between readings
#endif

#define SHT3xTOPIC "/CLIMAtoMQTT/sht3x"

#ifndef SHT3x_I2C_ADDR
#  define SHT3x_I2C_ADDR 0x44 // ADDR pin low/floating (0x45 if ADDR high)
#endif

#if defined(ESP32)
#  ifndef SHT3x_I2C_SDA
#    define SHT3x_I2C_SDA 21 // ESP32 default I2C SDA (free when a CC1101 uses SPI 5/18/19/23, GDO0 12, GDO2 27)
#  endif
#  ifndef SHT3x_I2C_SCL
#    define SHT3x_I2C_SCL 22 // ESP32 default I2C SCL
#  endif
#endif

#endif
