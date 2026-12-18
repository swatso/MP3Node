#include "NodeStatus.h"

NodeStatus::NodeStatus(const char *root, const char *clientId, IPAddress broker, uint16_t port)
    : root_(root), clientId_(clientId), mqtt_(wifiClient_) {
  mqtt_.setServer(broker, port);
}

// MQTT allows one Last Will per connection, so it is set on the first
// registered parameter (Status preferred) with a payload of "0".
bool NodeStatus::connect() {
  const char *willName = statusCb_    ? "Status"
                         : upTimeCb_  ? "UpTime"
                         : rssiCb_    ? "RSSI"
                         : errorCb_   ? "Error"
                         : batteryCb_ ? "Battery"
                                      : nullptr;
  if (!willName) {
    return mqtt_.connect(clientId_.c_str());
  }
  const String willTopic = topic(willName);
  return mqtt_.connect(clientId_.c_str(), nullptr, nullptr, willTopic.c_str(), 0, false, "0");
}

void NodeStatus::publishInt(const char *name, IntCallback cb) {
  if (!cb) {
    return;
  }
  mqtt_.publish(topic(name).c_str(), String(cb()).c_str(), false);
}

void NodeStatus::publishFloat(const char *name, FloatCallback cb) {
  if (!cb) {
    return;
  }
  mqtt_.publish(topic(name).c_str(), String(cb(), 2).c_str(), false);
}

void NodeStatus::publishAll() {
  publishInt("UpTime", upTimeCb_);
  publishInt("RSSI", rssiCb_);
  publishInt("Status", statusCb_);
  publishInt("Error", errorCb_);
  publishFloat("Battery", batteryCb_);
}

void NodeStatus::loop() {
  if (WiFi.status() != WL_CONNECTED) {
    return;
  }
  const unsigned long now = millis();
  if (!mqtt_.connected()) {
    if (now - lastConnectAttempt_ < 5000 && lastConnectAttempt_ != 0) {
      return;
    }
    lastConnectAttempt_ = now;
    if (!connect()) {
      return;
    }
    published_ = false;
  }
  mqtt_.loop();
  if (!published_ || now - lastPublish_ >= PUBLISH_INTERVAL_MS) {
    lastPublish_ = now;
    published_ = true;
    publishAll();
  }
}
