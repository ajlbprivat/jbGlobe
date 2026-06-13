#include "first_startup.h"
#include "system.h"
#include "touch_control.h"

#include <WiFi.h>
#include <esp_now.h>


enum EspnowMessageType {
  ESPNOW_MSG_DISCOVER,
  ESPNOW_MSG_IDENTIFY,
  ESPNOW_MSG_DATA
};

typedef struct __attribute__((packed)) EspnowMessage {
  uint8_t type;
  char user[16];
  bool touch;
} EspnowMessage;

#define TIMEOUT_STARTUP 5000
#define MAX_STARTUP_FAILS 2

const char *BUILD_ID = __DATE__ " " __TIME__ " 3";

EspnowMessage tb_msg = { ESPNOW_MSG_DATA, "testing", true };
uint8_t espnow_tb_address[] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
const char* AP_SSID_STARTUP = "test_ap";
const char* AP_PASS_STARTUP = "ho3bud62k";
const char* TB_SSID = "testbench_ap";
const char* TB_PASS = "ho3bud62k";

bool sta_connected = false;
unsigned long timeout_start = 0;
EspnowMessage espnow_message_rcv_startup;
bool espnow_received_startup = false;
esp_now_peer_info_t espnow_peer_info_startup;


void onWiFiEventStartup(WiFiEvent_t event, WiFiEventInfo_t info) {
  if (event == ARDUINO_EVENT_WIFI_AP_STACONNECTED) {
    Serial.println("sta connected to me");
    sta_connected = true;
  }
}

void espnowCallbackReceiveStartup(const esp_now_recv_info *recv_info, const uint8_t *incoming_data, int len) {
  Serial.println("espnow received");
  memcpy(&espnow_message_rcv_startup, incoming_data, sizeof(espnow_message_rcv_startup));
  
  // identify if correct sender
  if (memcmp(espnow_message_rcv_startup.user, "testing_tb", sizeof("testing_tb")) != 0) {
    Serial.println("espnow message not for me.");
    return;
  }

  espnow_received_startup = true;
}

bool runTest() {

  Serial.println("running initial startup sequence");
  setBlink(2, 255, 255, 0);

  // connect wifi ap
  Serial.println("Starting WiFi AP");
  WiFi.softAP(AP_SSID_STARTUP, AP_PASS_STARTUP);  // channel 1, not hidden, max 1 client
  WiFi.onEvent(onWiFiEventStartup);
  timeout_start = millis();
  while (!sta_connected && millis() - timeout_start < TIMEOUT_STARTUP) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("");
  if (sta_connected) {
    Serial.println("AP was connected to.");
  }
  else {
    Serial.println("AP timeout.");
    return false;
  }
  WiFi.softAPdisconnect(true);
  
  // connect wifi sta
  Serial.print("Wifi connecting to ");
  Serial.println(TB_SSID);
  WiFi.begin(TB_SSID, TB_PASS);
  timeout_start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - timeout_start < TIMEOUT_STARTUP) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("");
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("WiFi connected.");
  }
  else {
    Serial.println("WiFi timeout.");
    return false;
  }
  WiFi.disconnect(true);
  
  // connect espnow
  WiFi.mode(WIFI_STA);
  if (esp_now_init() != ESP_OK) {
    Serial.println("Error initializing ESP-NOW");
    return false;
  }
  delay(100);  // short delay for init
  // register callbacks
  esp_now_register_recv_cb(espnowCallbackReceiveStartup);
  
  memcpy(espnow_peer_info_startup.peer_addr, espnow_tb_address, 6);
  espnow_peer_info_startup.channel = 0;
  espnow_peer_info_startup.encrypt = false;
  esp_err_t result = esp_now_add_peer(&espnow_peer_info_startup);
  if (result == ESP_OK) {
    Serial.println("espnow added peer successfully");
  }
  else {
    Serial.println("esp adding peer failed");
    return false;
  }

  // espnow receive
  timeout_start = millis();
  while (!espnow_received_startup && millis() - timeout_start < TIMEOUT_STARTUP) {
    // espnow send
    result = esp_now_send(espnow_tb_address, (uint8_t *) &tb_msg, sizeof(tb_msg));
    if (result == ESP_OK) {
      Serial.println("espnow send successful");
    }
    else {
      Serial.print("espnow send failed: ");
      Serial.println(result);
      return false;
    }
    delay(500);
    Serial.print(".");
  }
  Serial.println("");
  if (espnow_received_startup) {
    Serial.println("espnow received.");
  }
  else {
    Serial.println("espnow timeout.");
    return false;
  }
  
  // touch
  touchSetup();
  // set original values
  int touch_base = preferences.getInt("touch_base", 0);
  int touch_thresh = preferences.getInt("touch_thresh", 0);
  preferences.putInt("touch_base_o", touch_base);
  preferences.putInt("touch_thresh_o", touch_thresh);
  setBlink(0, 0, 0, 255);
  int mode_touch_startup = 0;
  while (mode_touch_startup != 3) {
    int touch_value = getTouch();
    if (mode_touch_startup == 0 && touch_value == 100) {
      setBlink(0, 255, 255, 0);
      mode_touch_startup = 1;
      delay(500);
    }
    else if (mode_touch_startup == 0) {
    }
    else if (mode_touch_startup == 1 && touch_value == 0) {
      setBlink(0, 255, 255, 0);
      mode_touch_startup = 2;
      delay(500);
    }
    else if (mode_touch_startup == 2 && touch_value == 100) {
      setBlink(0, 255, 255, 0);
      mode_touch_startup = 3;
      delay(500);
    }
    else {
      setBlink(0, 0, 0, touch_value * 255 / 100);
      delay(100);
    }
  }
  return true;
}

void firstStartup() {
  // reset init if new firmware, can never be reset
  String last_build_id = preferences.getString("build_id", "");
  Serial.print("last build id and build id: ");
  Serial.println(last_build_id);
  Serial.println(BUILD_ID);
  if (last_build_id != BUILD_ID) {
    bool success = runTest();
    if (success) {
      preferences.putInt("startup_fails", 0);
      preferences.putString("build_id", BUILD_ID);
      setBlink(0, 0, 255, 0);
    }
    else {
      int startup_fails = preferences.getInt("startup_fails", 0) + 1;
      if (startup_fails > MAX_STARTUP_FAILS) {
        setBlink(0, 255, 0, 0);
      }
      else {
        preferences.putInt("startup_fails", startup_fails);
        blinkFail();
        ESP.restart();
      }
    }
    while (true) {};  // wait until powered down
  }
}
