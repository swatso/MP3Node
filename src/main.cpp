#include <Arduino.h>
#include <LittleFS.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <ArduinoOTA.h>
#include <AudioFileSourceLittleFS.h>
#include <AudioGeneratorMP3.h>
#include <AudioOutputI2S.h>

#include "NodeStatus.h"

namespace {
constexpr int kBclkPin = 4;
constexpr int kLrcPin = 5;
constexpr int kDinPin = 6;
constexpr int kWifiLedPin = 8;
constexpr wifi_power_t kWifiTxPower = WIFI_POWER_7dBm;
constexpr unsigned long kWifiRetryMs = 10000;
constexpr unsigned long kMqttRetryMs = 5000;
constexpr float kDefaultGain = 0.5F;

AudioFileSourceLittleFS file;
AudioOutputI2S output;
AudioGeneratorMP3 mp3;
bool playing = false;
float gain = kDefaultGain;
bool otaConfigured = false;

WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);
String host;
String ssid;
String password;
String mqttAddress = "192.168.0.2";
String playTopic;
String loopTopic;
String stopTopic;
String volumeTopic;
String loopFilename;
bool configured = false;
int nodeError = 0;
NodeStatus *nodeStatus = nullptr;
unsigned long lastWifiAttempt = 0;
unsigned long lastMqttAttempt = 0;

int getUpTimeMinutes() { return static_cast<int>(millis() / 60000UL); }
int getRssi() { return WiFi.RSSI(); }
int getNodeStatus() { return configured ? (mqtt.connected() ? 2 : 1) : 0; }
int getNodeError() { return nodeError; }

bool readSetting(const char *path, String &value) {
  File settings = LittleFS.open(path, "r");
  if (!settings) {
    Serial.printf("Missing configuration file: %s\n", path);
    return false;
  }
  value = settings.readString();
  settings.close();
  while (value.endsWith("\n") || value.endsWith("\r")) {
    value.remove(value.length() - 1);
  }
  return true;
}

void stopPlayback() {
  loopFilename = "";
  if (playing) {
    mp3.stop();
    file.close();
    playing = false;
    Serial.println("Playback stopped");
  }
}

void startPlayback(const String &payload, bool repeat = false) {
  stopPlayback();
  String filename = payload;
  filename.trim();
  if (filename.isEmpty()) {
    Serial.println("Play command has an empty filename");
    return;
  }
  if (!filename.startsWith("/")) {
    filename = "/" + filename;
  }
  if (filename.indexOf("..") >= 0) {
    Serial.println("Play command contains an invalid path");
    return;
  }
  if (!file.open(filename.c_str())) {
    Serial.printf("Cannot open %s\n", filename.c_str());
    return;
  }
  if (!mp3.begin(&file, &output)) {
    Serial.printf("MP3 playback failed to start: %s\n", filename.c_str());
    file.close();
    return;
  }
  playing = true;
  if (repeat) {
    loopFilename = filename;
  }
  Serial.printf("Playing %s\n", filename.c_str());
}

void setVolume(const String &payload) {
  char *end = nullptr;
  float requested = strtof(payload.c_str(), &end);
  if (end == payload.c_str() || (end && *end != '\0')) {
    Serial.printf("Invalid volume payload: %s\n", payload.c_str());
    return;
  }
  if (requested < 0.0F) {
    requested = 0.0F;
  } else if (requested > 1.0F) {
    requested = 1.0F;
  }
  gain = requested;
  output.SetGain(gain);
  Serial.printf("Volume set to %.3f\n", gain);
}

void mqttCallback(char *topic, byte *payload, unsigned int length) {
  String message;
  message.reserve(length);
  for (unsigned int i = 0; i < length; ++i) {
    message += static_cast<char>(payload[i]);
  }

  String topicText(topic);
  if (topicText == playTopic) {
    startPlayback(message);
  } else if (topicText == loopTopic) {
    startPlayback(message, true);
  } else if (topicText == stopTopic) {
    stopPlayback();
  } else if (topicText == volumeTopic) {
    setVolume(message);
  }
}

IPAddress configureMqttAddress() {
  IPAddress broker;
  if (broker.fromString(mqttAddress.c_str())) {
    mqtt.setServer(broker, 1883);
  } else {
    mqttAddress = "192.168.0.2";
    broker.fromString(mqttAddress.c_str());
    mqtt.setServer(broker, 1883);
  }
  return broker;
}

void configureOta() {
  ArduinoOTA.setHostname(host.c_str());
  ArduinoOTA.onStart([]() {
    stopPlayback();
    Serial.println("OTA update starting");
  });
  ArduinoOTA.onEnd([]() { Serial.println("OTA update complete"); });
  ArduinoOTA.onError([](ota_error_t error) {
    Serial.printf("OTA error [%u]\n", static_cast<unsigned int>(error));
  });
  // ArduinoOTA.begin() starts mDNS for <host>.local and advertises the service.
  ArduinoOTA.begin();
}
}  // namespace

void setup() {
  digitalWrite(kWifiLedPin, HIGH);
  pinMode(kWifiLedPin, OUTPUT);
  Serial.begin(115200);
  delay(1000);

  if (!LittleFS.begin()) {
    Serial.println("LittleFS mount failed");
    nodeError = 2;
    return;
  }

  bool haveHost = readSetting("/host.txt", host);
  bool haveSsid = readSetting("/ssid.txt", ssid);
  bool havePassword = readSetting("/pass.txt", password);
  bool haveMqtt = readSetting("/mqtt.txt", mqttAddress);
  if (!haveMqtt) {
    mqttAddress = "192.168.0.2";
  }
  if (!haveHost || !haveSsid || !havePassword ||
      host.isEmpty() || ssid.isEmpty()) {
    Serial.println("Configure host.txt, ssid.txt and pass.txt in LittleFS");
    nodeError = 1;
    return;
  }

  output.SetPinout(kBclkPin, kLrcPin, kDinPin);
  output.SetOutputModeMono(true);
  output.SetGain(gain);
Serial.println(host);
Serial.println(ssid);
Serial.println(password);
Serial.println(mqttAddress);
  playTopic = host + "/Play";
  loopTopic = host + "/Loop";
  stopTopic = host + "/Stop";
  volumeTopic = host + "/Volume";
  if (!WiFi.mode(WIFI_STA) ||
      !(WiFi.waitStatusBits(STA_STARTED_BIT, 5000) & STA_STARTED_BIT)) {
    Serial.println("Could not start Wi-Fi station");
    nodeError = 3;
    return;
  }
  // Modem sleep makes the node miss multicast mDNS queries for <host>.local.
  WiFi.setSleep(false);
  if (!WiFi.setTxPower(kWifiTxPower)) {
    Serial.println("Could not set Wi-Fi transmit power");
    nodeError = 3;
    return;
  }
  Serial.printf("Wi-Fi max TX power requested: %.2f dBm\n", kWifiTxPower / 4.0);
  if (!WiFi.setHostname(host.c_str())) {
    Serial.println("Invalid Wi-Fi hostname");
    nodeError = 3;
    return;
  }
  const IPAddress broker = configureMqttAddress();
  mqtt.setCallback(mqttCallback);

  const String statusClientId = host + "-status";
  static NodeStatus status(host.c_str(), statusClientId.c_str(), broker);
  nodeStatus = &status;
  nodeStatus->onUpTime(getUpTimeMinutes);
  nodeStatus->onRSSI(getRssi);
  nodeStatus->onStatus(getNodeStatus);
  nodeStatus->onError(getNodeError);

  configured = true;
  WiFi.begin(ssid.c_str(), password.c_str());
  lastWifiAttempt = millis();
}

void loop() {
  const unsigned long now = millis();

  if (playing && !mp3.loop()) {
    if (mp3.isRunning()) {
      output.flush();
    }
    const String repeatFilename = loopFilename;
    stopPlayback();
    Serial.println("Playback finished");
    if (!repeatFilename.isEmpty()) {
      startPlayback(repeatFilename, true);
    }
  }

  if (!configured) {
    return;
  }

  const bool wifiConnected = WiFi.status() == WL_CONNECTED;
  digitalWrite(kWifiLedPin, wifiConnected ? LOW : HIGH);
  if (!wifiConnected) {
    if (now - lastWifiAttempt >= kWifiRetryMs) {
      WiFi.disconnect();
      WiFi.begin(ssid.c_str(), password.c_str());
      lastWifiAttempt = now;
    }
    return;
  }

  if (!otaConfigured) {
    configureOta();
    otaConfigured = true;
  }
  ArduinoOTA.handle();
  nodeStatus->loop();

  if (!mqtt.connected()) {
    if (now - lastMqttAttempt < kMqttRetryMs) {
      return;
    }
    lastMqttAttempt = now;
    if (!mqtt.connect(host.c_str())) {
      return;
    }
    mqtt.subscribe(playTopic.c_str());
    mqtt.subscribe(loopTopic.c_str());
    mqtt.subscribe(stopTopic.c_str());
    mqtt.subscribe(volumeTopic.c_str());
  }

  mqtt.loop();
}
