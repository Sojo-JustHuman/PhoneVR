// One Euro süzgeci: yavaş harekette titremeyi bastırır, hızlıda gecikme eklemez.
#pragma once
#include "matematik.h"
struct Suzgec {
    float kesim, beta;
    float x = 0, dx = 0;
    bool dolu = false;
    Suzgec(float k = 1, float b = 1) : kesim(k), beta(b) {}
    static float alfa(float k, float dt) { return 1 / (1 + 1 / (6.2831853f * k * dt)); }
    float operator()(float v, float dt) {
        if (!dolu) { dolu = true; dx = 0; return x = v; }
        dt = std::fmax(dt, .001f);
        dx += alfa(1, dt) * ((v - x) / dt - dx);
        return x += alfa(kesim + beta * std::fabs(dx), dt) * (v - x);
    }
};
