#ifndef FEEDBACK_H
#define FEEDBACK_H
#include "core.h"

void feedback_init();
void feedback_start();
void feedback_stop();
bool feedback_is_spark_active();
bool feedback_is_short_circuit();

#endif // FEEDBACK_H