#include "espnow_control.h"
#include "system.h"
#include "led_control.h"

#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>


// --- TYPES ---

enum EspnowMessageType {
  ESPNOW_MSG_DISCOVER,
  ESPNOW_MSG_IDENTIFY,
  ESPNOW_MSG_DATA,
  ESPNOW_MSG_COLOR
};

typedef struct __attribute__((packed)) EspnowMessage {
  uint8_t type;
  char user[16];
  bool touch;
  float color;
} EspnowMessage;


// --- CONSTANTS ---

uint8_t espnow_broadcast_address[] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};


// --- GLOBALS ---

char espnow_user[16];
bool espnow_found;
uint8_t espnow_address[6];

EspnowMessage espnow_message_rcv;
EspnowMessage espnow_message_send;
esp_now_peer_info_t espnow_peer_info;

void registerPeer(uint8_t *address) {
  memcpy(espnow_peer_info.peer_addr, address, 6);
  espnow_peer_info.channel = 0;
  espnow_peer_info.encrypt = false;
  esp_err_t result = esp_now_add_peer(&espnow_peer_info);
  if (result == ESP_OK) {
    Serial.println("espnow added peer successfully");
  }
  else {
    Serial.println("esp adding peer failed");
    handleError(ERROR_ESPNOW_PEER);
  }
}

void espnowSend(uint8_t *address, uint8_t type, bool touch, float color) {
  espnow_message_send.type = type;
  espnow_message_send.touch = touch;
  espnow_message_send.color = color;
  esp_err_t result = esp_now_send(address, (uint8_t *) &espnow_message_send, sizeof(espnow_message_send));
  if (result == ESP_OK) {
    Serial.println("espnow send successful");
  }
  else {
    Serial.print("espnow send failed: ");
    Serial.println(result);
    handleError(ERROR_ESPNOW_SEND);
  }
}

void espnowTouchSend(bool touch) {
  espnowSend(espnow_address, ESPNOW_MSG_DATA, touch, 0.0f);
}

void espnowCallbackSent(const wifi_tx_info_t *info, esp_now_send_status_t status) {
  Serial.print("espnow sent ");
  Serial.println((status == ESP_NOW_SEND_SUCCESS ? "successfully" : "failed"));
}

void espnowCallbackReceive(const esp_now_recv_info *recv_info, const uint8_t *incoming_data, int len) {
  Serial.println("espnow received");
  memcpy(&espnow_message_rcv, incoming_data, sizeof(espnow_message_rcv));
  
  // identify if correct sender
  if (memcmp(espnow_message_rcv.user, espnow_user, sizeof(espnow_user)) != 0) {
    Serial.println("espnow message not for me.");
    return;
  }
  
  if (!espnow_found) {
    // save mac address
    memcpy(espnow_address, recv_info->src_addr, 6);
    
    registerPeer(espnow_address);

    preferences.putBytes("espnow_address", espnow_address, 6);
    preferences.putBool("espnow_found", true);
    
    // stop broadcast
    espnow_found = true;
  }

  // reply to broadcast so peer can store this address and send initial color
  if (espnow_message_rcv.type == ESPNOW_MSG_DISCOVER) {
    espnowSend(espnow_address, ESPNOW_MSG_COLOR, false, getAnimationColor());
  }

  // if actual touch data sent
  else if (espnow_message_rcv.type == ESPNOW_MSG_DATA) {
    handleReceivedTouch(espnow_message_rcv.touch);
  }

  else if (espnow_message_rcv.type == ESPNOW_MSG_COLOR) {
    setAnimationColor(espnow_message_rcv.color);
  }
}

void launchEspnow() {
  setBlink(1, 255, 255, 0);  // cyan 1Hz
  Serial.println("doing Espnow");

  // starting espnow
  WiFi.mode(WIFI_STA);
  if (esp_now_init() != ESP_OK) {
    Serial.println("Error initializing ESP-NOW");
    handleError(ERROR_ESPNOW_INIT);
  }
  delay(100);  // short delay for init

  // save user for identification in receive callback
  String user = preferences.getString("user", "");
  user.toCharArray(espnow_user, sizeof(espnow_user));
  
  // set user for all sends
  memcpy(espnow_message_send.user, espnow_user, sizeof(espnow_user));

  // register callbacks
  esp_now_register_send_cb(espnowCallbackSent);
  esp_now_register_recv_cb(espnowCallbackReceive);
  
  // get espnow address
  espnow_found = preferences.getBool("espnow_found", false);

  if (espnow_found) {
    // load address from storage
    preferences.getBytes("espnow_address", espnow_address, 6);
    registerPeer(espnow_address);
    espnowSend(espnow_address, ESPNOW_MSG_DISCOVER, false, 0.0f);  // to discover color, if no one answers, that's ok
  }
  else {
    // find via broadcast
    registerPeer(espnow_broadcast_address);
    while (!espnow_found) {
      espnowSend(espnow_broadcast_address, ESPNOW_MSG_DISCOVER, false, 0.0f);  // to discover mac, retry until answered
      delay(1000);
    }
  }

  touchSend = espnowTouchSend;

  return;
}
