/**
 * @file allocation_unit_tests.h
 * @brief Tests the library without memory.
 */
#ifndef ALLOCATION_UNIT_TESTS_H
#define ALLOCATION_UNIT_TESTS_H

#include <allocator_counter.h>

/**
 * Test what the library does when there is no memory: each allocation of each job
 * fails in turn, first only that one, and then all from that one on. Every
 * failure must be reported, and no block may be left.
 *
 * @param struct allocator_counter *counter
 *   The counter that is set as the allocator. It has no block now.
 *
 * @return int
 *   EXIT_SUCCESS when every test passes; otherwise EXIT_FAILURE.
 */
int run_allocation_unit_tests(struct allocator_counter *counter);

#endif // ALLOCATION_UNIT_TESTS_H
