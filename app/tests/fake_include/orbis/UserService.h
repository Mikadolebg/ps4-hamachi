#pragma once

#include <orbis/libkernel.h>
typedef struct
{
    int priority;
} OrbisUserServiceInitializeParams;
int sceUserServiceInitialize(OrbisUserServiceInitializeParams* params);
int sceUserServiceGetInitialUser(int* user);
