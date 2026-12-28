/**
 * @file unreadable_unit_tests.h
 * @brief The tests of files that can't be read.
 */

#ifndef UNREADABLE_UNIT_TESTS_H
#define UNREADABLE_UNIT_TESTS_H

/**
 * Run the tests of files that can't be read, from their first line on or from a later one: the
 * refusal has the reason of the system.
 *
 * @return int
 *   EXIT_SUCCESS when all of them pass; otherwise EXIT_FAILURE.
 */
int run_unreadable_unit_tests(void);

#endif // UNREADABLE_UNIT_TESTS_H
