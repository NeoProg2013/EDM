#ifndef PULSE_GENERATOR_H
#define PULSE_GENERATOR_H
#include "core.h"


void pulse_generator_init();
void pulse_generator_start();
void pulse_generator_stop();
void pulse_generator_update();
bool pulse_generator_process();
void pulse_generator_hardfault_shutdown();

// [t1, t0]
uint16_t pulse_generator_get_t0();
uint16_t pulse_generator_get_t1();
void pulse_generator_set_t0(uint16_t t);
void pulse_generator_set_t1(uint16_t t);

bool pulse_generator_is_active();
bool pulse_generator_is_erosion_active();

#endif // PULSE_GENERATOR_H