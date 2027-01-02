# BcdClock
A clock for the Pico W with binary coded decimal digits made of 28 WS2812 LEDs, plus two notification lights. It sets
itself from the internet and is controlled from a web page at http://bcd-clock.local/

## Building
WIFI_SSID and WIFI_PASSWORD need to be set in the environment when CMake is run, as they are built in.

The clock's name is set by CYW43_HOST_NAME in CMakeLists.txt: give each clock its own if there is more than one.

## Notification lights
`/notify1?rgb=ff0000` and `/notify2?rgb=0000ff` set their colours, and `000000` turns them off. They can also be
controlled from Home Assistant.

## Home Assistant
The clock can appear in Home Assistant, as a device called BCD Clock with:
 * Light 1 and Light 2 - the notification lights, with colour and brightness
 * Movement - the movement sensor
 * Light level - the raw reading, from 0 (dark) to 4095, at most once a minute

It needs an MQTT server, such as Home Assistant's Mosquitto broker app (add-on), and the MQTT integration. Then set
these in the environment as well, run CMake again, and build:

```sh
export MQTT_HOST=homeassistant.local    # or its IP address
export MQTT_USER=...                    # a Home Assistant user made for this
export MQTT_PASSWORD=...
```

Nothing needs to be set up for the clock in Home Assistant. The lights get their colours back after the clock restarts.
Without MQTT_HOST none of this is used. The user name and password are built into the firmware and sent over the network
unencrypted, so don't use ones that matter elsewhere.
