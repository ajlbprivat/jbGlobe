#include "perlin.h"
#include <Arduino.h>


// fixed seed for now
static const uint8_t perm[512] = {
    151, 160, 137,  91,  90,  15, 131,  13, 201,  95,  96,  53, 194, 233,   7, 225,
    140,  36, 103,  30,  69, 142,   8,  99,  37, 240,  21,  10,  23, 190,   6, 148,
    247, 120, 234,  75,   0,  26, 197,  62,  94, 252, 219, 203, 117,  35,  11,  32,
     57, 177,  33,  88, 237, 149,  56,  87, 174,  20, 125, 136, 171, 168,  68, 175,
     74, 165,  71, 134, 139,  48,  27, 166,  77, 146, 158, 231,  83, 111, 229, 122,
     60, 211, 133, 230, 220, 105,  92,  41,  55,  46, 245,  40, 244, 102, 143,  54,
     65,  25,  63, 161,   1, 216,  80,  73, 209,  76, 132, 187, 208,  89,  18, 169,
    200, 196, 135, 130, 116, 188, 159,  86, 164, 100, 109, 198, 173, 186,   3,  64,
     52, 217, 226, 250, 124, 123,   5, 202,  38, 147, 118, 126, 255,  82,  85, 212,
    207, 206,  59, 227,  47,  16,  58,  17, 182, 189,  28,  42, 223, 183, 170, 213,
    119, 248, 152,   2,  44, 154, 163,  70, 221, 153, 101, 155, 167,  43, 172,   9,
    129,  22,  39, 253,  19,  98, 108, 110,  79, 113, 224, 232, 178, 185, 112, 104,
    218, 246,  97, 228, 251,  34, 242, 193, 238, 210, 144,  12, 191, 179, 162, 241,
     81,  51, 145, 235, 249,  14, 239, 107,  49, 192, 214,  31, 181, 199, 106, 157,
    184,  84, 204, 176, 115, 121,  50,  45, 127,   4, 150, 254, 138, 236, 205,  93,
    222, 114,  67,  29,  24,  72, 243, 141, 128, 195,  78,  66, 215,  61, 156, 180,
    
    151, 160, 137,  91,  90,  15, 131,  13, 201,  95,  96,  53, 194, 233,   7, 225,
    140,  36, 103,  30,  69, 142,   8,  99,  37, 240,  21,  10,  23, 190,   6, 148,
    247, 120, 234,  75,   0,  26, 197,  62,  94, 252, 219, 203, 117,  35,  11,  32,
     57, 177,  33,  88, 237, 149,  56,  87, 174,  20, 125, 136, 171, 168,  68, 175,
     74, 165,  71, 134, 139,  48,  27, 166,  77, 146, 158, 231,  83, 111, 229, 122,
     60, 211, 133, 230, 220, 105,  92,  41,  55,  46, 245,  40, 244, 102, 143,  54,
     65,  25,  63, 161,   1, 216,  80,  73, 209,  76, 132, 187, 208,  89,  18, 169,
    200, 196, 135, 130, 116, 188, 159,  86, 164, 100, 109, 198, 173, 186,   3,  64,
     52, 217, 226, 250, 124, 123,   5, 202,  38, 147, 118, 126, 255,  82,  85, 212,
    207, 206,  59, 227,  47,  16,  58,  17, 182, 189,  28,  42, 223, 183, 170, 213,
    119, 248, 152,   2,  44, 154, 163,  70, 221, 153, 101, 155, 167,  43, 172,   9,
    129,  22,  39, 253,  19,  98, 108, 110,  79, 113, 224, 232, 178, 185, 112, 104,
    218, 246,  97, 228, 251,  34, 242, 193, 238, 210, 144,  12, 191, 179, 162, 241,
     81,  51, 145, 235, 249,  14, 239, 107,  49, 192, 214,  31, 181, 199, 106, 157,
    184,  84, 204, 176, 115, 121,  50,  45, 127,   4, 150, 254, 138, 236, 205,  93,
    222, 114,  67,  29,  24,  72, 243, 141, 128, 195,  78,  66, 215,  61, 156, 180
};

// ---- Utility functions ----

// Smoothstep fade function
static inline float fade_f(float t) {
    // 6t^5 - 15t^4 + 10t^3
    return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
}

// Linear interpolation
static inline float lerp_f(float a, float b, float t) {
    return a + t * (b - a);
}

// Gradient function: maps hash to 8 directions in 2D
static inline float grad_f(int hash, float x, float y) {
    // Use low 3 bits (0-7) to pick direction
    switch (hash & 7) {
        case 0: return  x + y;
        case 1: return -x + y;
        case 2: return  x - y;
        case 3: return -x - y;
        case 4: return  x;
        case 5: return -x;
        case 6: return  y;
        case 7: return -y;
        default: return 0.0f; // should never happen
    }
}

// helper: fast power-of-two wrap (period must be power of two and >0)
static inline int wrap_coord_pow2(int i, int period) {
    return i & (period - 1);
}

// helper: final hash for a lattice coordinate, supports power-of-two periods
// if period_x or period_y is 0 -> treat as non-periodic in that axis (use full perm wrap)
static inline uint8_t latticeHash(int xi, int yi, int period_x, int period_y) {
    int xi_mod = xi;
    int yi_mod = yi;

    // wrap X if period provided (power-of-two)
    if (period_x > 0) {
        xi_mod = wrap_coord_pow2(xi, period_x);
    }

    // wrap Y if period provided (power-of-two)
    if (period_y > 0) {
        yi_mod = wrap_coord_pow2(yi, period_y);
    }

    // Bring into 0..255 domain for perm indexing
    // If axis was non-periodic above, xi_mod/yi_mod may be large; we use &255 below.
    return perm[( (xi_mod & 255) + perm[yi_mod & 255]) & 255];
}

// Core 2D periodic Perlin (returns float in [-1,1])
float perlin2Periodic(float x, float y, int period_x, int period_y) {
    // lattice corner integer coordinates
    int x0 = (int)floorf(x);
    int y0 = (int)floorf(y);

    // fractional part inside the cell
    float x_frac = x - (float)x0;
    float y_frac = y - (float)y0;

    // compute the four hashed gradients for each corner
    // corner (x0, y0)
    uint8_t h00 = latticeHash(x0,     y0,     period_x, period_y);
    // corner (x0+1, y0)
    uint8_t h10 = latticeHash(x0 + 1, y0,     period_x, period_y);
    // corner (x0, y0+1)
    uint8_t h01 = latticeHash(x0,     y0 + 1, period_x, period_y);
    // corner (x0+1, y0+1)
    uint8_t h11 = latticeHash(x0 + 1, y0 + 1, period_x, period_y);

    // distance vectors from each corner to the sample point
    // v00 = (x_frac,        y_frac)
    // v10 = (x_frac - 1.0f, y_frac)
    // v01 = (x_frac,        y_frac - 1.0f)
    // v11 = (x_frac - 1.0f, y_frac - 1.0f)
    float d00 = grad_f(h00, x_frac,         y_frac);
    float d10 = grad_f(h10, x_frac - 1.0f,  y_frac);
    float d01 = grad_f(h01, x_frac,         y_frac - 1.0f);
    float d11 = grad_f(h11, x_frac - 1.0f,  y_frac - 1.0f);

    // fade the fractional positions
    float u = fade_f(x_frac);
    float v = fade_f(y_frac);

    // linear interpolate along x for bottom and top edges
    float ix0 = lerp_f(d00, d10, u); // bottom
    float ix1 = lerp_f(d01, d11, u); // top

    // interpolate along y between the folded x-results
    float value = lerp_f(ix0, ix1, v);

    return value;
}

float perlin2PeriodicOctaves(float x, float y, int period_x, int octaves, float persistence, float lacunarity) {
    if (octaves < 1) return 0;
    float result = 0;
    float amplitude = 1.0f;
    float frequency = 1.0f;
    float amplitude_sum = 0.0f;
    float offset_per_octave = 256 / octaves;
    float offset = 0;
    for (int i = 0; i < octaves; i++) {
        result += perlin2Periodic(x * frequency, y * frequency + offset, period_x * frequency) * amplitude;
        amplitude *= persistence;
        frequency *= lacunarity;
        offset += offset_per_octave;
    }
    return result;
}
