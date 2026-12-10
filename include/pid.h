#pragma once

class PID {
public:
    PID();
    void reset();
    float compute(float setpoint, float measurement, float dt);
    
    float kp, ki, kd;
    
private:
    float integral;
    float prevError;
    float output;
};

extern PID pid;
