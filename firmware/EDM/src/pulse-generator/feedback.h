#ifndef FEEDBACK_H
#define FEEDBACK_H
#include "core.h"

void feedback_init();
void feedback_start();
void feedback_stop();

// first: counter
// second: t0, [us]
std::pair<uint32_t, uint32_t> feedback_read();

#endif // FEEDBACK_H