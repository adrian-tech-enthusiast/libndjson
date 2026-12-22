#ifndef ALLOCATION_WRAPPER_H
#define ALLOCATION_WRAPPER_H

/**
 * Fail one of the next allocations, and count them from here.
 *
 * The build sends every call of malloc(), realloc(), json_decode() and
 * json_encode() in the library and its tests to the wrappers in
 * allocation_wrapper.c. The two functions of libjson are among them because the
 * wrappers don't reach the allocations inside another library: a call that
 * fails is what this library sees when libjson has no memory left.
 *
 * @param int call_number
 *   Which call of the four functions together fails, from 1; 0 for none.
 */
void allocation_wrapper_fail_call(int call_number);

/**
 * Give the number of calls since allocation_wrapper_fail_call().
 *
 * @return int
 *   The number of calls of the four functions, the failed one included.
 */
int allocation_wrapper_call_count(void);

#endif // ALLOCATION_WRAPPER_H
