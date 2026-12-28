/**
 * @file damage_unit_tests.h
 * @brief The tests with the damaged copies of a text.
 */

#ifndef DAMAGE_UNIT_TESTS_H
#define DAMAGE_UNIT_TESTS_H

/**
 * Run the tests with the damaged copies: each one gives what the rules of the format say, and
 * the values of one that is read to its end come back after they were written.
 *
 * @return int
 *   EXIT_SUCCESS when all of them pass; otherwise EXIT_FAILURE.
 */
int run_damage_unit_tests(void);

#endif // DAMAGE_UNIT_TESTS_H
