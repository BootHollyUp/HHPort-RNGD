#pragma once

/* Monotonic milliseconds, for code that measured time with
   emscripten_get_now(): the same clock on the web, CLOCK_MONOTONIC on native
   hosts (Android, Linux). */
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
static inline double Rebel_Now_Ms(void) { return emscripten_get_now(); }
#else
#include <time.h>
static inline double Rebel_Now_Ms(void) {
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1.0e6;
}
#endif
