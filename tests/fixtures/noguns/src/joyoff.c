/*
 * Turns the optional controllers off for this fixture only. The object is
 * linked before libmd.a, so it replaces joy.o of the library.
 */
#define JOY_ENABLE_MULTITAP     0
#define JOY_ENABLE_MOUSE        0
#define JOY_ENABLE_LIGHTGUN     0
#define JOY_ENABLE_TRACKBALL    0
#include "/sgdk/src/joy.c"
