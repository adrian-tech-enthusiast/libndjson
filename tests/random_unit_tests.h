/**
 * @file random_unit_tests.h
 * @brief The tests with random values and random texts.
 */

#ifndef RANDOM_UNIT_TESTS_H
#define RANDOM_UNIT_TESTS_H

/**
 * Run the tests with random values, which are written and read back, and with random texts,
 * which give what the rules of the format say. Each run has the same ones.
 *
 * @return int
 *   EXIT_SUCCESS when all of them pass; otherwise EXIT_FAILURE.
 */
int run_random_unit_tests(void);

#endif // RANDOM_UNIT_TESTS_H
