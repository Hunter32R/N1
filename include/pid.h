#pragma once

class PID {
public:
    PID();
    // Сброс состояния. Первый compute() после сброса берёт текущее
    // измерение как "предыдущее" (без скачка производной).
    void reset();
    float compute(float setpoint, float measurement, float dt);

    float kp, ki, kd;

private:
    float integral;     // уже в единицах выхода (0..PID_I_MAX)
    float prevMeas;
    float dFilt;
    float output;
    bool  primed;
};

extern PID pid;
