#include "delayed.h"
_Static_assert(sizeof(aq_queue) == 152 && sizeof(aq_token) == 8 &&
                   sizeof(aq_job) == 28 && sizeof(aq_range) == 16 &&
                   sizeof(aq_delay) == 44,
               "32-bit profile");
