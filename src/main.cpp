#include <Arduino.h>
#include <LittleFS.h>
#include <AudioFileSourceLittleFS.h>
#include <AudioGeneratorMP3.h>
#include <AudioOutputI2S.h>

namespace {
constexpr char kMp3Path[] = "/sound.mp3";
constexpr int kBclkPin = 4;
constexpr int kLrcPin = 5;
constexpr int kDinPin = 6;

AudioFileSourceLittleFS file;
AudioOutputI2S output;
AudioGeneratorMP3 mp3;
bool playing = false;
}

void setup() {
  Serial.begin(115200);

  if (!LittleFS.begin()) {
    Serial.println("LittleFS mount failed");
    return;
  }
  if (!file.open(kMp3Path)) {
    Serial.printf("Cannot open %s\n", kMp3Path);
    return;
  }

  output.SetPinout(kBclkPin, kLrcPin, kDinPin);
  output.SetOutputModeMono(true);
  if (!mp3.begin(&file, &output)) {
    Serial.println("MP3 playback failed to start");
    file.close();
    return;
  }
  playing = true;
  Serial.printf("Playing %s\n", kMp3Path);
}

void loop() {
  if (playing && !mp3.loop()) {
    if (mp3.isRunning()) {
      output.flush();
    }
    mp3.stop();
    playing = false;
    Serial.println("Playback finished");
  }
  if (!playing) {
    delay(1000);
  }
}
