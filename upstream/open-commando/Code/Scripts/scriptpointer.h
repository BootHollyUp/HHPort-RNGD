#pragma once

/*
** Pointers through int custom-event parameters.
**
** Script custom events carry an int parameter. A few scripts pass the address
** of a reply variable (or a parameter string) through it and the receiver
** casts it back, which only works where a pointer fits in an int. On wider
** targets a pointer is registered here and the event carries its token
** instead; the same address always gets the same token, 0 stays nullptr.
** Tokens live for the session (the senders pass stack slots and script
** parameter strings, a bounded set of addresses).
*/
#include <stdint.h>

#if UINTPTR_MAX > 0xFFFFFFFFu
int Script_Pointer_To_Param(const void *pointer);
void *Script_Param_To_Pointer(int param);
#else
inline int Script_Pointer_To_Param(const void *pointer) { return (int)(intptr_t)pointer; }
inline void *Script_Param_To_Pointer(int param) { return (void *)(intptr_t)param; }
#endif
