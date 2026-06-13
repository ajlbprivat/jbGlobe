#pragma once

#include "led_control.h"

#include <Preferences.h>


#define TIMEOUT 5000  // ms

enum {
  ERROR_UNKNOWN,
  ERROR_RESET,
  ERROR_WIFI,
  ERROR_MQTT,
  ERROR_ESPNOW_INIT,
  ERROR_ESPNOW_PEER,
  ERROR_ESPNOW_SEND,
};

extern const String error_descriptions[];
extern const String error_addition;

extern Preferences preferences;
extern void (*touchSend)(bool);
extern void (*doInLoop)();

void handleReceivedTouch(bool touch);

void blinkSuccess();
void blinkFail();
void handleError(int error);
