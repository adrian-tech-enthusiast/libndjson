#ifndef LINE_READER_UNIT_TESTS_H
#define LINE_READER_UNIT_TESTS_H

/**
 * Run the unit tests of the line reader: lines that fill their room, a line far
 * over the limit, and the sizes that no file here can reach, where more room is
 * more than a size_t holds.
 *
 * @return int
 *   EXIT_SUCCESS when all of them pass; otherwise EXIT_FAILURE.
 */
int run_line_reader_unit_tests(void);

#endif // LINE_READER_UNIT_TESTS_H
