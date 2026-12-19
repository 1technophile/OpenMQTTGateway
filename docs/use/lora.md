---
title: LoRa gateway
description: "LoRa MQTT gateway for ESP32: receive long-range LoRa sensors such as the Makerfabs soil moisture sensor and publish their data to MQTT."
---
# LoRa gateway

## What is a LoRa gateway
A LoRa (Long Range) gateway is a device that facilitates communication between LoRa nodes and networks, enabling the transmission and reception of data over long distances using the LoRa modulation technique. It's designed to work with devices that utilize LoRa technology, such as the MakerFab soil and moisture sensor, devices from PricelessTookit and DIY sensors.

The primary distinction between a LoRa gateway and a LoRaWAN gateway lies in the protocol and network architecture:

LoRa gateway: Focuses solely on the physical layer, utilizing the LoRa modulation for communication. It's responsible for receiving and transmitting raw LoRa signals without concerning itself with network protocols or data handling at higher layers. Being focused solely on the physical layer, a LoRa gateway offers greater flexibility for customization and experimentation. The OpenMQTTGateway LoRa gateway receives raw LoRa signals, processes them, and publishes the data to an MQTT topic. Conversely, it can subscribe to MQTT topics and send commands to LoRa devices. This gateway is particularly useful for DIY projects, home automation enthusiasts, and scenarios where direct integration of LoRa devices with MQTT is desired.

LoRaWAN gateway: Operates at a higher layer and is part of the LoRaWAN network architecture. LoRaWAN is a protocol specification built on top of the LoRa technology, providing features like adaptive data rate, encryption, and multi-channel/multi-modulation. A LoRaWAN gateway handles the data from multiple LoRa nodes, forwards it to a centralized network server, which then manages the data and communicates back to the nodes.

In essence, while both gateways utilize LoRa technology for communication, a LoRaWAN gateway is more sophisticated, offering advanced features and integration with the LoRaWAN network infrastructure. The LoRa gateway, with its simpler architecture, is ideal for small networks of nodes, offering easier setup and configuration, making it an interesting choice for users keen on experimenting with LoRa technology.

### Heltec WiFi LoRa 32 V4

Use the `heltec-wifi-lora-32-v4` environment for the Heltec V4.3/KCT8103L board. It
uses the onboard SX1262 through RadioLib and controls the KCT8103L RF front end
and the onboard OLED power rail. The profile defaults to 868 MHz, spreading
factor 7, 125 kHz bandwidth, coding rate 4/5, preamble length 8, sync word
`0x12`, CRC enabled, and 14 dBm requested board output.
RX boosted gain is disabled by default. Initialization enables DIO2 RF-switch
control, configures the 1.8 V TCXO and 140 mA chip current limit, and applies
Heltec's mandatory RX register workaround. The external LNA remains enabled;
the workaround is not the optional RX boosted-gain setting.
V4.2/GC1109 and V4 R8 are not supported by this profile.

The MQTT topics and payload formats described below are the same for the V4
profile and existing SX127x profiles.

## Configuring the LoRa gateway

Configure the radio in the WebUI or send a partial update to the MQTT
configuration topic. Both accept frequencies in whole Hz, including custom
channels such as 869525000. Use integer values for numeric settings.

| Setting | SX127x | Heltec V4.3 (SX1262) |
| --- | --- | --- |
| `frequency` (Hz) | 137000000–1020000000 | 863000000–928000000 |
| `txpower` (dBm) | Clamped to 2–20 (PA_BOOST) | 4–28 at the board connector, default 14 |
| `spreadingfactor` | 7–12 | 5–12 |
| `codingrate` | 5–8 | 5–8 |
| `preamblelength` | 6–65535 | 6–65535 |

The V4.3 profile accounts for the KCT8103L amplifier when setting SX1262
output power. Supported V4.3 `signalbandwidth` values in Hz are 7800, 10400,
15500, 15600, 20800, 31250, 41700, 62500, 125000, 250000 and 500000.
The values 15500 and 15600 select the same bandwidth.

Use a hexadecimal string such as `"0x12"` for `syncword`. For compatibility,
the gateway also reads the digits of a JSON integer as hexadecimal, so
`18` means `0x18`. Use JSON booleans for `enablecrc`, `invertiq` and `onlyknown`.

The gateway checks the payload before applying settings from a transmit
command. If saving fails, it reports an error and attempts to restore the
previous radio settings.

Always comply with the transmit-power and duty-cycle limits for your region.

`rxboostedgain` is an SX1262-only boolean, controlled by the WebUI checkbox or
MQTT. It trades higher receiver current consumption for boosted internal RX
gain without changing TX power. It is included in LoRa state and persisted
with `save`; old saved configurations without this field load it as `false`.

Enable and save it using the existing configuration topic:

```bash
mosquitto_pub -t home/OpenMQTTGateway/commands/MQTTtoLORA/config -m '{"rxboostedgain":true,"save":true}'
```

Disable it with `{"rxboostedgain":false,"save":true}` on the same topic.
`{"load":true}` restores saved settings; `{"init":true}` restores runtime
defaults, including disabled boost. Add `"save":true` to persist those defaults.
`{"erase":true}` removes the saved configuration without changing runtime
settings. Existing SX127x profiles retain their original ranges and do not
expose this field.

With the WebUI:
![LoRa configuration page](../img/OpenMQTTGateway_LORA_Configuration.png)

With MQTT commands:
`mosquitto_pub -t home/OpenMQTTGateway/commands/MQTTtoLORA/config -m '{"frequency":"433000000","save":true}'`

## Receiving data from LoRa signal

Subscribe to all the messages with mosquitto or open your MQTT client software:

`    sudo mosquitto_sub -t +/# -v`

Generate your LoRa signals by using another LoRa module, you can flash the sender program from [this example](../../examples/LoraTemperature/) to an ESP32 LoRa board, this sample node will generate a LoRa signal containing the ESP32 internal temperature. 

Once one board flashed with OMG and the other with the sender program you should receive regular packets into `home/OpenMQTTGateway_ESP32_LORA_TEST/LORAtoMQTT/AABBCCDDEEFF` like below:

```json
{"id":"AA:BB:CC:DD:EE:FF","rssi":-16,"snr":9.25,"pferror":-3598,"packetSize":9,"tempc":"55.3"}
{"id":"AA:BB:CC:DD:EE:FF","rssi":-26,"snr":9,"pferror":-3598,"packetSize":9,"tempc":"55.4"}
{"id":"AA:BB:CC:DD:EE:FF","rssi":-16,"snr":9.5,"pferror":-3581,"packetSize":9,"tempc":"57"}
```

![LoRa board receiving data](../img/OpenMQTTgateway_ESP32_LORA_MSG.png)

Messages that contain non-printable characters will be converted to hexadecimal and look like this:
```json
{"rssi":-121,"snr":-11.75,"pferror":-29116,"packetSize":3,"hex":"C0FFEE"}
```
They can be filtered by setting the "onlyknown" command to `true` or by an activation into the WebUI or Home Assistant.

And from a supported device (in this case, a WiPhone), looks like this:
```json
{"rssi":-50,"snr":9.25,"pferror":20728,"packetSize":30,"from":"123ABC","to":"000000","message":"Hi from WiPhone","type":"WiPhone"}
```
## Send data by MQTT to convert it on LoRa signal 
`mosquitto_pub -t home/OpenMQTTGateway/commands/MQTTtoLORA -m '{"message":"hello OMG1"}'`

This command will send by LoRa the message "hello OMG1" and use the default parameters defined in [config_LORA.h](https://github.com/1technophile/OpenMQTTGateway/blob/4b8d28179b63ae3f3d454da57ec8c109c159c386/config_LORA.h#L32)

![TTGO Lora receiving packets](../img/OpenMQTTGateway_TTGO32_LORA_Receive.jpg)

If you want to test that your sending works you can use another TTGO LoRa module, you can flash the receiver program from [this repository](https://github.com/LilyGO/TTGO-LORA32-V2.0)  and the SSD1306 library [there](https://github.com/ThingPulse/esp8266-oled-ssd1306)

## Send data by MQTT with advanced LoRa parameters

* Plain text message: `mosquitto_pub -t home/OpenMQTTGateway/commands/MQTTtoLORA -m '{"message":"test8","txpower":17}'`\
will make LoRa use the a txpower of 17 when sending the message "test8"
* Binary message: `mosquitto_pub -t "home/OpenMQTTGateway/commands/MQTTtoLORA" -m '{"hex":"01C0FFEE"}'`\
will send binary 0x01C0FFEE
* WiPhone message: `mosquitto_pub -t "home/OpenMQTTGateway/commands/MQTTtoLORA" -m '{"message":"test","type":"WiPhone","to":"123ABC","from":"FFFFFF"}'`\
will send "test" to a WiPhone with chip ID 123ABC

More info on where the LoRa library is born [@sandeepmistry](https://github.com/sandeepmistry/arduino-LoRa/blob/master/API.md#radio-parameters)

Tutorial on how to leverage LoRa for a mailbox sensor from [PricelessToolkit](https://www.youtube.com/channel/UCz75N6inuLHXnRC5tqagNLw):
<iframe width="560" height="315" src="https://www.youtube.com/embed/6DftaHxDawM" frameborder="0" allow="autoplay; encrypted-media" allowfullscreen></iframe>
