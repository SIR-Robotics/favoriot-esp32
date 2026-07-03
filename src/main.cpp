#include <Arduino.h>
#include <ArduinoJson.h>
#include <PubSubClient.h>
#include <WiFi.h>

const char *WIFI_SSID = "ASEM Training";
const char *WIFI_PASS = "Class@Asem";

#ifndef DEVICE_DEVELOPER_ID
#define DEVICE_DEVELOPER_ID "Test@harizhakim85"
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
  bool sent = mqtt.publish(streamTopic().c_str(), payload);
  Serial.printf("[mqtt] publish led=%s %s\n", on ? "on" : "off", sent ? "ok" : "failed");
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

void onMqttMessage(char *topic, byte *payload, unsigned int length) {
  String message((const char *)payload, length);
  Serial.printf("[mqtt] message topic=%s payload=%s\n", topic, message.c_str());

  JsonDocument doc;
  DeserializationError error = deserializeJson(doc, payload, length);

  bool on;
  if (error) {
    if (!readTextCommand(message, on)) {
      Serial.println("[mqtt] ignored: expected on/off, 1/0, true/false, or JSON with led/state/value/command");
      return;
    }
  } else if (!readCommand(doc["led"], on) &&
             !readCommand(doc["state"], on) &&
             !readCommand(doc["value"], on) &&
             !readCommand(doc["command"], on) &&
             !readCommand(doc["data"]["led"], on)) {
    Serial.println("[mqtt] ignored: JSON has no supported command field");
    return;
  }

  digitalWrite(LED_PIN, on ? HIGH : LOW);
  Serial.printf("[gpio] GPIO %d -> %s\n", LED_PIN, on ? "HIGH" : "LOW");
  publishLedState(on);
}

void connectWifi() {
  Serial.printf("[wifi] connecting to %s", WIFI_SSID);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  while (WiFi.status() != WL_CONNECTED) {
    Serial.print(".");
    delay(500);
  }
  Serial.printf("\n[wifi] connected ip=%s\n", WiFi.localIP().toString().c_str());
}

void connectMqtt() {
  while (!mqtt.connected()) {
    String clientId = "esp32-" + String((uint32_t)ESP.getEfuseMac(), HEX);
    Serial.printf("[mqtt] connecting to %s:%d client=%s\n", MQTT_HOST, MQTT_PORT, clientId.c_str());
    if (mqtt.connect(clientId.c_str(), DEVICE_ACCESS_TOKEN, DEVICE_ACCESS_TOKEN)) {
      Serial.println("[mqtt] connected");
      bool subscribed = mqtt.subscribe(rpcTopic().c_str());
      Serial.printf("[mqtt] subscribe %s %s\n", rpcTopic().c_str(), subscribed ? "ok" : "failed");
      publishLedState(digitalRead(LED_PIN) == HIGH);
    } else {
      Serial.printf("[mqtt] failed state=%d retrying\n", mqtt.state());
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
