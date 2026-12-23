#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/line_reader.h"
#include "line_reader_unit_tests.h"
#include "report.h"

/**
 * The function that these tests check.
 */
#define SUBJECT "ndjson_line_reader_add()"

/**
 * The longest of the lines that are read: more than twice the room of the first
 * one, so that some lines fill their room to the last byte.
 */
#define MAX_LINE_LENGTH 600

/**
 * The allocations while all those lines are read: the block, and the room of
 * the line three times, of 256, 512 and 1,024 bytes.
 */
#define LINES_ALLOCATION_COUNT 4

/**
 * Add a byte to a line, with no memory left.
 *
 * @param struct allocator_counter *counter
 *   The counter that is set as the allocator.
 * @param size_t line_length
 *   The bytes that the line holds already.
 * @param size_t line_capacity
 *   The room of the line.
 *
 * @return int
 *   The number of allocations it asked for; -1 when it didn't fail.
 */
static int count_allocations(struct allocator_counter *counter, size_t line_length, size_t line_capacity) {
  struct ndjson_line_reader lines;
  if (ndjson_line_reader_init(&lines, stdin, 1, 1) != 0) {
    return -1;
  }
  lines.line_length = line_length;
  lines.line_capacity = line_capacity;
  // The line doesn't exist, so nothing may be allocated or written.
  size_t earlier_call_count = allocator_counter_calls(counter);
  allocator_counter_fail_from(counter, 1);
  int status = ndjson_line_reader_add(&lines, "a", 1);
  allocator_counter_fail_none(counter);
  size_t call_count = allocator_counter_calls(counter) - earlier_call_count;
  ndjson_line_reader_clear(&lines);
  return (status == 1) ? (int)call_count : -1;
}

/**
 * Read lines of every length around the room of a line, each with a CR.
 *
 * @param struct allocator_counter *counter
 *   The counter that is set as the allocator.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_lengths(struct allocator_counter *counter) {
  FILE *stream = tmpfile();
  if (stream == NULL) {
    return report_check("ndjson_line_reader_next()", 0, "a temporary file can't be made");
  }
  for (int length = 1; length <= MAX_LINE_LENGTH; length++) {
    fprintf(stream, "%0*d\r\n", length, 7);
  }
  rewind(stream);
  size_t earlier_call_count = allocator_counter_calls(counter);
  struct ndjson_line_reader lines;
  if (ndjson_line_reader_init(&lines, stream, SIZE_MAX, MAX_LINE_LENGTH) != 0) {
    fclose(stream);
    return report_check("ndjson_line_reader_next()", 0, "there is no memory left for the test");
  }
  int is_as_expected = 1;
  for (size_t length = 1; (length <= MAX_LINE_LENGTH) && (is_as_expected != 0); length++) {
    enum ndjson_line_result result = ndjson_line_reader_next(&lines);
    is_as_expected = (result == NDJSON_LINE_TEXT) && (lines.line_length == length) && (strlen(lines.line) == length);
  }
  size_t call_count = allocator_counter_calls(counter) - earlier_call_count;
  ndjson_line_reader_clear(&lines);
  fclose(stream);
  int failures = report_check("ndjson_line_reader_next()", is_as_expected, "lines of every length, without their CR");
  failures += report_check("ndjson_line_reader_next()", (call_count == LINES_ALLOCATION_COUNT), "every line uses the same room");
  return failures;
}

/**
 * Read a line far over the limit, and check that it isn't kept.
 *
 * @param size_t block_size
 *   The number of bytes to read at a time.
 * @param const char *description
 *   What the size shows.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_long_line(size_t block_size, const char *description) {
  FILE *stream = tmpfile();
  if (stream == NULL) {
    return report_check("ndjson_line_reader_next()", 0, "a temporary file can't be made");
  }
  fprintf(stream, "%0*d\n", 10 * MAX_LINE_LENGTH, 7);
  rewind(stream);
  struct ndjson_line_reader lines;
  if (ndjson_line_reader_init(&lines, stream, 4, block_size) != 0) {
    fclose(stream);
    return report_check("ndjson_line_reader_next()", 0, "there is no memory left for the test");
  }
  enum ndjson_line_result result = ndjson_line_reader_next(&lines);
  // No more than the limit, and the byte that could have been a CR.
  int is_as_expected = (result == NDJSON_LINE_TOO_LONG) && (lines.line_length <= 5);
  ndjson_line_reader_clear(&lines);
  fclose(stream);
  return report_check("ndjson_line_reader_next()", is_as_expected, description);
}

/** {@inheritdoc} */
int run_line_reader_unit_tests(struct allocator_counter *counter) {
  size_t half = SIZE_MAX / 2;
  int call_count = count_allocations(counter, half, half);
  int failures = report_check(SUBJECT, (call_count == 1), "twice the room still has a size");
  call_count = count_allocations(counter, half + 1, half + 1);
  failures += report_check(SUBJECT, (call_count == 0), "twice the room has no size");
  call_count = count_allocations(counter, SIZE_MAX - 1, SIZE_MAX);
  failures += report_check(SUBJECT, (call_count == 0), "the line and its zero byte have no size");
  failures += check_lengths(counter);
  failures += check_long_line(1, "a line over the limit isn't kept, byte by byte");
  failures += check_long_line(MAX_LINE_LENGTH, "a line over the limit isn't kept, in large blocks");
  size_t block_count = allocator_counter_blocks(counter);
  failures += report_check("ndjson_line_reader_clear()", (block_count == 0), "no block is left");
  if (failures > 0) {
    printf("%d checks of the line reader failed.\n", failures);
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
