#include "mqtt_control.h"
#include "system.h"

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>


#define WIFI_RECONNECT_INTERVAL 10000  // 10s

WiFiClientSecure wifi_client;
PubSubClient mqtt_client(wifi_client);

String mqtt_topic_this;
String mqtt_topic_other;
String mqtt_topic_this_color_get;
String mqtt_topic_this_color_set;
String mqtt_topic_other_color_get;
String mqtt_topic_other_color_set;

unsigned long previous_millis_wifi = 0;
unsigned long previous_millis_mqtt = 0;

void mqttCallback(char* topic, byte* payload, unsigned int length) {
  if (strcmp(topic, mqtt_topic_this_color_set.c_str()) == 0 && length > 0) {
    Serial.println("received mqtt set color");
    char payload_str[32];
    memcpy(payload_str, payload, length);
    payload_str[length] = '\0';
    float value = strtof(payload_str, nullptr);
    setAnimationColor(value);
  }
  else if (strcmp(topic, mqtt_topic_other_color_get.c_str()) == 0) {
    Serial.println("received mqtt get color");
    char payload_send[16];
    snprintf(payload_send, sizeof(payload_send), "%.3f", getAnimationColor());
    Serial.println("sending mqtt color set");
    mqtt_client.publish(mqtt_topic_other_color_set.c_str(), payload_send);
  }
  else if (strcmp(topic, mqtt_topic_other.c_str()) == 0 && length > 0) {
    char value = (char)payload[0];
    Serial.print("mqtt received: ");
    Serial.println(value);
    if (value == '0') {
      handleReceivedTouch(false);
    }
    else if (value == '1') {
      handleReceivedTouch(true);
    }
    else {
      Serial.println("mqtt received non bool value");
    }
  }
  else {
    Serial.println("received wrong mqtt topic");
  }
}

bool connectMqtt() {
  // mqtt
  String mqtt_server = preferences.getString("mqtt_server", "");
  int mqtt_port = preferences.getInt("mqtt_port", 0);
  String user = preferences.getString("user", "");
  String mqtt_pass = preferences.getString("mqtt_pass", "");
  String role = preferences.getString("role", "");
  mqtt_topic_this = "sets/" + user + "/" + role + "/touch";
  mqtt_topic_other = "sets/" + user + "/" + (role == "A" ? "B" : "A") + "/touch";
  mqtt_topic_this_color_get = "sets/" + user + "/" + role + "/color/get";
  mqtt_topic_this_color_set = "sets/" + user + "/" + role + "/color/set";
  mqtt_topic_other_color_get = "sets/" + user + "/" + (role == "A" ? "B" : "A") + "/color/get";
  mqtt_topic_other_color_set = "sets/" + user + "/" + (role == "A" ? "B" : "A") + "/color/set";

  wifi_client.setInsecure();
  mqtt_client.setServer(mqtt_server.c_str(), mqtt_port);
  mqtt_client.setCallback(mqttCallback);

  String client_id = user + "_" + role;
  bool success = mqtt_client.connect(client_id.c_str(), user.c_str(), mqtt_pass.c_str(), mqtt_topic_this.c_str(), 1, true, "0");  // last will topic, qos, retain, message (doesn't work right now, maybe because hivemq?)
  if (success) {
    mqtt_client.subscribe(mqtt_topic_other.c_str());
    mqtt_client.subscribe(mqtt_topic_this_color_set.c_str());
    mqtt_client.subscribe(mqtt_topic_other_color_get.c_str());
  }
  Serial.println("sending mqtt color get");
  mqtt_client.publish(mqtt_topic_this_color_get.c_str(), "");
  return success;
}

void mqttDoInLoop() {
  unsigned long current_millis = millis();
  if ((WiFi.status() != WL_CONNECTED) && (current_millis - previous_millis_wifi >= WIFI_RECONNECT_INTERVAL)) {
    setBlink(1, 255, 0, 255);  // purple 1Hz
    Serial.println("reconnecting to wifi...");
    WiFi.disconnect();
    WiFi.reconnect();
    previous_millis_wifi = current_millis;
  }
  if (!mqtt_client.connected() && WiFi.status() == WL_CONNECTED && (current_millis - previous_millis_mqtt >= WIFI_RECONNECT_INTERVAL)) {
    setBlink(1, 255, 0, 255);  // purple 1Hz
    Serial.print("reconnecting mqtt... ");
    mqtt_client.disconnect();
    bool success = connectMqtt();
    Serial.println(success ? "success" : "failed");
    if (success) {
      blinkSuccess();
      startAnimation();
    }
    else {
      blinkFail();
    }
    previous_millis_mqtt = current_millis;
  }
  mqtt_client.loop();
}

void mqttTouchSend(bool value) {
  const char* payload = value ? "1" : "0";
  Serial.println("sending mqtt touch");
  mqtt_client.publish(mqtt_topic_this.c_str(), payload, true);  // true for retain
}

void launchMqtt() {
  setBlink(1, 255, 0, 255);  // purple 1Hz
  Serial.println("doing Mqtt");

  // wifi
  String wifi_ssid = preferences.getString("wifi_ssid", "");
  String wifi_pass = preferences.getString("wifi_pass", "");
  Serial.print("Wifi connecting to ");
  Serial.println(wifi_ssid);
  WiFi.begin(wifi_ssid, wifi_pass);
  unsigned long timeout_start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - timeout_start < TIMEOUT) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("");
  if (WiFi.status() == WL_CONNECTED) {
    // don't blink because still needs mqtt
    Serial.println("WiFi connected.");
  }
  else {
    Serial.println("WiFi timeout.");
    handleError(ERROR_WIFI);
  }

  bool success = connectMqtt();
  if (success) {
    Serial.println("MQTT connected.");
  }
  else {
    Serial.println("MQTT connection failed.");
    handleError(ERROR_MQTT);
  }

  touchSend = mqttTouchSend;
  doInLoop = mqttDoInLoop;

  return;
}
