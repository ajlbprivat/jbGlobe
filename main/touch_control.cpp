#include "touch_control.h"
#include "system.h"
#include <Arduino.h>
#include <algorithm>
#include <cmath>


#define TOUCH_PIN 7
#define TOUCH_MIN 100
#define TOUCH_THRESH_DEFAULT 500
#define TOUCH_SAMPLES 10

// recallibrating
#define SAMPLE_SKIPS 50  // every second
#define SAMPLE_COUNT 60  // one minute
#define RECAL_MAX_DEVIATION 20
#define RECAL_MAX_CHANGE 200
#define RECAL_MIN_CHANGE 10

int touch_base;
int touch_thresh;

size_t sample_index = 0;
size_t skip_index = 0;
int samples[SAMPLE_COUNT];


void touchSetup() {
  touchRead(TOUCH_PIN);  // double because first reading is always shit for some reason
  delay(200);
  
  touch_thresh = preferences.getInt("touch_thresh", 0);
  if (touch_thresh == 0) {
    Serial.println("reseting touch_thresh");
    touch_thresh = TOUCH_THRESH_DEFAULT;
    preferences.putInt("touch_thresh", touch_thresh);
  }
  Serial.print("touch_thresh: ");
  Serial.println(touch_thresh);
  
  touch_base = preferences.getInt("touch_base", 0);
  if (touch_base == 0) {
    setBlink(0, 255, 0, 0);
    Serial.println("calibrating touch_base");
    for (int i = 0; i < TOUCH_SAMPLES; i++) {
      int new_touch_value = touchRead(TOUCH_PIN);
      touch_base += new_touch_value;
      Serial.println(new_touch_value);
      delay(100);
    }
    touch_base /= TOUCH_SAMPLES;
    preferences.putInt("touch_base", touch_base);
    setBlink(0, 0, 0, 0);
  }
  Serial.print("touch_base: ");
  Serial.println(touch_base);
}

int getTouch() {
  int raw_value = touchRead(TOUCH_PIN);

  // recallibrating
  if (skip_index >= SAMPLE_SKIPS) {  // record value if not skipped
    skip_index = 0;
    samples[sample_index] = raw_value;
    sample_index++;
    if (sample_index >= SAMPLE_COUNT) {  // filled all samples -> evalutate
      sample_index = 0;
      size_t median_index = SAMPLE_COUNT / 2;
      std::nth_element(samples, samples + median_index, samples + SAMPLE_COUNT);
      int median = samples[median_index];
      float avg_median_deviation = 0.0f;
      for (int i = 0; i < SAMPLE_COUNT; i++) {
        avg_median_deviation += abs(samples[i] - median);
      }
      avg_median_deviation /= SAMPLE_COUNT;
      int change_amount = abs(median - touch_base);
      //Serial.println("avg_median_deviation: " + String(avg_median_deviation) + ", change_amount: " + String(change_amount));
      if (avg_median_deviation <= RECAL_MAX_DEVIATION && change_amount <= RECAL_MAX_CHANGE && change_amount >= RECAL_MIN_CHANGE) {
        Serial.print("recallibrating touch base to ");
        Serial.println(median);
        touch_base = median;
        preferences.putInt("touch_base", touch_base);  // todo
      }
    }
  }
  skip_index++;

  int current = raw_value - touch_base;
  if (current < TOUCH_MIN) {
    return 0;
  }
  else {
    return constrain(map(current, TOUCH_MIN, touch_thresh, 0, TOUCH_FULL), 0, TOUCH_FULL);
  }
}
