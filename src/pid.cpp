#include "pid.h"
#include "config.h"

PID pid;

PID::PID() {
    kp = PID_KP;
    ki = PID_KI;
    kd = PID_KD;
    reset();
}

void PID::reset() {
    integral = 0.0f;
    prevMeas = 0.0f;
    dFilt = 0.0f;
    output = 0.0f;
    primed = false;
}

float PID::compute(float setpoint, float measurement, float dt) {
    if (dt < 0.001f) dt = 0.001f;

    float err = setpoint - measurement;

    if (!primed) {
        prevMeas = measurement;
        dFilt = 0.0f;
        primed = true;
    }

    // Производная по измерению (не по ошибке - без скачка при смене уставки),
    // с реальным dt и сглаживанием.
    float d = (measurement - prevMeas) / dt;
    prevMeas = measurement;
    dFilt += PID_D_FILTER * (d - dFilt);

    float pTerm = kp * err;
    float dTerm = -kd * dFilt;

    // Интеграл считается сразу в единицах выхода, поэтому его потолок
    // (PID_I_MAX) реально ограничивает мощность удержания, а не градусы*секунды.
    if (err < PID_I_WINDOW && err > -PID_I_WINDOW) {
        float newI = integral + ki * err * dt;
        float unsat = pTerm + newI + dTerm;
        bool pushingIntoLimit = (unsat > PID_OUT_MAX && err > 0.0f) ||
                                (unsat < 0.0f && err < 0.0f);
        if (!pushingIntoLimit) integral = newI;
    } else if (err <= -PID_I_WINDOW) {
        integral *= 0.97f;      // сильный перегрев: интеграл плавно сбрасываем
    }
    if (integral > PID_I_MAX) integral = PID_I_MAX;
    if (integral < 0.0f) integral = 0.0f;

    output = pTerm + integral + dTerm;
    if (output > PID_OUT_MAX) output = PID_OUT_MAX;
    if (output < 0.0f) output = 0.0f;
    return output;
}
