#pragma once
#if defined(__ANDROID__)
#include_next <malloc.h>
#else
#include "rebel_portable.h"
#endif
