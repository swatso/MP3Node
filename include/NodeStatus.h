#pragma once

#include <Arduino.h>
#include <IPAddress.h>
#include <PubSubClient.h>
#include <WiFi.h>

// Publishes periodic node status parameters to MQTT topics "<root>/<parameter>".
// A parameter is only published if a callback has been registered for it.
class NodeStatus {
 public:
  using IntCallback = int (*)();
  using FloatCallback = float (*)();

  static constexpr unsigned long PUBLISH_INTERVAL_MS = 60000;

  NodeStatus(const char *root, const char *clientId, IPAddress broker, uint16_t port = 1883);

  void onUpTime(IntCallback cb) { upTimeCb_ = cb; }
  void onRSSI(IntCallback cb) { rssiCb_ = cb; }
  void onStatus(IntCallback cb) { statusCb_ = cb; }
  void onError(IntCallback cb) { errorCb_ = cb; }
  void onBattery(FloatCallback cb) { batteryCb_ = cb; }

  // Call regularly from loop(). Does nothing while Wi-Fi is down.
  void loop();

 private:
  bool connect();
  void publishAll();
  void publishInt(const char *name, IntCallback cb);
  void publishFloat(const char *name, FloatCallback cb);
  String topic(const char *name) const { return root_ + "/" + name; }

  String root_;
  String clientId_;
  WiFiClient wifiClient_;
  PubSubClient mqtt_;
  IntCallback upTimeCb_ = nullptr;
  IntCallback rssiCb_ = nullptr;
  IntCallback statusCb_ = nullptr;
  IntCallback errorCb_ = nullptr;
  FloatCallback batteryCb_ = nullptr;
  unsigned long lastPublish_ = 0;
  unsigned long lastConnectAttempt_ = 0;
  bool published_ = false;
};
