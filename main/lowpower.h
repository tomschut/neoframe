#pragma once
#include "config.h"
/* Returns only if remote settings select ac_power. Otherwise sleeps. */
void nf_lowpower_cycle(nf_config *config);
