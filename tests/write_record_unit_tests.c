#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../include/ndjson.h"
#include "allocation_wrapper.h"
#include "report.h"
#include "write_record_unit_tests.h"

/**
 * The function that these tests check.
 */
#define SUBJECT "ndjson_write_record()"

/**
 * The room for what is read back: more than any test here writes.
 */
#define MAX_WRITTEN_LENGTH 128

/**
 * A device of Linux that takes no byte: every write fails as on a full disk.
 */
#define FULL_DISK_PATH "/dev/full"

/**
 * The size of the buffer in front of the full disk. It is large enough for the
 * C library to fill it before it asks the disk.
 */
#define DISK_BUFFER_SIZE 256

/**
 * A value, and the line it is written as.
 */
struct value_case {

  /**
   * What the value shows.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * The value as a JSON text, with spaces that the line doesn't have.
   *
   * @var const char *json.
   */
  const char *json;

  /**
   * The line expected.
   *
   * @var const char *expected.
   */
  const char *expected;
};

/**
 * The values that are written, each with its line.
 */
static const struct value_case value_cases[] = {
  {"an object", "{ \"id\": 7, \"name\": \"Quito\" }", "{\"id\":7,\"name\":\"Quito\"}\n"},
  {"an array", "[1, 2.5, -3]", "[1,2.5,-3]\n"},
  {"values inside one another", "{\"a\": [ {\"b\": [] }, {} ], \"c\": null}", "{\"a\":[{\"b\":[]},{}],\"c\":null}\n"},
  {"an empty object", "{ }", "{}\n"},
  {"an empty array", "[ ]", "[]\n"},
  {"a string", "\"two words\"", "\"two words\"\n"},
  {"an empty string", "\"\"", "\"\"\n"},
  {"letters above 127", "\"caf\xC3\xA9 \xE2\x82\xAC\"", "\"caf\xC3\xA9 \xE2\x82\xAC\"\n"},
  {"a number", "42", "42\n"},
  {"true", "true", "true\n"},
  {"false", "false", "false\n"},
  {"null", "null", "null\n"},
};

/**
 * Compare all that a stream holds with the bytes expected.
 *
 * @param FILE *stream
 *   The stream, open for reading too.
 * @param const char *expected
 *   The bytes expected.
 *
 * @return int
 *   1 when they are the same; otherwise 0.
 */
static int holds(FILE *stream, const char *expected) {
  char written[MAX_WRITTEN_LENGTH];
  size_t expected_length = strlen(expected);
  rewind(stream);
  size_t written_length = fread(written, 1, sizeof(written), stream);
  if (written_length != expected_length) {
    return 0;
  }
  return (memcmp(written, expected, expected_length) == 0);
}

/**
 * Write a value into an empty file, and compare what the file holds.
 *
 * @param struct json *value
 *   The value, or NULL.
 * @param int expected_status
 *   What ndjson_write_record() has to return.
 * @param const char *expected
 *   What the file has to hold.
 *
 * @return int
 *   1 when both are as expected; otherwise 0.
 */
static int writes(struct json *value, int expected_status, const char *expected) {
  FILE *stream = tmpfile();
  if (stream == NULL) {
    printf("A temporary file can't be made.\n");
    return 0;
  }
  int status = ndjson_write_record(stream, value);
  int is_as_expected = (status == expected_status) && (holds(stream, expected) != 0);
  fclose(stream);
  return is_as_expected;
}

/**
 * Write each value of the table, and compare its line.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_values(void) {
  int failures = 0;
  size_t case_count = sizeof(value_cases) / sizeof(value_cases[0]);
  for (size_t i = 0; i < case_count; i++) {
    struct json *value = json_decode(value_cases[i].json);
    int is_as_expected = (value != NULL) && (writes(value, 0, value_cases[i].expected) != 0);
    failures += report_check(SUBJECT, is_as_expected, value_cases[i].name);
    json_destroy(value);
  }
  return failures;
}

/**
 * Check that a string with a line break never becomes two lines.
 *
 * @param const char *string
 *   The string.
 * @param const char *name
 *   What the string shows.
 *
 * @return int
 *   0 when the check passed; otherwise 1.
 */
static int check_line_break(const char *string, const char *name) {
  struct json *value = json_string(string);
  int is_as_expected = (value != NULL) && (writes(value, 1, "") != 0);
  json_destroy(value);
  return report_check(SUBJECT, is_as_expected, name);
}

/**
 * Check the values and the arguments that are refused, with nothing written.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_refusals(void) {
  int failures = check_line_break("two\nlines", "a string with an LF");
  failures += check_line_break("two\rlines", "a string with a CR");
  struct json *not_a_number = json_number(NAN);
  int is_as_expected = (not_a_number != NULL) && (writes(not_a_number, 1, "") != 0);
  failures += report_check(SUBJECT, is_as_expected, "a number that isn't finite");
  json_destroy(not_a_number);
  is_as_expected = writes(NULL, 1, "");
  failures += report_check(SUBJECT, is_as_expected, "the value is NULL");
  struct json *value = json_null();
  int status = ndjson_write_record(NULL, value);
  failures += report_check(SUBJECT, (value != NULL) && (status == 1), "the stream is NULL");
  json_destroy(value);
  return failures;
}

/**
 * Check that values follow one another, one on each line, and that a value can
 * be written twice.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_values_in_a_row(void) {
  struct json *first = json_decode("{\"id\":1}");
  struct json *second = json_decode("[2]");
  FILE *stream = tmpfile();
  int is_ready = (first != NULL) && (second != NULL) && (stream != NULL);
  int failures = 1;
  if (is_ready != 0) {
    int status = ndjson_write_record(stream, first);
    status += ndjson_write_record(stream, second);
    status += ndjson_write_record(stream, first);
    int is_as_expected = (status == 0) && (holds(stream, "{\"id\":1}\n[2]\n{\"id\":1}\n") != 0);
    failures = report_check(SUBJECT, is_as_expected, "three values in a row");
  }
  if (stream != NULL) {
    fclose(stream);
  }
  json_destroy(first);
  json_destroy(second);
  return failures;
}

/**
 * Write a value to a full disk, through a buffer with little room left.
 *
 * @param struct json *value
 *   The value.
 * @param size_t room
 *   The number of bytes that the buffer still takes. The next one is the first
 *   that the disk is asked for.
 *
 * @return int
 *   What ndjson_write_record() returned; -1 when the test itself failed.
 */
static int write_to_full_disk(struct json *value, size_t room) {
  char buffer[DISK_BUFFER_SIZE];
  FILE *stream = fopen(FULL_DISK_PATH, "w");
  if (stream == NULL) {
    return -1;
  }
  if (setvbuf(stream, buffer, _IOFBF, sizeof(buffer)) != 0) {
    fclose(stream);
    return -1;
  }
  for (size_t i = room; i < sizeof(buffer); i++) {
    fputc('x', stream);
  }
  int status = -1;
  if (ferror(stream) == 0) {
    status = ndjson_write_record(stream, value);
  }
  // What is in the buffer can't be written either.
  fclose(stream);
  return status;
}

/**
 * Fail the write at each byte of a line.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_failed_writes(void) {
  const char *json = "{\"id\":7}";
  struct json *value = json_decode(json);
  if (value == NULL) {
    return report_check(SUBJECT, 0, "a value for the full disk can't be made");
  }
  // The line is the text and an LF.
  size_t line_length = strlen(json) + 1;
  int is_each_reported = 1;
  for (size_t room = 0; room < line_length; room++) {
    int status = write_to_full_disk(value, room);
    if (status != 1) {
      printf("With room for %zu bytes, ndjson_write_record() returned %d.\n", room, status);
      is_each_reported = 0;
    }
  }
  int failures = report_check(SUBJECT, is_each_reported, "a full disk, at each byte");
  // With room for the whole line, only fclose() can see the full disk.
  int whole_status = write_to_full_disk(value, line_length);
  failures += report_check(SUBJECT, (whole_status == 0), "a full disk behind a buffer with room for the line");
  json_destroy(value);
  return failures;
}

/**
 * Write a value when there is no memory left for its text.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_failed_allocation(void) {
  FILE *stream = tmpfile();
  if (stream == NULL) {
    return report_check(SUBJECT, 0, "a temporary file can't be made");
  }
  struct json *value = json_decode("[1,2]");
  allocation_wrapper_fail_call(1);
  int status = ndjson_write_record(stream, value);
  int call_count = allocation_wrapper_call_count();
  allocation_wrapper_fail_call(0);
  int is_as_expected = (status == 1) && (call_count == 1) && (holds(stream, "") != 0);
  int failures = report_check(SUBJECT, is_as_expected, "there is no memory left for the text");
  fclose(stream);
  json_destroy(value);
  return failures;
}

/** {@inheritdoc} */
int run_write_record_unit_tests(void) {
  int failures = check_values();
  failures += check_refusals();
  failures += check_values_in_a_row();
  failures += check_failed_allocation();
  failures += check_failed_writes();
  if (failures > 0) {
    printf("%d checks of ndjson_write_record() failed.\n", failures);
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
