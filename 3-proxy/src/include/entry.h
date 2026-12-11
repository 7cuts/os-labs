#ifndef ENTRY_H
#define ENTRY_H

#include "cache.h"

void entry_release(Cache_Entry *e);
void entry_remove(Cache_Entry *e);
Cache_Entry *entry_create(const Http_Request_Target *target);
void entry_destroy(Cache_Entry *e);

const char *entry_state2str(Cache_Entry_State state);

#endif
