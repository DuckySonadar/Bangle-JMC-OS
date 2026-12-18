#pragma once
#include <stdint.h>

#include "inbox.h"

/* The rule for a notification from this app (bundle id) in this category. */
enum rule rules_for(const char *app_id, uint8_t cat);
