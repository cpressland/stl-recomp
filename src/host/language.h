#pragma once
#include <stdint.h>
void stl_language_init(const char *user, const char *override);
void stl_language_bind(uint32_t base, uint32_t span);
int stl_language_action(uint32_t atom);
