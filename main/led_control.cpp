#include "led_control.h"
#include "perlin.h"
#include "system.h"

#include <Adafruit_NeoPixel.h>
#include <Arduino.h>


#define LED_PIN 6
#define LED_COUNT 16
#define FPS 50
#define SWITCH_DURATION 1.0f

enum {
  MODE_OFF,
  MODE_BLINK,
  MODE_ANIMATION,
};

// mode configs: set once when starting/ changing mode, no counters
typedef struct {
  int r;
  int g;
  int b;
  float period_duration;
  float half_period_duration;
} BlinkConfig;

typedef struct {
  float r;
  float g;
  float b;
} Color;

typedef struct {
  float angle;
  float color_f;
  float width;
  float weight;
  float brightness;
  float noise_opacity;
  float noise_y;
} AnimationFrameParams;

typedef struct {
  float angle_reset;  // set to -1 when normal moving angle, if >0 angle is set to that value; not mixed when switching phase, always prefer -1
  float angle_speed;
  float color_f_speed;
  float width;
  float weight;
  float brightness;
  float breath_darken;
  float flicker_chance;
  float noise_opacity;
} AnimationParams;

typedef struct AnimationPhase {
  AnimationPhase* next_node;
  float next_duration;
  AnimationPhase* plus_node;
  float plus_duration;
  AnimationPhase* minus_node;
  float minus_duration;

  AnimationParams params;
  int id;
} AnimationPhase;


// animation settings
static const int noise_x_repeat_brightness = 4;  // must be 2^a
static const int noise_x_repeat_color = 1;  // must be 2^a
static const int noise_y_repeat = NOISE_LOOP * 16;
static const int noise_octaves = 4;
static const float noise_persistence = 0.5f;
static const float noise_lacunarity = 2.0f;
static const float breath_speed = 0.1f;

// helper values
static const float frame_duration = 1.0f / FPS;
static const float noise_x_increment_brightness = (float)noise_x_repeat_brightness / LED_COUNT;
static const float noise_x_increment_color = (float)noise_x_repeat_color / LED_COUNT;
static const float noise_y_speed = (float)NOISE_LOOP / noise_y_repeat;
static const float getcolor_adjust = 1.0f / 255.0f / 2.0f;

// helper values calculated later
float glow_array_angles[LED_COUNT];

// globals animation
AnimationPhase* current_animation_phase;
AnimationParams current_animation_params;
AnimationParams last_animation_params;
AnimationParams new_animation_params;
AnimationParams last_animation_params_touched;
AnimationParams new_animation_params_touched;
int last_animation_id = -1;
int new_animation_id = -1;
float progress_left = 0.0f;
float phase_switch_start = 0.0f;
float phase_switch_duration_frames = 0.0f;
int phase_switch_remaining_frames = 0;
bool phase_switch_completed = false;
float current_angle = 0.0f;
float current_color_f = 0.0f;
Color frame_array[LED_COUNT];
int debug_frame_counter = 0;

// globals general
Adafruit_NeoPixel strip(LED_COUNT, LED_PIN, NEO_GRB + NEO_KHZ800);
static TaskHandle_t led_task_handle = nullptr;

int led_mode;
TickType_t current_tick;
float elapsed_time = 0.0f;  // used for frame rendering, not for setting time, is resetted every noise_y_repeat seconds

BlinkConfig current_blink_config;
BlinkConfig new_blink_config;
bool blink_changed = false;

bool animation_touch_changed = false;
int animation_touch_n = 0;
int new_animation_touch_n = 0;
int animation_touch_dist = 0;
int new_animation_touch_dist = 0;

static uint32_t rng_state = 2463534242u;


// states

// angle_reset, angle_speed, color_f_speed, width, weight, brightness, breath_darken, flicker_chance, noise_opacity
//                                    ang_r  ang_s  col_s  width  weigh  brigh  breat  flick  noise
static const AnimationParams ap01 = { -1.0f, 0.0f,  0.0f,  1.0f,  0.0f,  1.0f,  0.8f,  0.0f,  0.0f };
static const AnimationParams ap02 = {  0.0f, 0.0f,  0.0f,  1.0f,  0.0f,  0.8f,  0.0f,  0.0f,  1.0f };
//static const AnimationParams ap10 = { -1.0f, 0.0f,  0.0f,  0.5f,  0.0f,  0.4f,  0.2f,  0.0f,  0.0f };
static const AnimationParams ap11 = { -1.0f, 0.5f,  0.1f, 0.15f, 0.0f,  1.0f,  0.0f,  0.0f,  0.0f };
static const AnimationParams ap12 = { -1.0f, 1.0f, 0.1f, 0.15f, 0.0f,  1.0f,  0.0f,  0.0f,  0.0f };
static const AnimationParams ap20 = { -1.0f, 1.0f, 0.1f, 0.15f, 1.0f,  1.0f,  0.0f,  0.0f,  0.0f };  // circle color
static const AnimationParams ap21 = { -1.0f, 1.5f,  0.20f, 0.2f,  1.0f,  1.0f,  0.0f,  0.0f,  0.0f };  // flicker color
static const AnimationParams ap22 = { -1.0f, 2.0f,  0.40f, 0.5f,  1.0f,  0.8f,  0.0f,  0.0f,  0.0f };  // flicker white
static const AnimationParams ap23 = { -1.0f, 4.0f,  0.80f, 1.0f,  1.0f,  1.0f,  0.0f,  0.3f,  0.0f };  // white
static const AnimationParams ap24 = { -1.0f, 0.0f,  0.0f,  1.0f,  1.0f,  1.0f,  0.0f,  0.0f,  0.0f };  // looks same as ap23, but needed for transition to 01
static const AnimationParams ap25 = { -1.0f, 0.0f,  0.0f,  1.0f,  1.0f,  1.0f,  0.0f,  0.0f,  0.0f };  // looks same as ap24, but 1 touch

// when touch increases (hand comes closer) -> animates between ap02 and ap_touch
static const AnimationParams ap_touch = {  0.0f, 0.0f,  0.0f,  1.0f,  1.0f,  1.0f,  0.0f,  0.0f,  0.0f };

// next_node, next_duration, plus_node, plus_duration, minus_node, minus_duration, params
static AnimationPhase aph01  = { nullptr, 600.0f, nullptr, SWITCH_DURATION, nullptr, SWITCH_DURATION, ap01, 1  };
static AnimationPhase aph02  = { nullptr, 0.0f,   nullptr, SWITCH_DURATION, nullptr, SWITCH_DURATION, ap02, 2  };
//static AnimationPhase aph10a = { nullptr, 0.5f,   nullptr, SWITCH_DURATION, nullptr, SWITCH_DURATION, ap10, 10 };  // a and b for moving plus and minus with transition
//static AnimationPhase aph10b = { nullptr, 0.5f,   nullptr, SWITCH_DURATION, nullptr, SWITCH_DURATION, ap10, 10 };
static AnimationPhase aph11  = { nullptr, 2.0f,   nullptr, SWITCH_DURATION, nullptr, SWITCH_DURATION, ap11, 11 };
static AnimationPhase aph12  = { nullptr, 0.0f,   nullptr, SWITCH_DURATION, nullptr, SWITCH_DURATION, ap12, 12 };
static AnimationPhase aph20  = { nullptr, 1.0f,  nullptr, SWITCH_DURATION, nullptr, SWITCH_DURATION, ap20, 20 };
static AnimationPhase aph21  = { nullptr, 2.0f,  nullptr, SWITCH_DURATION, nullptr, SWITCH_DURATION, ap21, 21 };
static AnimationPhase aph22  = { nullptr, 5.0f,   nullptr, SWITCH_DURATION, nullptr, SWITCH_DURATION, ap22, 22 };
static AnimationPhase aph23  = { nullptr, 0.0f,   nullptr, SWITCH_DURATION, nullptr, SWITCH_DURATION, ap23, 23 };
static AnimationPhase aph24  = { nullptr, 0.0f,   nullptr, SWITCH_DURATION, nullptr, 0.0f,            ap24, 24 };
static AnimationPhase aph25  = { nullptr, 0.0f,   nullptr, 0.0f,            nullptr, 3.0f,            ap25, 25 };

static void initAnimationPhases() {

  aph01.next_node   = &aph02;
  //aph10a.next_node  = &aph11;
  //aph10b.next_node  = &aph02;
  aph11.next_node   = &aph12;
  aph20.next_node   = &aph21;
  aph21.next_node   = &aph22;
  aph22.next_node   = &aph23;
  aph23.next_node   = &aph24;
  
  aph01.plus_node   = &aph11;
  aph02.plus_node   = &aph11;
  //aph10a.plus_node  = &aph20;
  //aph10b.plus_node  = &aph11;
  aph11.plus_node   = &aph20;
  aph12.plus_node   = &aph20;
  aph25.plus_node   = &aph24;

  //aph10a.minus_node = &aph02;
  aph11.minus_node  = &aph02;
  aph12.minus_node  = &aph02;
  aph20.minus_node  = &aph12;
  aph21.minus_node  = &aph12;
  aph22.minus_node  = &aph12;
  aph23.minus_node  = &aph12;
  aph24.minus_node  = &aph25;
  aph25.minus_node  = &aph01;
  
}

// helper funcs

static inline uint32_t fastRand() {
  uint32_t x = rng_state;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  rng_state = x;
  return x;
}


// animation funcs

static void printDebug(float value1) {
  debug_frame_counter++;
  if (debug_frame_counter > 25) {  // every half second (FPS/2)
    debug_frame_counter = 0;
    Serial.println("DEBUG: value1: " + String(value1));
    Serial.println("DEBUG: current:\tangle_reset: " + String(current_animation_params.angle_reset) + "\tangle_speed: " + String(current_animation_params.angle_speed) + "\tcolor_f_speed: " + String(current_animation_params.color_f_speed) + "\twidth: " + String(current_animation_params.width) + "\tweight: " + String(current_animation_params.weight) + "\tbrightness: " + String(current_animation_params.brightness) + "\tbreath_darken: " + String(current_animation_params.breath_darken) + "\tflicker_chance: " + String(current_animation_params.flicker_chance) + "\tnoise_opacity: " + String(current_animation_params.noise_opacity));
  }
}

static inline Color applyBrightness(Color color, float brightness) {
  color.r *= brightness;
  color.g *= brightness;
  color.b *= brightness;
  return color;
}

static inline void applyBrightnessArray(Color arr[], float brightness) {
  for (int i = 0; i < LED_COUNT; i++) {
    arr[i].r *= brightness;
    arr[i].g *= brightness;
    arr[i].b *= brightness;
  }
}

// convert float to 3 floats for rgb
static Color getColor(float v) {
  if (v < 0.0f) v = 0.0f;
  if (v > 1.0f) v = 1.0f;

  float t = v * 3.0f;
  int i = (int)t;
  float i_rest = t - (float)i;

  float t2 = i_rest * 2.0f;
  int j = (int)t2;
  float j_rest = t2 - (float)j;
  j_rest = j_rest / 2;

  Color color = {0.0f, 0.0f, 0.0f};
  float c0;
  float c1;
  float c2;

  if (j == 0) {
    c0 = 1.0f - j_rest;
    c1 = 0.5f + j_rest - getcolor_adjust;
    c2 = 0.0f;
  }

  else {
    c0 = 0.5f - j_rest;
    c1 = 1.0f;
    c2 = j_rest - getcolor_adjust;
    if (c2 < 0.0f) c2 = 0.0f;
  }

  switch (i % 3) {
    case 0: color.r = c0; color.g = c1; color.b = c2; break;
    case 1: color.g = c0; color.b = c1; color.r = c2; break;
    case 2: color.b = c0; color.r = c1; color.g = c2; break;
  }

  return color;
}

static inline float getCircleBrightness(float angle, float width) {
  float mirrored = fabsf(angle - 0.5f) * 2.0f;
  float adjusted = width * 2.0f - 1.0f;
  float v = mirrored + adjusted;
  if (v < 0.0f) v = 0.0f;
  if (v > 1.0f) v = 1.0f;
  return v;
}

static void generateGlowArray(Color output_array[], float width, float add_angle, Color color) {
  for (int i = 0; i < LED_COUNT; i++) {
    float angle = glow_array_angles[i] + add_angle;
    if (angle >= 1.0f) angle -= 1.0f;
    float brightness = getCircleBrightness(angle, width);
    Color scaled_color = applyBrightness(color, brightness);
    output_array[i] = scaled_color;
  }
}

static inline void addColorArrays(Color array1[], Color array2[], float weight) {
  for (int i = 0; i < LED_COUNT; i++) {
    array1[i].r += array2[i].r * weight;
    if (array1[i].r > 1.0f) array1[i].r = 1.0f;
    array1[i].g += array2[i].g * weight;
    if (array1[i].g > 1.0f) array1[i].g = 1.0f;
    array1[i].b += array2[i].b * weight;
    if (array1[i].b > 1.0f) array1[i].b = 1.0f;
  }
}

static inline void combineColorArrays(Color array1[], Color array2[], float weight) {
  float weight1 = 1.0f - weight;
  float weight2 = weight;
  for (int i = 0; i < LED_COUNT; i++) {
    array1[i].r = array1[i].r * weight1 + array2[i].r * weight2;
    array1[i].g = array1[i].g * weight1 + array2[i].g * weight2;
    array1[i].b = array1[i].b * weight1 + array2[i].b * weight2;
  }
}

static void generateNoise(Color output_array[], float y) {
  for (int i = 0; i < LED_COUNT; i++) {
    //float brightness = constrain(perlin2PeriodicOctaves(i * noise_x_increment_brightness, y, noise_x_repeat_brightness, noise_octaves, noise_persistence, noise_lacunarity), 0.0f, 1.0f);
    float color_f = perlin2PeriodicOctaves(i * noise_x_increment_color, y + 128.0f, noise_x_repeat_color, noise_octaves, noise_persistence, noise_lacunarity);
    if (color_f < 0) color_f += 1.0f;
    color_f = constrain(color_f, 0.0f, 1.0f);
    Color color = getColor(color_f);
    //output_array[i] = applyBrightness(color, brightness);
    output_array[i] = color;
  }
}

static void setNewPhase(AnimationPhase* animation_phase, float duration) {
  last_animation_id = new_animation_id;
  new_animation_id = animation_phase->id;
  current_animation_phase = animation_phase;
  phase_switch_duration_frames = (int)(duration * FPS);
  phase_switch_remaining_frames = phase_switch_duration_frames;
  phase_switch_completed = false;
  last_animation_params = current_animation_params;
  new_animation_params = animation_phase->params;
  Serial.println("new phase: " + String(animation_phase->id));
}

static AnimationParams combineAnimationParams(AnimationParams in1, AnimationParams in2, float progress_left) {
  float weight1 = progress_left;
  float weight2 = 1.0f - progress_left;
  float angle_reset;
  if (progress_left > 0.0f && in1.angle_reset < 0.0f || in2.angle_reset < 0.0f) angle_reset = -1.0f;
  else angle_reset = in1.angle_reset * weight1 + in2.angle_reset * weight2;
  AnimationParams out = {
    .angle_reset = angle_reset,
    .angle_speed = in1.angle_speed * weight1 + in2.angle_speed * weight2,
    .color_f_speed = in1.color_f_speed * weight1 + in2.color_f_speed * weight2,
    .width = in1.width * weight1 + in2.width * weight2,
    .weight = in1.weight * weight1 + in2.weight * weight2,
    .brightness = in1.brightness * weight1 + in2.brightness * weight2,
    .breath_darken = in1.breath_darken * weight1 + in2.breath_darken * weight2,
    .flicker_chance = in1.flicker_chance * weight1 + in2.flicker_chance * weight2,
    .noise_opacity = in1.noise_opacity * weight1 + in2.noise_opacity * weight2
  };
  return out;
}

static void updateCurrentAnimationParams() {

  // phase switch
  if (!phase_switch_completed) {  // skip changing when switch already completed
  
    if (phase_switch_duration_frames <= 0) {  // avoid division by zero
      progress_left = 0.0f;
    }
    else {
      progress_left = (float)phase_switch_remaining_frames / phase_switch_duration_frames;
      phase_switch_remaining_frames--;
    }
    if (progress_left <= 0.0f) {
      progress_left = 0.0f;
      phase_switch_completed = true;

      // load next phase if there is one
      if (current_animation_phase->next_node != nullptr) {
        setNewPhase(current_animation_phase->next_node, current_animation_phase->next_duration);
        progress_left = 1.0f;
      }
    }
  }
  
  // animate touch distance
  last_animation_params_touched = last_animation_params;
  new_animation_params_touched = new_animation_params;
  if (animation_touch_dist > 0 && animation_touch_dist < 100) {  // skip 0: won't change anything; skip 100: touch_n must already have changed, would go one phase to far
    //Serial.println(animation_touch_dist);
    if (last_animation_id == 2) {
      last_animation_params_touched = combineAnimationParams(last_animation_params, ap_touch, (100 - animation_touch_dist) * 0.01f);
    }
    if (new_animation_id == 2) {
      new_animation_params_touched = combineAnimationParams(new_animation_params, ap_touch, (100 - animation_touch_dist) * 0.01f);
    }
  }
  current_animation_params = combineAnimationParams(last_animation_params_touched, new_animation_params_touched, progress_left);
}

static AnimationFrameParams getAnimationFrameParams() {
  AnimationParams in_params = current_animation_params;

  if (in_params.angle_reset < 0) {
    // normal moving angle
    current_angle += in_params.angle_speed * frame_duration;  // angle_speed can change when phase transition, so no use in preprocomputing
    if (current_angle >= 1.0f) current_angle -= 1.0f;
  }
  else {
    // reset to specific angle
    current_angle = in_params.angle_reset;
  }
  
  current_color_f += in_params.color_f_speed * frame_duration;
  if (current_color_f >= 1.0f) current_color_f -= 1.0f;

  float width;
  float weight;
  float brightness;

  uint32_t flicker_threshold = (uint32_t)(in_params.flicker_chance * 4294967296.0f);
  
  if (fastRand() < flicker_threshold) {  // this frame white
    width = 1.0;
    weight = 1.0;
    brightness = 1.0;
  }
  else {
    width = in_params.width;
    weight = in_params.weight;
    float breath_phase = elapsed_time * TWO_PI * breath_speed;
    float breath = (sin(breath_phase) + 1.0f) * 0.5f;  // -1..1 -> map to 0..1
    brightness = in_params.brightness * (1.0f - breath * in_params.breath_darken);  // 1.0f - x because darken, not brighten
  }
  
  AnimationFrameParams out_params = {
    .angle = current_angle,
    .color_f = current_color_f,
    .width = width,
    .weight = weight,
    .brightness = brightness,
    .noise_opacity = in_params.noise_opacity,
    .noise_y = noise_y_speed * elapsed_time
  };
  return out_params;
}

static void generateFrame(Color output[], AnimationFrameParams params) {
  float angle1 = params.angle;
  float angle2 = angle1 + 0.5f;
  if (angle2 >= 1.0f) angle2 -= 1.0f;
  Color color1 = getColor(params.color_f);
  Color color2 = {
    .r = 1.0f - color1.r,
    .g = 1.0f - color1.g,
    .b = 1.0f - color1.b
  };
  Color glow2_array[LED_COUNT];
  Color noise_array[LED_COUNT];
  generateGlowArray(output, params.width, angle1, color1);
  generateGlowArray(glow2_array, params.width, angle2, color2);
  addColorArrays(output, glow2_array, params.weight);
  generateNoise(noise_array, params.noise_y);
  combineColorArrays(output, noise_array, params.noise_opacity);
  applyBrightnessArray(output, params.brightness);
}

static void handleTouchChange() {
  if (animation_touch_changed) {
    // move only 1 up or down, because only that defined for phases (if 2: move again in next frame)
    int diff = new_animation_touch_n - animation_touch_n;
    switch (diff) {
      case 1:
        if (current_animation_phase->plus_node != nullptr) {
          setNewPhase(current_animation_phase->plus_node, current_animation_phase->plus_duration);
        } else Serial.println("ERROR: no plus_node");
        break;
      case 2:
        if (current_animation_phase->plus_node != nullptr && current_animation_phase->plus_node->plus_node != nullptr) {
          setNewPhase(current_animation_phase->plus_node->plus_node, current_animation_phase->plus_node->plus_duration);
        } else Serial.println("ERROR: no double plus_node");
        break;
      case -1:
        if (current_animation_phase->minus_node != nullptr) {
          setNewPhase(current_animation_phase->minus_node, current_animation_phase->minus_duration);
        } else Serial.println("ERROR: no minus_node");
        break;
      case -2:
        if (current_animation_phase->minus_node != nullptr && current_animation_phase->minus_node->minus_node != nullptr) {
          setNewPhase(current_animation_phase->minus_node->minus_node, current_animation_phase->minus_node->minus_duration);
        } else Serial.println("ERROR: no double minus_node");
        break;
      default: break;
    }
    animation_touch_n = new_animation_touch_n;
    animation_touch_dist = new_animation_touch_dist;
    animation_touch_changed = false;
  } 
}

static void displayStrip(Color arr[]) {
  for (int i = 0; i < LED_COUNT; i++) {
    Color color = arr[i];
    uint32_t strip_color = strip.Color((uint8_t)(color.r * 255.0f + 0.5f), (uint8_t)(color.g * 255.0f + 0.5f), (uint8_t)(color.b * 255.0f + 0.5f));
    strip.setPixelColor(i, strip_color);
  }
  strip.show();
  //Serial.println(String((uint8_t)(arr[0].r * 255.0f + 0.5f)) + "\t" + String((uint8_t)(arr[0].g * 255.0f + 0.5f)) + "\t" + String((uint8_t)(arr[0].b * 255.0f + 0.5f)));
}

static void renderAnimation() {
  handleTouchChange();
  updateCurrentAnimationParams();
  AnimationFrameParams frame_params = getAnimationFrameParams();
  generateFrame(frame_array, frame_params);
  displayStrip(frame_array);
}


// other mode funcs

static void setAllLeds(int red, int green, int blue) {
    for (int i = 0; i < LED_COUNT; i++) {
        strip.setPixelColor(i, strip.Color(red, green, blue));
    }
    strip.show();
}

static void renderBlink() {
  // handle param change
  if (blink_changed) {
    current_blink_config = new_blink_config;
    blink_changed = false;
  }
  if (elapsed_time > current_blink_config.period_duration) elapsed_time -= current_blink_config.period_duration;
  if (elapsed_time < current_blink_config.half_period_duration) {
    setAllLeds(current_blink_config.r, current_blink_config.g, current_blink_config.b);
  }
  else {
    setAllLeds(0, 0, 0);
  }
}

static void renderOff() {
  setAllLeds(0, 0, 0);
}

static void ledTask(void* parameter) {
  const TickType_t target_frame_ticks = pdMS_TO_TICKS(1000 / FPS);
  current_tick = xTaskGetTickCount();
  for (;;) {
    if (led_mode == MODE_ANIMATION) {
      renderAnimation();
    }
    else if (led_mode == MODE_BLINK) {
      renderBlink();
    }
    else {
      renderOff();
    }
    elapsed_time += frame_duration;
    if (elapsed_time >= noise_y_repeat) elapsed_time -= noise_y_repeat;
    vTaskDelayUntil(&current_tick, target_frame_ticks);  // updates last_wake_time automatically
  }
}


// public funcs

void setAnimationTouch(int touch_n, int touch_dist) {
  while (animation_touch_changed) {}  // wait until copying finished
  new_animation_touch_n = touch_n;
  new_animation_touch_dist = touch_dist;
  animation_touch_changed = true;
}

void setAnimationColor(float color_f) {
  current_color_f = color_f;
}

float getAnimationColor() {
  return current_color_f;
}

void startAnimation() {
  elapsed_time = 0.0f;
  led_mode = MODE_ANIMATION;
}

void setBlink(float blink_speed, int r, int g, int b) {
  while (blink_changed) {}  // wait until copying finished
  new_blink_config.r = r;
  new_blink_config.g = g;
  new_blink_config.b = b;
  new_blink_config.period_duration = 1.0f / blink_speed;
  new_blink_config.half_period_duration = new_blink_config.period_duration * 0.5f;
  elapsed_time = 0.0f;
  led_mode = MODE_BLINK;
  blink_changed = true;
}

void setOff() {
  led_mode = MODE_OFF;
}

void blinkTimes(float blink_speed, int r, int g, int b, int times) {
  if (blink_speed <= 0) return;
  setBlink(blink_speed, r, g, b);
  delay(1000 * (times - 0.5) / blink_speed);
  setOff();  // stop blinking
  delay(500);
}

void initializeLedController() {
  
  // compute helper values once
  for (int i = 0; i < LED_COUNT; i++) {
    glow_array_angles[i] = (float) i / LED_COUNT;
  }
  
  // init configs:
  new_blink_config = current_blink_config;
  
  // init animation
  initAnimationPhases();
  current_animation_phase = &aph02;
  current_animation_params = current_animation_phase->params;
  last_animation_params = current_animation_params;
  new_animation_params = current_animation_params;
  last_animation_id = current_animation_phase->id;
  new_animation_id = current_animation_phase->id;
  
  strip.begin();
  xTaskCreatePinnedToCore(
      ledTask,
      "LED Task",
      4096,
      NULL,
      1,
      &led_task_handle,
      0          // pin to Core 0
  );
}
