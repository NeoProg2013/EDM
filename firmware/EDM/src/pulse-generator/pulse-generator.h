#ifndef PULSE_GENERATOR_H
#define PULSE_GENERATOR_H
#include "core.h"


void pulse_generator_init();
void pulse_generator_start();
void pulse_generator_stop();
void pulse_generator_update();
void pulse_generator_process();

// [t1, t0]
std::pair<uint16_t, uint16_t> pulse_generator_get_pulse();
void pulse_generator_set_t1_us(uint16_t t1, uint16_t t0);

uint16_t pulse_generator_get_freq();
bool pulse_generator_is_erosion_active();

#endif // PULSE_GENERATOR_H