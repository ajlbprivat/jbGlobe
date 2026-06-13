#include "led_control.h"
#include "system.h"
#include "setup_control.h"
#include "mqtt_control.h"
#include "espnow_control.h"
#include "touch_control.h"
#include "first_startup.h"

#define VERSIONNUMBER "2026-05-22.01"

// settings
#define ALLOWED_FAILS 2  // can try to connect 2 times, after that setup is called
#define RESET_TIMEOUT 2000
#define RUN_TESTING 0  // todo: set to 0 for development, 1 for production, needs other devices with testbench sketch running

enum {
  MODE_SETUP,
  MODE_MQTT,
  MODE_ESPNOW
};

// global variables
bool main_running = false;
bool status_this = false;
bool status_other = false;
int touch_value = 0;
int touch_state = 0;

void startMain() {
  preferences.putInt("fails", 0);
  blinkSuccess();
  touchSend(status_this);
  updateState();
  startAnimation();
  main_running = true;
}

void updateState() {
  touch_state = status_this + status_other;
}

void handleReceivedTouch(bool touch) {
  if (main_running) {
    Serial.print("received touch: ");
    Serial.println((touch ? "on" : "off"));
    status_other = touch;
    updateState();
  }
  else {
    Serial.println("received touch, but main not running yet");
  }
}

void setup() {
  
  // init
  main_running = false;
  Serial.begin(115200);
  Serial.print("Version Number: ");
  Serial.println(VERSIONNUMBER);
  initializeLedController();
  preferences.begin("credentials", false);

  // first startup sequence -> initialize
  if (RUN_TESTING) {
    firstStartup();
  }

  // reset logic
  bool reset = preferences.getBool("reset", false);
  if (reset) {
    preferences.putBool("reset", false);
    preferences.putInt("error", ERROR_RESET);
    launchSetup();
  }

  // connection fail logic
  int fails = preferences.getInt("fails", 0);
  if (fails >= ALLOWED_FAILS) {
    preferences.putInt("fails", 0);  // if setup cancelled or succeeded -> try again
    launchSetup();
  }

  // modes
  int mode = preferences.getInt("mode", MODE_SETUP);
  if (mode == MODE_MQTT or mode == MODE_ESPNOW) {
    // wait if user wants to reset
    setBlink(0, 255, 255, 255);  // permanent white
    preferences.putBool("reset", true);
    delay(RESET_TIMEOUT);
    preferences.putBool("reset", false);
    setBlink(0, 0, 0, 0);
    touchSetup();

    if (mode == MODE_MQTT) {
      launchMqtt();
    }
    else {
      launchEspnow();
    }
    startMain();
  }
  else {
    launchSetup();
  }
}

void loop() {
  // todo add touch
  doInLoop();
  touch_value = getTouch();
  bool new_status_this = (touch_value == TOUCH_FULL);
  if (new_status_this != status_this) {
    status_this = new_status_this;
    touchSend(status_this);
    updateState();
  }
  setAnimationTouch(touch_state, touch_value);
  delay(20);
}
