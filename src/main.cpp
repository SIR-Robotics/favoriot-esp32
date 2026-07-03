#include <Arduino.h>
#include <ArduinoJson.h>
#include <PubSubClient.h>
#include <WiFi.h>

const char *WIFI_SSID = "ASEM Training";
const char *WIFI_PASS = "Class@Asem";

#ifndef DEVICE_DEVELOPER_ID
#define DEVICE_DEVELOPER_ID "deviceDefault@YOUR_USER_ID"
#endif

#ifndef DEVICE_ACCESS_TOKEN
#error "DEVICE_ACCESS_TOKEN missing. Put ACCESS_TOKEN=... in .env"
#endif

const char *MQTT_HOST = "mqtt.favoriot.com";
const int MQTT_PORT = 1883;
const int LED_PIN = 2;

WiFiClient wifi;
PubSubClient mqtt(wifi);

String rpcTopic() {
  return String(DEVICE_ACCESS_TOKEN) + "/v2/rpc";
}

String streamTopic() {
  return String(DEVICE_ACCESS_TOKEN) + "/v2/streams";
}

void publishLedState(bool on) {
  JsonDocument doc;
  doc["device_developer_id"] = DEVICE_DEVELOPER_ID;
  doc["data"]["led"] = on ? "on" : "off";

  char payload[160];
  serializeJson(doc, payload);
  mqtt.publish(streamTopic().c_str(), payload);
}

bool readTextCommand(const String &command, bool &on) {
  String value = command;
  value.trim();
  value.toLowerCase();
  if (value == "on" || value == "1" || value == "true") {
    on = true;
    return true;
  }
  if (value == "off" || value == "0" || value == "false") {
    on = false;
    return true;
  }
  return false;
}

bool readCommand(JsonVariantConst value, bool &on) {
  if (value.is<bool>()) {
    on = value.as<bool>();
    return true;
  }

  if (value.is<int>()) {
    on = value.as<int>() != 0;
    return true;
  }

  return value.is<const char *>() && readTextCommand(String(value.as<const char *>()), on);
}

void onMqttMessage(char *, byte *payload, unsigned int length) {
  JsonDocument doc;
  DeserializationError error = deserializeJson(doc, payload, length);

  bool on;
  if (error) {
    String command((const char *)payload, length);
    if (!readTextCommand(command, on)) {
      return;
    }
  } else if (!readCommand(doc["led"], on) &&
             !readCommand(doc["state"], on) &&
             !readCommand(doc["value"], on) &&
             !readCommand(doc["command"], on) &&
             !readCommand(doc["data"]["led"], on)) {
    return;
  }

  digitalWrite(LED_PIN, on ? HIGH : LOW);
  publishLedState(on);
}

void connectWifi() {
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
  }
}

void connectMqtt() {
  while (!mqtt.connected()) {
    String clientId = "esp32-" + String((uint32_t)ESP.getEfuseMac(), HEX);
    if (mqtt.connect(clientId.c_str(), DEVICE_ACCESS_TOKEN, DEVICE_ACCESS_TOKEN)) {
      mqtt.subscribe(rpcTopic().c_str());
      publishLedState(digitalRead(LED_PIN) == HIGH);
    } else {
      delay(3000);
    }
  }
}

void setup() {
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);

  Serial.begin(115200);
  connectWifi();

  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  mqtt.setCallback(onMqttMessage);
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) {
    connectWifi();
  }
  if (!mqtt.connected()) {
    connectMqtt();
  }
  mqtt.loop();
}
