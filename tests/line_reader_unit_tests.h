#ifndef LINE_READER_UNIT_TESTS_H
#define LINE_READER_UNIT_TESTS_H

#include <allocator_counter.h>

/**
 * Run the unit tests of the line reader: lines that fill their room, a line far
 * over the limit, and the sizes that no file here can reach, where more room is
 * more than a size_t holds.
 *
 * @param struct allocator_counter *counter
 *   The counter that is set as the allocator. It has no block now.
 *
 * @return int
 *   EXIT_SUCCESS when all of them pass; otherwise EXIT_FAILURE.
 */
int run_line_reader_unit_tests(struct allocator_counter *counter);

#endif // LINE_READER_UNIT_TESTS_H
