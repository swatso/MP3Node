# MP3Node

Initial standalone sound-effects test for an ESP32-C3 Super Mini and a
MAX98357A I²S amplifier. On startup it plays one MP3 from LittleFS once and
then idles. MQTT and controller functionality are not yet implemented.

## Wiring

| ESP32-C3 | MAX98357A |
| --- | --- |
| GPIO4 | BCLK |
| GPIO5 | LRC / WS |
| GPIO6 | DIN |
| GND | GND |
| 5V (or a suitable module supply) | VIN |

Connect a speaker to the amplifier's speaker outputs, not to ground. The
MAX98357A also needs BCLK: GPIO4 is the chosen additional connection for this
test. Check the power, enable and gain requirements of your particular amplifier
module. The firmware mixes stereo audio to mono.
The audio library also configures GPIO0 as an I²S master-clock output; leave
it unconnected for this test (the MAX98357A does not need it).

## Build and run

1. Open this folder in Visual Studio Code with the PlatformIO extension.
   The environment uses the ESP32-C3 DevKitM-1 board definition for a typical
   4 MB Super Mini; check that it matches your board.
2. Put your own MP3 at `data/sound.mp3`. To use another name, change
   `kMp3Path` in `src/main.cpp` to the corresponding absolute LittleFS path.
   Ensure the file fits in the filesystem partition.
3. Connect the board by USB, build and upload the firmware using PlatformIO.
   Use **PlatformIO: Upload Filesystem Image** to upload the contents of
   `data` to LittleFS. This replaces the existing filesystem contents.
4. Reset the board to play the file. The serial monitor at 115200 baud reports
   startup and file errors; native USB serial output may be missed during
   startup if the monitor connects after reset. Reset again with the monitor
   open if needed.

Mount or file-open failures leave the node idle without formatting the
filesystem. Reset to try again. Hardware playback has not yet been verified.
