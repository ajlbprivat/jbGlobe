#pragma once


void initializeLedController();
void setBlink(float blinkSpeed, int r, int g, int b);
void blinkTimes(float blink_speed, int r, int g, int b, int times);
void startAnimation();
void setAnimationTouch(int touch_n, int touch_dist);
void setAnimationColor(float color_f);
float getAnimationColor();
