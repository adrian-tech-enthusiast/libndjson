/**
 * @file allocation_unit_tests.h
 * @brief The tests in which memory is missing.
 */

#ifndef ALLOCATION_UNIT_TESTS_H
#define ALLOCATION_UNIT_TESTS_H

/**
 * Run the tests in which memory is missing: each request for memory fails once alone, and once
 * with all after it.
 *
 * @return int
 *   EXIT_SUCCESS when all of them pass; otherwise EXIT_FAILURE.
 */
int run_allocation_unit_tests(void);

#endif // ALLOCATION_UNIT_TESTS_H
