# MP3Node

MP3Node is an ESP32-C3 Super Mini MP3 player controlled over MQTT. MP3 files
are stored in LittleFS and played through a MAX98357A I²S amplifier. Wi-Fi,
MQTT, configuration, reconnection and OTA behavior follow the approach used by
MQTTControlNode.

With the current partition scheme (4 MB Super Mini), the LittleFS filesystem occupies the available flash space after the firmware and allows approx 1.4MB of MP3 storage.
Since MP3 requires roughly 1 MB per minute of audio at typical bitrates, the available storage limits the length of playable tracks to around 1-2 minutes total.
This node is best suited to short clips such as horns, beeps, or alerts.
Background ambience is best played by 'looping' a small MP3 file continuously.
Save files as described in /docs/RecordingSounds.txt.

## MQTT interface

Where `<host>` is the value in `host.txt`, the node subscribes to:

| Topic | Payload | Action |
| --- | --- | --- |
| `<host>/Play` | LittleFS MP3 filename, such as `Whistle.mp3` | Stop any current track and play the file once |
| `<host>/Loop` | LittleFS MP3 filename, such as `Whistle.mp3` | Stop any current track and play the file repeatedly |
| `<host>/Stop` | Any payload | Stop the current track |
| `<host>/Volume` | Floating-point gain from `0` to `1` | Set output gain |

Topics are case-sensitive. Loop playback continues until a `Stop`, `Play`, or
another `Loop` command is received. As with `Play`, an invalid or unavailable
filename stops the current track without starting a replacement.

The `NodeStatus` module from MQTTControlNode uses a separate MQTT connection
(`<host>-status`) to publish non-retained health data on connection and every
60 seconds:

| Topic | Payload |
| --- | --- |
| `<host>/UpTime` | Uptime in minutes |
| `<host>/RSSI` | Wi-Fi signal strength in dBm |
| `<host>/Status` | `0` = not configured/offline, `1` = connecting, `2` = main MQTT connected |
| `<host>/Error` | `0` = none, `1` = missing configuration, `2` = LittleFS mount failure, `3` = Wi-Fi setup failure |

Its MQTT Last Will publishes `0` to `<host>/Status` if the status connection
ends unexpectedly. Startup errors that prevent Wi-Fi configuration are reported
on the serial monitor, but cannot be published over MQTT.

The MQTT connection retries every 5 seconds and Wi-Fi reconnects every
10 seconds. The broker address is read from `mqtt.txt` and defaults to
`192.168.0.2:1883` when the file is missing or invalid.
Wi-Fi transmit power is set to 7 dBm, matching MQTTControlNode; this may reduce
range. Change `kWifiTxPower` in `src/main.cpp` if needed.
The Super Mini's active-low onboard LED on GPIO8 is on while Wi-Fi is connected
and off otherwise, independently of MQTT. Check the LED pin and polarity if
using a different board.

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
2. Create these local plain-text files in `data`:

   | File | Contents |
   | --- | --- |
   | `host.txt` | Wi-Fi hostname and MQTT topic root, for example `node2A` |
   | `ssid.txt` | 2.4 GHz Wi-Fi network name |
   | `pass.txt` | Wi-Fi password; leave empty for an open network |
   | `mqtt.txt` | MQTT broker IP, defaulting to `192.168.0.2` |

   The configuration files are ignored by Git and stored unencrypted on the
   device. Trailing line endings are removed. Place MP3 files such as
   `data/Whistle.mp3` alongside the configuration files. Uploading the
   filesystem replaces its existing contents, so include every MP3 that should
   remain on the node.
3. Connect the board by USB and build/upload with PlatformIO:

   ```sh
   pio run
   pio run -t upload
   pio run -t uploadfs
   ```

   In VS Code, use Build, Upload, and Upload Filesystem Image.
4. Reset the board after uploading configuration or MP3 files.

## Over-the-air updates

After Wi-Fi connects, the node advertises ArduinoOTA at the hostname from
`host.txt` and is also reachable at `<host>.local`. Set `upload_port` in the
`esp32-c3-supermini-ota` environment in `platformio.ini` to the node's
`<host>.local` address or IP address. Select that environment in VS Code and
use **Upload Filesystem Image OTA** to upload the LittleFS data image,
including configuration and MP3 files. Use its **Upload** task for firmware.
The default `esp32-c3-supermini` environment remains configured for USB.

From the command line:

```sh
pio run -e esp32-c3-supermini-ota -t uploadfsota
pio run -e esp32-c3-supermini-ota -t upload
```

The board must already have working firmware and Wi-Fi configuration. If
`.local` resolution is unavailable, use its IP address as `upload_port`.

The serial monitor at 115200 baud reports mount, configuration, MQTT, MP3,
and OTA errors. Mount failures leave the node idle without formatting
LittleFS.
