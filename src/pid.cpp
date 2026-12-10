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
    prevError = 0.0f;
    output = 0.0f;
}

float PID::compute(float setpoint, float measurement, float dt) {
    float error = setpoint - measurement;
    
    integral += error * dt;
    if (integral > PID_INTEGRAL_MAX) integral = PID_INTEGRAL_MAX;
    if (integral < -PID_INTEGRAL_MAX) integral = -PID_INTEGRAL_MAX;
    
    float derivative = -(measurement - prevError) / dt;
    prevError = measurement;
    
    output = kp * error + ki * integral + kd * derivative;
    
    if (output > PID_OUT_MAX) output = PID_OUT_MAX;
    if (output < 0.0f) output = 0.0f;
    
    return output;
}
