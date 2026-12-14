#ifndef MINIMIDI_MM1_SESSION_INSTANCE_H
#define MINIMIDI_MM1_SESSION_INSTANCE_H

#include "slice1.h"

/* Storage for static allocation; fields are private to the Session module. */
struct mm1_session {
    mm1_gate gate;
    mm1_state committed;
    mm1_edit last_edit;
};

#endif
