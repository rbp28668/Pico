# WebNeopixel
Use a PicoW to control a neopixel (ws2812) grid using HTTP from a browser.

Designed to control an Adafruit 8x8 RGBW grid. 
This uses the PicoW with wifi/tcp in raw polling mode.  The webserver runs on core 0 and the Neopixel control on core 1.  
Commands are passed by a simple queue.

## Webserver
This is built on a generic web server (the classes )
The webserver software is layered:
Many WebApps can be regiistered with the WebServer.
The WebServer is a specialisation of SerrverApplication
ServerApplication hides a lot of the underlying detail of the LwIP stack.

For memory allocation it uses a custom block pool in block_malloc and block_list to allow complex
structures to be built up when parsing a web request.

## Webapps
WebApps are simple classes - if they match a URL they get to process it.
THere's 
 * Neopixel webapp - sends commands to the neopixel engine running on core 1.
 * Teapot - responds to /coffee with 418 I'm a teapot.
 * Index - responds to / and /index URLs with a web page.

if there is no matching webapp the web server defaults to webapp404.

## Animations
The animations shared with the RP2350-Matrix-Demo project (../MatrixAnimations) can be run as well as the
built in patterns: fire, plasma, sand, marbles, water and life. There's no motion sensor so the web page sets
which way is down, how strongly things fall, how fast that direction turns and how often to shake.
Sand, marbles and water settle and stop if there's no turning or shaking.

 * `/animate?name=sand&direction=0&strength=1&turn=0&shake=10&brightness=0.2` starts an animation. All the parameters
   are optional: without a name it just changes the settings given.
   * direction - degrees clockwise from the bottom edge (90 is left, 180 is top)
   * strength - 0 (lying flat) to 1 (upright)
   * turn - degrees per second, clockwise
   * shake - seconds between shakes, 0 for none
   * brightness - 0 to 1
 * `/shake` shakes it once.

The animations run at up to 50 frames per second, whatever the update rate is set to. Every 10 seconds the longest time
taken to draw a frame is printed: over 20000us means it's not keeping up. The grid is expected to have its own 5A
supply: to run it from USB, reduce CURRENT_LIMIT_MA in animation_action.hpp to about 500 and frames will be dimmed to suit.
The built in patterns don't have this limit.

## Misc
This uses DHCP to find an address and listens on port 80. It can be found by name using mDNS, at http://neopixel.local/
The name is set by CYW43_HOST_NAME in CMakeLists.txt: give each board its own if there is more than one on the network.

Note that WIFI_SSID and WIFI_PASSWORD need to be defined for this to build properly.

