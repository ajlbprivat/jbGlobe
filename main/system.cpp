#include "system.h"


const String error_descriptions[] = {
  "Unbekannter Fehler",
  "Die Stromversorgung wurde während des Startvorgangs unterbrochen.",
  "Es konnte keine WLAN Verbindung aufgebaut werden.",
  "Es konnte keine Verbindung zum MQTT Broker aufgebaut werden.",
  "ESP-NOW konnte nicht initialisiert werden.",
  "Es konnte kein anderer ESP-NOW Partner gefunden werden.",
  "Es ist ein Fehler beim Senden über ESP-NOW aufgetreten.",
};

const String error_addition = " Durch Klicken auf \"Abbrechen\" oder durch Trennen und Wiederherstellen der Stromzufuhr kann ein weiterer Versuch gestartet werden.";

void emptyDoInLoop() {}

Preferences preferences;
void (*touchSend)(bool);
void (*doInLoop)() = emptyDoInLoop;

void blinkSuccess() {
  blinkTimes(3, 0, 255, 0, 3);
}

void blinkFail() {
  blinkTimes(3, 255, 0, 0, 3);
}

void handleError(int error) {
  Serial.print("handling error: ");
  Serial.println(error_descriptions[error]);
  int prev_fails = preferences.getInt("fails", 0);
  preferences.putInt("fails", prev_fails + 1);
  preferences.putInt("error", error);
  blinkFail();
  ESP.restart();
}
