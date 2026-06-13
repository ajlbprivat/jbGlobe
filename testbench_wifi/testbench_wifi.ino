#include <WiFi.h>


const char* AP_SSID_STARTUP = "test_ap";
const char* AP_PASS_STARTUP = "ho3bud62k";
const char* TB_SSID = "testbench_ap";
const char* TB_PASS = "ho3bud62k";


void setup() {
  Serial.begin(115200);
  WiFi.mode(WIFI_AP_STA);

  // wifi ap
  WiFi.softAP(TB_SSID, TB_PASS);

  // wifi sta
  WiFi.begin(AP_SSID_STARTUP, AP_PASS_STARTUP);
  
  Serial.println("begin");
}

void loop() {
  if ((WiFi.status() == WL_CONNECTED)) {
    Serial.println("WiFi connected.");
    Serial.println("reconnecting to wifi...");
    WiFi.disconnect();
    WiFi.reconnect();
  }
  delay(100);
}
