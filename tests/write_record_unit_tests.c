/*
  +----------------------------------------------------------------------+
  | Copyright 2026 Adrián Morelos                                        |
  +----------------------------------------------------------------------+
  | This source file is subject to the Apache License 2.0 that is        |
  | bundled with this package in the file LICENSE, and is available      |
  | through the World Wide Web at                                        |
  | <https://www.apache.org/licenses/LICENSE-2.0>.                       |
  |                                                                      |
  | SPDX-License-Identifier: Apache-2.0                                  |
  +----------------------------------------------------------------------+
  | Author: Adrián Morelos <https://github.com/adrian-tech-enthusiast>   |
  +----------------------------------------------------------------------+
*/

/**
 * @file write_record_unit_tests.c
 * @brief The tests of ndjson_write_record(): the lines, the refusals, a full disk, and values that
 *   are added to a file.
 */

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <filehelper.h>
#include <test.h>
#include "../include/ndjson.h"
#include "answers.h"
#include "write_record_unit_tests.h"

/**
 * The function that these tests check.
 */
#define SUBJECT "ndjson_write_record()"

/**
 * The size of the buffer in front of the full disk.
 */
#define DISK_BUFFER_SIZE 256

/**
 * The file that values are added to.
 */
#define FILE_NAME "values.ndjson"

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
  {"a string with an LF", "\"two\\nlines\"", "\"two\\nlines\"\n"},
  {"a string with a CR", "\"two\\rlines\"", "\"two\\rlines\"\n"},
  {"a key with line breaks", "{\"a\\nb\\rc\": 1}", "{\"a\\nb\\rc\":1}\n"},
  {"a quote, a backslash and a tab", "\"\\\" \\\\ \\t\"", "\"\\\" \\\\ \\t\"\n"},
  {"letters above 127", "\"caf\xC3\xA9 \xE2\x82\xAC\"", "\"caf\xC3\xA9 \xE2\x82\xAC\"\n"},
  {"a number", "42", "42\n"},
  {"true", "true", "true\n"},
  {"false", "false", "false\n"},
  {"null", "null", "null\n"},
};

/**
 * A file, and what it is after a value was added.
 */
struct added_case {

  /**
   * What the file shows.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * What the file holds before.
   *
   * @var const char *earlier_text.
   */
  const char *earlier_text;

  /**
   * What it holds after the value 34.
   *
   * @var const char *expected.
   */
  const char *expected;

  /**
   * What a reader gives then.
   *
   * @var struct answers answers.
   */
  struct answers answers;
};

/**
 * The files that a value is added to. The last three end as a write that failed leaves them.
 */
static const struct added_case added_cases[] = {
  {"an empty file", "", "34\n", {.values = "1:34", .last_status = NDJSON_END, .last_line = 1}},
  {"a file whose last line ends with an LF", "12\n", "12\n34\n", {.values = "1:12 2:34", .last_status = NDJSON_END, .last_line = 2}},
  {"a file whose last line has no line break", "12", "12\n34\n", {.values = "1:12 2:34", .last_status = NDJSON_END, .last_line = 2}},
  {"a file with a part of an object", "5\n{\"id\"", "5\n{\"id\"\n34\n", {.values = "1:5", .last_status = NDJSON_FAILURE, .last_line = 2, .reason = "line 2, column 6: a colon is expected here"}},
  {"a file with a part of a string", "\"Qui", "\"Qui\n34\n", {.values = "", .last_status = NDJSON_FAILURE, .last_line = 1, .reason = "line 1, column 1: this string never closes"}},
  {"a file with a part of a number", "1", "1\n34\n", {.values = "1:1 2:34", .last_status = NDJSON_END, .last_line = 2}},
};

/**
 * Write a value into an empty file, and compare the line.
 *
 * @param const struct value_case *value_case
 *   The value and its line.
 *
 * @return int
 *   The number of failures.
 */
static int check_line(const struct value_case *value_case) {
  struct json *value = json_decode(value_case->json);
  FILE *stream = unit_test_open_text("", 0);
  size_t expected_length = strlen(value_case->expected);
  int wrong_count = (ndjson_write_record(stream, value) != 0);
  wrong_count += !unit_test_stream_holds(stream, value_case->expected, expected_length);
  wrong_count += (file_close(stream) != 0);
  json_destroy(value);
  return unit_test_report(SUBJECT, wrong_count == 0, value_case->name);
}

/**
 * Write a number in Spanish, which writes 2.5 as 2,5. A file has a point.
 *
 * @return int
 *   The number of failures.
 */
static int check_other_language(void) {
  static const struct value_case value_case = {.name = "a number in Spanish", .json = "[-2.5, 1000000]", .expected = "[-2.5,1000000]\n"};
  int failures = unit_test_enter_language("es_ES.utf8", "0,5");
  failures += check_line(&value_case);
  unit_test_leave_language();
  return failures;
}

/**
 * Write one value after the other, and one of them twice.
 *
 * @return int
 *   The number of failures.
 */
static int check_values_in_a_row(void) {
  static const char expected[] = "{\"id\":1}\n[2]\n{\"id\":1}\n";
  struct json *first = json_decode("{\"id\":1}");
  struct json *second = json_decode("[2]");
  FILE *stream = unit_test_open_text("", 0);
  int wrong_count = (ndjson_write_record(stream, first) != 0);
  wrong_count += (ndjson_write_record(stream, second) != 0);
  wrong_count += (ndjson_write_record(stream, first) != 0);
  wrong_count += !unit_test_stream_holds(stream, expected, sizeof(expected) - 1);
  wrong_count += (file_close(stream) != 0);
  json_destroy(first);
  json_destroy(second);
  return unit_test_report(SUBJECT, wrong_count == 0, "three values in a row");
}

/**
 * Tell whether a value is refused for a reason.
 *
 * @param FILE *stream
 *   Where it would go, or NULL.
 * @param const struct json *value
 *   The value, or NULL.
 * @param int expected_error
 *   What errno has to be.
 *
 * @return int
 *   1 when it is; otherwise 0.
 */
static int is_refused(FILE *stream, const struct json *value, int expected_error) {
  errno = 0;
  int status = ndjson_write_record(stream, value);
  return status == 1 && errno == expected_error;
}

/**
 * Make arrays that lie inside each other.
 *
 * @param int level_count
 *   How many levels there are, at least 1.
 *
 * @return struct json*
 *   The outermost array; NULL when it can't be made.
 */
static struct json* make_levels(int level_count) {
  struct json *outermost = json_array();
  for (int level = 1; level < level_count; level++) {
    struct json *array = json_array();

    // An array that can't be added is freed by the call.
    if (json_array_add(array, outermost) != 0) {
      json_destroy(array);
      return NULL;
    }
    outermost = array;
  }
  return outermost;
}

/**
 * Check what is refused before the first byte, and that the stream takes the next value.
 *
 * @return int
 *   The number of failures.
 */
static int check_refusals(void) {
  static const char next_line[] = "null\n";
  struct json *value = json_null();
  FILE *stream = unit_test_open_text("", 0);
  int has_refused = is_refused(NULL, value, EINVAL);
  int failures = unit_test_report(SUBJECT, has_refused, "the stream is NULL");
  has_refused = is_refused(stream, NULL, EINVAL);
  failures += unit_test_report(SUBJECT, has_refused, "the value is NULL");
  struct json *too_deep = make_levels(JSON_MAX_DEPTH + 1);
  has_refused = too_deep != NULL && is_refused(stream, too_deep, EINVAL);
  failures += unit_test_report(SUBJECT, has_refused, "a value with a level too many");
  int wrong_count = (ndjson_write_record(stream, value) != 0);
  wrong_count += !unit_test_stream_holds(stream, next_line, sizeof(next_line) - 1);
  wrong_count += (file_close(stream) != 0);
  json_destroy(value);
  json_destroy(too_deep);
  return failures + unit_test_report(SUBJECT, wrong_count == 0, "the stream is empty after a refusal, and takes the next value");
}

/**
 * Check the deepest value that can be written, and that it can be read again.
 *
 * @return int
 *   The number of failures.
 */
static int check_deepest_value(void) {
  struct json *deepest = make_levels(JSON_MAX_DEPTH);
  FILE *stream = unit_test_open_text("", 0);
  int wrong_count = (ndjson_write_record(stream, deepest) != 0);
  json_destroy(deepest);
  wrong_count += stream == NULL || fseek(stream, 0, SEEK_SET) != 0;
  struct ndjson_reader *reader = ndjson_reader_create(stream, SIZE_MAX);
  struct json *value = NULL;
  wrong_count += (ndjson_read_record(reader, &value) != NDJSON_RECORD);
  json_destroy(value);
  ndjson_reader_destroy(reader);
  wrong_count += (file_close(stream) != 0);
  return unit_test_report(SUBJECT, wrong_count == 0, "a value with the most levels is written, and read again");
}

/**
 * Write a value to a disk that has less room than it needs, and then the next value.
 *
 * @param const struct json *value
 *   The value.
 * @param size_t room
 *   How many bytes the disk takes.
 *
 * @return int
 *   How many things were wrong.
 */
static int write_to_full_disk(const struct json *value, size_t room) {
  char buffer[DISK_BUFFER_SIZE];
  FILE *stream = unit_test_open_nearly_full_disk(buffer, sizeof(buffer), room);
  int wrong_count = !is_refused(stream, value, ENOSPC);

  // The stream has room again now. But a part of the first value may be in the file.
  wrong_count += !is_refused(stream, value, EIO);
  wrong_count += (file_close(stream) != 1);
  if (wrong_count != 0) {
    printf("  With room for %zu bytes, %d things are wrong.\n", room, wrong_count);
  }
  return wrong_count;
}

/**
 * Let the write fail at each byte of a line.
 *
 * @return int
 *   The number of failures.
 */
static int check_full_disk(void) {
  static const char json[] = "{\"id\":7}";
  size_t line_length = strlen(json) + 1; // The LF is the last byte.
  struct json *value = json_decode(json);
  int wrong_count = (value == NULL);
  for (size_t room = 0; room < line_length; room++) {
    wrong_count += write_to_full_disk(value, room);
  }
  int failures = unit_test_report(SUBJECT, wrong_count == 0, "a full disk, at each byte, and no value after it");

  char buffer[DISK_BUFFER_SIZE];
  FILE *stream = unit_test_open_nearly_full_disk(buffer, sizeof(buffer), line_length);
  wrong_count = (ndjson_write_record(stream, value) != 0);
  wrong_count += (file_close(stream) != 1);
  json_destroy(value);
  return failures + unit_test_report(SUBJECT, wrong_count == 0, "with room for the line in the buffer, only the close can tell");
}

/**
 * Check that a stream on which a read has failed is refused.
 *
 * @return int
 *   The number of failures.
 */
static int check_failed_read(void) {
  FILE *stream = fopen(FILE_NAME, "w+b");
  if (stream == NULL) {
    return unit_test_report("fopen()", 0, "the file whose read fails");
  }

  // With "a", it can only be written, so the read fails.
  FILE *written_stream = freopen(FILE_NAME, "ab", stream);
  struct json *value = json_null();
  int wrong_count = written_stream == NULL || fgetc(written_stream) != EOF;
  wrong_count += !is_refused(written_stream, value, EIO);
  wrong_count += (file_close(written_stream) != 1);
  wrong_count += !unit_test_file_holds(FILE_NAME, "", 0);
  wrong_count += (remove(FILE_NAME) != 0);
  json_destroy(value);
  return unit_test_report(SUBJECT, wrong_count == 0, "a stream on which a read has failed takes no value");
}

/**
 * Add the value 34 to the file as the header says.
 *
 * @param const struct added_case *test
 *   The file, and what it is afterwards.
 *
 * @return int
 *   How many things were wrong.
 */
static int add_value(const struct added_case *test) {
  size_t earlier_length = strlen(test->earlier_text);
  size_t expected_length = strlen(test->expected);
  struct json *value = json_number(34);
  int wrong_count = unit_test_write_file(FILE_NAME, test->earlier_text, earlier_length);
  FILE *stream = file_extend(FILE_NAME);
  wrong_count += (ndjson_write_record(stream, value) != 0);
  wrong_count += (file_close(stream) != 0);
  json_destroy(value);
  wrong_count += !unit_test_file_holds(FILE_NAME, test->expected, expected_length);
  return wrong_count;
}

/**
 * Add a value to a file, and read all of them.
 *
 * @param const struct added_case *test
 *   The file, and what it is afterwards.
 *
 * @return int
 *   The number of failures.
 */
static int check_added_value(const struct added_case *test) {
  int wrong_count = add_value(test);
  FILE *stream = file_open(FILE_NAME);
  struct ndjson_reader *reader = ndjson_reader_create(stream, SIZE_MAX);
  struct answers actual;
  answers_read(reader, &actual);
  wrong_count += answers_compare(&actual, &test->answers);
  ndjson_reader_destroy(reader);
  wrong_count += (file_close(stream) != 0);
  wrong_count += (remove(FILE_NAME) != 0);
  return unit_test_report(SUBJECT, wrong_count == 0, test->name);
}

/** {@inheritdoc} */
int run_write_record_unit_tests(void) {
  int failures = 0;
  for (size_t i = 0; i < sizeof(value_cases) / sizeof(value_cases[0]); i++) {
    failures += check_line(&value_cases[i]);
  }
  failures += check_other_language();
  failures += check_values_in_a_row();
  failures += check_refusals();
  failures += check_deepest_value();
  failures += check_full_disk();
  failures += check_failed_read();
  for (size_t i = 0; i < sizeof(added_cases) / sizeof(added_cases[0]); i++) {
    failures += check_added_value(&added_cases[i]);
  }
  return (failures == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
