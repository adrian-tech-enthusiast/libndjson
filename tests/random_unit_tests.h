/**
 * @file random_unit_tests.h
 * @brief Tests the writer and the reader with random values and random texts.
 */
#ifndef RANDOM_UNIT_TESTS_H
#define RANDOM_UNIT_TESTS_H

/**
 * Run the tests that need many values: random ones written and read back, and
 * random texts read in blocks of two sizes. Every run makes the same ones.
 *
 * @return int
 *   EXIT_SUCCESS when all of them pass; otherwise EXIT_FAILURE.
 */
int run_random_unit_tests(void);

#endif // RANDOM_UNIT_TESTS_H
