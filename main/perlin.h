#pragma once
#include <stdint.h>


#define NOISE_LOOP 256

float perlin2Periodic(float x, float y, int period_x = 0, int period_y = 0);  // main function
float perlin2PeriodicOctaves(float x, float y, int period_x, int octaves, float persistence, float lacunarity);
