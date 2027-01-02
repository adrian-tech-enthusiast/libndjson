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
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include <file_stream.h>
#include <json.h>
#include <test.h>
#include <test_files.h>
#include <test_surroundings.h>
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
   * What ndjson_read_all() gives then.
   *
   * @var struct answers answers.
   */
  struct answers answers;
};

/**
 * The files that a value is added to. The last three end as a write that failed leaves them.
 */
static const struct added_case added_cases[] = {
  {"an empty file", "", "34\n", {.values = "1:34", .status = NDJSON_OK, .last_line = 1}},
  {"a file whose last line ends with an LF", "12\n", "12\n34\n", {.values = "1:12 2:34", .status = NDJSON_OK, .last_line = 2}},
  {"a file whose last line has no line break", "12", "12\n34\n", {.values = "1:12 2:34", .status = NDJSON_OK, .last_line = 2}},
  {"a file with a part of an object", "5\n{\"id\"", "5\n{\"id\"\n34\n", {.values = "1:5", .status = NDJSON_WRONG_FORM, .last_line = 2, .text = "line 2, column 6: a colon is expected here"}},
  {"a file with a part of a string", "\"Qui", "\"Qui\n34\n", {.values = "", .status = NDJSON_WRONG_FORM, .last_line = 1, .text = "line 1, column 1: this string never closes"}},
  {"a file with a part of a number", "1", "1\n34\n", {.values = "1:1 2:34", .status = NDJSON_OK, .last_line = 2}},
};

/**
 * A value that can't be written, and what is said about it.
 */
struct refused_case {

  /**
   * What the value shows.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * Makes the value.
   *
   * @var struct json* (*make)(void).
   */
  struct json* (*make)(void);

  /**
   * The status expected.
   *
   * @var enum ndjson_status status.
   */
  enum ndjson_status status;

  /**
   * The reason expected.
   *
   * @var const char *reason.
   */
  const char *reason;
};

/**
 * Write a value into an empty file, and compare the line.
 *
 * @param const struct value_case *value_case
 *   The value and its line.
 *
 * @return size_t
 *   The number of failures.
 */
static size_t check_line(const struct value_case *value_case) {
  struct json *value = json_decode(value_case->json, NULL);
  FILE *stream = unit_test_open_text("");
  size_t expected_length = strlen(value_case->expected);
  struct ndjson_error error = {.status = NDJSON_BAD_ARGUMENT, .line = 7, .column = 7, .system_error = 7, .reason = "what was there before"};
  enum ndjson_status status = ndjson_write_record(stream, value, &error);
  size_t wrong_count = (status != NDJSON_OK || error.status != NDJSON_OK) ? 1 : 0;
  wrong_count += (error.line != 0 || error.column != 0) ? 1 : 0;
  wrong_count += (error.system_error != 0 || error.reason[0] != '\0') ? 1 : 0;
  wrong_count += unit_test_has_stream_bytes(stream, value_case->expected, expected_length) ? 0 : 1;
  wrong_count += (file_close(stream, NULL) != FILE_OK) ? 1 : 0;
  json_destroy(&value);
  return unit_test_report(SUBJECT, value_case->name, wrong_count == 0);
}

/**
 * Write a number in Spanish, which writes 2.5 as 2,5. A file has a point.
 *
 * @param void *context
 *   Not used.
 *
 * @return size_t
 *   The number of failures.
 */
static size_t check_number_in_language(void *context) {
  (void)context;
  static const struct value_case value_case = {.name = "a number in Spanish", .json = "[-2.5, 1000000]", .expected = "[-2.5,1000000]\n"};
  return check_line(&value_case);
}

/**
 * Write one value after the other, and one of them twice.
 *
 * @return size_t
 *   The number of failures.
 */
static size_t check_values_in_a_row(void) {
  static const char expected[] = "{\"id\":1}\n[2]\n{\"id\":1}\n";
  struct json *first = json_decode("{\"id\":1}", NULL);
  struct json *second = json_decode("[2]", NULL);
  FILE *stream = unit_test_open_text("");
  const struct json *const values[] = {first, second, first};
  size_t wrong_count = 0;
  for (size_t i = 0; i < 3; i++) {
    enum ndjson_status status = ndjson_write_record(stream, values[i], NULL);
    wrong_count += (status != NDJSON_OK) ? 1 : 0;
  }
  wrong_count += unit_test_has_stream_bytes(stream, expected, sizeof(expected) - 1) ? 0 : 1;
  wrong_count += (file_close(stream, NULL) != FILE_OK) ? 1 : 0;
  json_destroy(&first);
  json_destroy(&second);
  return unit_test_report(SUBJECT, "three values in a row", wrong_count == 0);
}

/**
 * Tell whether a value is refused, with an error and without one.
 *
 * @param FILE *stream
 *   Where it would go, or NULL.
 * @param const struct json *value
 *   The value, or NULL.
 * @param const struct ndjson_error *expected
 *   What the error has to hold.
 *
 * @return bool
 *   True when it is.
 */
static bool is_refused(FILE *stream, const struct json *value, const struct ndjson_error *expected) {
  struct ndjson_error error = {.status = NDJSON_OK, .line = 7, .column = 7, .system_error = 7, .reason = "what was there before"};
  enum ndjson_status status = ndjson_write_record(stream, value, &error);
  bool is_status_right = (status == expected->status && error.status == expected->status);
  bool is_place_right = error.line == 0 && error.column == 0 && error.system_error == expected->system_error;
  bool is_right = is_status_right && is_place_right && strcmp(error.reason, expected->reason) == 0;
  if (!is_right) {
    printf("  The status is %d, the number of the system %d and the reason \"%s\".\n", (int)status, error.system_error, error.reason);
  }
  return is_right;
}

/**
 * Make arrays that lie inside each other.
 *
 * @param int level_count
 *   How many levels there are, at least 1.
 *
 * @return struct json*
 *   The outermost array.
 */
static struct json* make_levels(int level_count) {
  struct json *outermost = json_array();
  for (int level = 1; level < level_count; level++) {
    struct json *array = json_array();

    // An array without memory remembers that, and isn't written.
    json_array_add(array, outermost);
    outermost = array;
  }
  return outermost;
}

/**
 * Make a value with a level too many.
 *
 * @return struct json*
 *   The value.
 */
static struct json* make_too_deep_value(void) {
  return make_levels(JSON_MAX_DEPTH + 1);
}

/**
 * Make an object with a number that is none.
 *
 * @return struct json*
 *   The value.
 */
static struct json* make_value_with_nan(void) {
  struct json *value = json_object();
  struct json *height = json_number(NAN);
  json_object_add(value, "height", height);
  return value;
}

/**
 * Make an array that could not take its child, because the memory for the child was missing.
 *
 * @return struct json*
 *   The value.
 */
static struct json* make_value_without_child(void) {
  struct json *value = json_array();
  json_array_add(value, NULL);
  return value;
}

/**
 * Make an object that got a member without a name.
 *
 * @return struct json*
 *   The value.
 */
static struct json* make_value_without_name(void) {
  struct json *value = json_object();
  struct json *child = json_null();
  json_object_add(value, NULL, child);
  return value;
}

/**
 * The values that JSON can't hold, or that aren't whole.
 */
static const struct refused_case refused_cases[] = {
  {"a value with a level too many", make_too_deep_value, NDJSON_TOO_LARGE, "arrays and objects lie too deep inside each other"},
  {"a number that is NaN", make_value_with_nan, NDJSON_NOT_FINITE, "the member \"height\" has a number that isn't finite"},
  {"an array whose child had no memory", make_value_without_child, NDJSON_NO_MEMORY, "there is not enough memory"},
  {"an object whose member has no name", make_value_without_name, NDJSON_BAD_ARGUMENT, "a child was added without a name or a value, or it is in a tree already"},
};

/**
 * Check each value that can't be written.
 *
 * @param FILE *stream
 *   Where it would go.
 *
 * @return size_t
 *   The number of failures.
 */
static size_t check_refused_values(FILE *stream) {
  size_t failures = 0;
  for (size_t i = 0; i < sizeof(refused_cases) / sizeof(refused_cases[0]); i++) {
    const struct refused_case *test = &refused_cases[i];
    struct json *value = test->make();
    struct ndjson_error expected = {.status = test->status};
    (void)snprintf(expected.reason, sizeof(expected.reason), "%s", test->reason); // It fits.
    bool has_refused = is_refused(stream, value, &expected);
    enum ndjson_status status = ndjson_write_record(stream, value, NULL);
    json_destroy(&value);
    failures += unit_test_report(SUBJECT, test->name, has_refused && status == test->status);
  }
  return failures;
}

/**
 * Check what is refused before the first byte, and that the stream takes the next value.
 *
 * @return size_t
 *   The number of failures.
 */
static size_t check_refusals(void) {
  static const char next_line[] = "null\n";
  static const struct ndjson_error no_stream = {.status = NDJSON_BAD_ARGUMENT, .reason = "the stream is NULL"};
  static const struct ndjson_error no_value = {.status = NDJSON_BAD_ARGUMENT, .reason = "the value is NULL"};
  struct json *value = json_null();
  FILE *stream = unit_test_open_text("");
  bool has_refused = is_refused(NULL, value, &no_stream);
  size_t failures = unit_test_report(SUBJECT, "the stream is NULL", has_refused);
  has_refused = is_refused(stream, NULL, &no_value);
  failures += unit_test_report(SUBJECT, "the value is NULL", has_refused);
  failures += check_refused_values(stream);
  enum ndjson_status status = ndjson_write_record(stream, value, NULL);
  size_t wrong_count = (status != NDJSON_OK) ? 1 : 0;
  wrong_count += unit_test_has_stream_bytes(stream, next_line, sizeof(next_line) - 1) ? 0 : 1;
  wrong_count += (file_close(stream, NULL) != FILE_OK) ? 1 : 0;
  json_destroy(&value);
  return failures + unit_test_report(SUBJECT, "the stream is empty after a refusal, and takes the next value", wrong_count == 0);
}

/**
 * Check that a stream that was set to wide characters is refused.
 *
 * @return size_t
 *   The number of failures: 0 or 1.
 */
static size_t check_wide_stream(void) {
  static const struct ndjson_error wide = {.status = NDJSON_BAD_ARGUMENT, .reason = "the stream was set to wide characters"};
  FILE *stream = fopen(FILE_NAME, "wb");
  if (stream == NULL) {
    return unit_test_report("fopen()", "the file for wide characters", false);
  }
  int orientation = fwide(stream, 1);
  struct json *value = json_null();
  bool has_refused = is_refused(stream, value, &wide);
  json_destroy(&value);
  fclose(stream);
  bool is_empty = unit_test_has_file_bytes(FILE_NAME, "", 0);
  int remove_status = remove(FILE_NAME);
  return unit_test_report(SUBJECT, "a stream that was set to wide characters", orientation > 0 && has_refused && is_empty) + unit_test_int("the file for wide characters is removed", remove_status, 0);
}

/**
 * Check the deepest value that can be written, and that it can be read again.
 *
 * @return size_t
 *   The number of failures.
 */
static size_t check_deepest_value(void) {
  struct json *deepest = make_levels(JSON_MAX_DEPTH);
  FILE *stream = unit_test_open_text("");
  FILE *copy = unit_test_open_text("");
  enum ndjson_status status = ndjson_write_record(stream, deepest, NULL);
  json_destroy(&deepest);
  size_t copied_count = answers_copy_values(stream, copy);
  size_t wrong_count = (status != NDJSON_OK || copied_count != 1) ? 1 : 0;
  wrong_count += unit_test_streams("the deepest value comes back", copy, stream);
  wrong_count += (file_close(stream, NULL) != FILE_OK) ? 1 : 0;
  wrong_count += (file_close(copy, NULL) != FILE_OK) ? 1 : 0;
  return unit_test_report(SUBJECT, "a value with the most levels is written, and read again", wrong_count == 0);
}

/**
 * Write a value to a disk that has less room than it needs, and then the next value.
 *
 * @param const struct json *value
 *   The value.
 * @param size_t room
 *   How many bytes the disk takes.
 *
 * @return size_t
 *   How many things were wrong.
 */
static size_t write_to_full_disk(const struct json *value, size_t room) {
  static const struct ndjson_error earlier = {.status = NDJSON_WRITE_FAILED, .reason = "an earlier read or write on the stream has failed"};
  struct ndjson_error full = {.status = NDJSON_WRITE_FAILED, .system_error = ENOSPC};
  const char *system_reason = strerror(ENOSPC);
  (void)snprintf(full.reason, sizeof(full.reason), "the file can't be written: %s", system_reason); // It fits.
  char buffer[DISK_BUFFER_SIZE];
  FILE *stream = unit_test_open_nearly_full_disk(buffer, sizeof(buffer), room);
  size_t wrong_count = is_refused(stream, value, &full) ? 0 : 1;

  // The stream has room again now. But a part of the first value may be in the file.
  wrong_count += is_refused(stream, value, &earlier) ? 0 : 1;
  wrong_count += (file_close(stream, NULL) == FILE_OK) ? 1 : 0;
  if (wrong_count != 0) {
    printf("  With room for %zu bytes, %zu things are wrong.\n", room, wrong_count);
  }
  return wrong_count;
}

/**
 * Let the write fail at each byte of a line.
 *
 * @return size_t
 *   The number of failures.
 */
static size_t check_full_disk(void) {
  static const char json[] = "{\"id\":7}";
  size_t line_length = strlen(json) + 1; // The LF is the last byte.
  struct json *value = json_decode(json, NULL);
  size_t wrong_count = (value == NULL) ? 1 : 0;
  for (size_t room = 0; room < line_length; room++) {
    wrong_count += write_to_full_disk(value, room);
  }
  size_t failures = unit_test_report(SUBJECT, "a full disk, at each byte, and no value after it", wrong_count == 0);

  char buffer[DISK_BUFFER_SIZE];
  FILE *stream = unit_test_open_nearly_full_disk(buffer, sizeof(buffer), 0);
  enum ndjson_status status = ndjson_write_record(stream, value, NULL);
  failures += unit_test_report(SUBJECT, "a full disk, and no error to fill", status == NDJSON_WRITE_FAILED);
  fclose(stream);
  stream = unit_test_open_nearly_full_disk(buffer, sizeof(buffer), line_length);
  status = ndjson_write_record(stream, value, NULL);
  enum file_status close_status = file_close(stream, NULL);
  json_destroy(&value);
  return failures + unit_test_report(SUBJECT, "with room for the line in the buffer, only the close can tell", status == NDJSON_OK && close_status != FILE_OK);
}

/**
 * Check that a stream on which a read has failed is refused.
 *
 * @return size_t
 *   The number of failures.
 */
static size_t check_failed_read(void) {
  static const struct ndjson_error earlier = {.status = NDJSON_WRITE_FAILED, .reason = "an earlier read or write on the stream has failed"};
  FILE *stream = fopen(FILE_NAME, "w+b");
  if (stream == NULL) {
    return unit_test_report("fopen()", "the file whose read fails", false);
  }

  // With "a", it can only be written, so the read fails.
  FILE *written_stream = freopen(FILE_NAME, "ab", stream);
  struct json *value = json_null();
  size_t wrong_count = (written_stream == NULL || fgetc(written_stream) != EOF) ? 1 : 0;
  wrong_count += is_refused(written_stream, value, &earlier) ? 0 : 1;
  wrong_count += (file_close(written_stream, NULL) == FILE_OK) ? 1 : 0;
  wrong_count += unit_test_has_file_bytes(FILE_NAME, "", 0) ? 0 : 1;
  wrong_count += (remove(FILE_NAME) != 0) ? 1 : 0;
  json_destroy(&value);
  return unit_test_report(SUBJECT, "a stream on which a read has failed takes no value", wrong_count == 0);
}

/**
 * Add the value 34 to the file as the header says.
 *
 * @param const struct added_case *test
 *   The file, and what it is afterwards.
 *
 * @return size_t
 *   How many things were wrong.
 */
static size_t add_value(const struct added_case *test) {
  size_t earlier_length = strlen(test->earlier_text);
  size_t expected_length = strlen(test->expected);
  struct json *value = json_number(34);
  size_t wrong_count = unit_test_write_bytes(FILE_NAME, test->earlier_text, earlier_length);
  FILE *stream = NULL;
  wrong_count += (file_extend(FILE_NAME, &stream, NULL) != FILE_OK) ? 1 : 0;
  wrong_count += (ndjson_write_record(stream, value, NULL) != NDJSON_OK) ? 1 : 0;
  wrong_count += (file_close(stream, NULL) != FILE_OK) ? 1 : 0;
  json_destroy(&value);
  wrong_count += unit_test_has_file_bytes(FILE_NAME, test->expected, expected_length) ? 0 : 1;
  return wrong_count;
}

/**
 * Add a value to a file, and read all of them.
 *
 * @param const struct added_case *test
 *   The file, and what it is afterwards.
 *
 * @return size_t
 *   The number of failures.
 */
static size_t check_added_value(const struct added_case *test) {
  size_t wrong_count = add_value(test);
  FILE *stream = NULL;
  wrong_count += (file_open(FILE_NAME, &stream, NULL) != FILE_OK) ? 1 : 0;
  struct answers actual;
  answers_read(stream, NDJSON_NO_LIMIT, NDJSON_LAST_LINE_BREAK_NEEDED, &actual);
  wrong_count += answers_compare(&actual, &test->answers);
  wrong_count += (file_close(stream, NULL) != FILE_OK) ? 1 : 0;
  wrong_count += (remove(FILE_NAME) != 0) ? 1 : 0;
  return unit_test_report(SUBJECT, test->name, wrong_count == 0);
}

/** {@inheritdoc} */
size_t run_write_record_unit_tests(void) {
  size_t failures = 0;
  for (size_t i = 0; i < sizeof(value_cases) / sizeof(value_cases[0]); i++) {
    failures += check_line(&value_cases[i]);
  }
  failures += unit_test_in_language("es_ES.utf8", "0,5", check_number_in_language, NULL);
  failures += check_values_in_a_row();
  failures += check_refusals();
  failures += check_wide_stream();
  failures += check_deepest_value();
  failures += check_full_disk();
  failures += check_failed_read();
  for (size_t i = 0; i < sizeof(added_cases) / sizeof(added_cases[0]); i++) {
    failures += check_added_value(&added_cases[i]);
  }
  return failures;
}
