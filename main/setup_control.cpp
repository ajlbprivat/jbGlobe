#include "setup_control.h"
#include "system.h"
#include "html_templates.h"

#include <WiFi.h>
#include <WebServer.h>
#include <nvs_flash.h>


const char* AP_NAME = "ESP32-AP";
const char* AP_PASS = "12345678";

// set fixed IP
IPAddress local_ip(192, 168, 4, 1);
IPAddress gateway(192, 168, 4, 1);
IPAddress subnet(255, 255, 255, 0);

const String string_args[] = {"user", "mqtt_server", "mqtt_pass", "role", "wifi_ssid", "wifi_pass"};
const int len_string_args = 6;
const String int_args[] = {"mode", "mqtt_port", "touch_base", "touch_thresh"};
const int len_int_args = 4;

WebServer web_server(80);

void onWiFiEventSetup(WiFiEvent_t event, WiFiEventInfo_t info) {
  if (event == ARDUINO_EVENT_WIFI_AP_STACONNECTED) {
    setBlink(1, 0, 255, 255);  // cyan
  }
  if (event == ARDUINO_EVENT_WIFI_AP_STADISCONNECTED) {
    setBlink(1, 0, 0, 255);  // reset to blue
  }
}

String getArgString(const String& id) {
  String value;
  if (web_server.hasArg(id)) {
    value = web_server.arg(id);
  }
  else {
    value = preferences.getString(id.c_str(), "");
  }
  return value;
}

String getArgInt(const String& id) {
  String value;
  if (web_server.hasArg(id)) {
    value = web_server.arg(id);
  }
  else {
    value = String(preferences.getInt(id.c_str(), -1));
  }
  if (value == "-1") value = "";
  return value;
}

void handleRoot() {
  Serial.println("handleRoot");
  String url = "/setup?";
  String id;
  String value;
  for (int i = 0; i < len_string_args; i++) {
    id = string_args[i];
    value = getArgString(id);
    if (value != "") {
      url += id + "=" + value + "&";
    }
  }
  for (int i = 0; i < len_int_args; i++) {
    id = int_args[i];
    value = getArgInt(id);
    if (value != "") {
      url += id + "=" + value + "&";
    }
  }
  int error = preferences.getInt("error", -1);
  if (error > -1) {
    url += "error=" + error_descriptions[error] + error_addition;
  }

  // redirect
  web_server.sendHeader("Location", url);
  web_server.send(303);
}

void handleSetup() {
  Serial.println("handleSetup");
  web_server.send(200, "text/html", html_content_setup);
}

void handleSave() {
  Serial.println("handleSave");
  bool success = false;
  if (web_server.hasArg("touch_base")) {
    preferences.putInt("touch_base", web_server.arg("touch_base").toInt());
  }
  if (web_server.hasArg("touch_thresh")) {
    preferences.putInt("touch_thresh", web_server.arg("touch_thresh").toInt());
  }
  if (web_server.hasArg("mode")) {
    String mode = web_server.arg("mode");
    if (mode == "1") {
      // mqtt
      if (web_server.hasArg("wifi_ssid") && 
          web_server.hasArg("wifi_pass") && 
          web_server.hasArg("mqtt_server") && 
          web_server.hasArg("mqtt_port") && 
          web_server.hasArg("user") && 
          web_server.hasArg("mqtt_pass") && 
          web_server.hasArg("role")) {
            preferences.putString("wifi_ssid", web_server.arg("wifi_ssid"));
            preferences.putString("wifi_pass", web_server.arg("wifi_pass"));
            preferences.putString("mqtt_server", web_server.arg("mqtt_server"));
            preferences.putInt("mqtt_port", web_server.arg("mqtt_port").toInt());
            preferences.putString("user", web_server.arg("user"));
            preferences.putString("mqtt_pass", web_server.arg("mqtt_pass"));
            preferences.putInt("mode", 1);
            String role = web_server.arg("role");
            if (role == "A" || role == "B") {
              preferences.putString("role", role);
              success = true;
            }
          }
          
    }
    else if (mode == "2") {
      // espnow
      if (web_server.hasArg("user")) {
        String user = web_server.arg("user");
        preferences.putString("user", user);
        preferences.putBool("espnow_found", false);  // search again
        preferences.putInt("mode", 2);
        success = true;
      }
    }
  }
  if (success) {
    web_server.send(200, "text/html", html_content_saved);
    blinkSuccess();
  }
  else {
    web_server.send(200, "text/html", html_content_failed);
    blinkFail();
  }
  Serial.println("restarting");
  ESP.restart();
}

void handleCancel() {
  Serial.println("handleCancel");
  web_server.send(200, "text/html", html_content_cancelled);
  blinkFail();
  Serial.println("restarting");
  ESP.restart();
}

void handleReset() {
  Serial.println("handleReset");
  int touch_base = preferences.getInt("touch_base_o", 0);
  int touch_thresh = preferences.getInt("touch_thresh_o", 0);
  String build_id = preferences.getString("build_id", "");
  preferences.end();
  
  nvs_flash_erase(); // erase the NVS partition and
  nvs_flash_init(); // initialize the NVS partition
  
  // copy over values that should stay the same
  preferences.begin("credentials", false);
  preferences.putInt("touch_base_o", touch_base);
  preferences.putInt("touch_base", touch_base);
  preferences.putInt("touch_thresh_o", touch_thresh);
  preferences.putInt("touch_thresh", touch_thresh);
  preferences.putString("build_id", build_id);
  
  web_server.send(200, "text/html", html_content_reset);
  blinkSuccess();
  Serial.println("restarting");
  ESP.restart();
}

void launchSetup() {
  setBlink(1, 0, 0, 255);  // blue 1Hz
  Serial.println("doing setup");
  WiFi.softAPConfig(local_ip, gateway, subnet);
  WiFi.softAP(AP_NAME, AP_PASS, 1, 0, 1);  // channel 1, not hidden, max 1 client
  WiFi.onEvent(onWiFiEventSetup);
  Serial.print("AP IP: ");
  Serial.println(WiFi.softAPIP());
  
  web_server.on("/", HTTP_GET, handleRoot);
  web_server.on("/setup", HTTP_GET, handleSetup);
  web_server.on("/save", HTTP_POST, handleSave);
  web_server.on("/cancel", HTTP_GET, handleCancel);
  web_server.on("/reset", HTTP_GET, handleReset);
    
  web_server.begin();

  Serial.println("setup init finished");

  while (true) {
    web_server.handleClient();
  }
  // stopped when function calls ESP.restart(), will never return
}
