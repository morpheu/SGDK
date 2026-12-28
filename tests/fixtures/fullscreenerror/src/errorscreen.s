/*
 * Turns RELEASE_ERROR_HANDLER on for this fixture only. The object is linked
 * before libmd.a, so it replaces the handler of the library.
 */
#define RELEASE_ERROR_HANDLER 1
#include "/sgdk/src/error_a.s"
