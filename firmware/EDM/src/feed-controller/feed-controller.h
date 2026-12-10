#ifndef FEED_CONTROLLER_H
#define FEED_CONTROLLER_H
#include "core.h"

void tension_init();
void tension_start();
void tension_stop();
void tension_process();
void tension_hardfault_shutdown();

uint16_t tension_get_feeder_period_us();
uint16_t tension_get_brake_period_us();
uint16_t tension_get_tension_g();


#endif // FEED_CONTROLLER_H