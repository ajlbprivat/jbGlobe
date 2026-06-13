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

EspnowMessage answer_msg = { ESPNOW_MSG_DATA, "testing_tb", true };
EspnowMessage espnow_message_rcv;
esp_now_peer_info_t espnow_peer_info;

bool connected_to_ap = false;

void espnowCallbackReceive(const esp_now_recv_info *recv_info, const uint8_t *incoming_data, int len) {
  Serial.println("espnow received");
  memcpy(&espnow_message_rcv, incoming_data, sizeof(espnow_message_rcv));
  
  // identify if correct sender
  if (memcmp(espnow_message_rcv.user, "testing", sizeof("testing")) != 0) {
    Serial.println("espnow message not for me.");
    return;
  }

  memcpy(espnow_peer_info.peer_addr, recv_info->src_addr, 6);
  espnow_peer_info.channel = 0;
  espnow_peer_info.encrypt = false;
  esp_err_t result = esp_now_add_peer(&espnow_peer_info);
  if (result == ESP_OK) {
    Serial.println("espnow added peer successfully");
  }
  else {
    Serial.println("esp adding peer failed");
    return;
  }
  result = esp_now_send(recv_info->src_addr, (uint8_t *) &answer_msg, sizeof(answer_msg));
  if (result == ESP_OK) {
    Serial.println("espnow send successful");
  }
  else {
    Serial.print("espnow send failed: ");
    Serial.println(result);
    return;
  }
  esp_now_del_peer(recv_info->src_addr);
}

void setup() {
  Serial.begin(115200);
  WiFi.mode(WIFI_STA);

  // espnow
  if (esp_now_init() != ESP_OK) {
    Serial.println("Error initializing ESP-NOW");
    return;
  }
  delay(100);  // short delay for init
  esp_now_register_recv_cb(espnowCallbackReceive);
  
  Serial.println("begin");
}

void loop() {
}
