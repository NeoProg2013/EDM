#ifndef PERIPHERY_H
#define PERIPHERY_H
#include "core.h"

void periphery_init();
void periphery_hardfault_shutdown();

void periphery_pump_on();
void periphery_pump_off();
bool periphery_pump_is_on();

#endif // PERIPHERY_H
