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
 * @file error_unit_tests.c
 * @brief The tests of the errors and their sentences.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <test.h>
#include "../include/ndjson.h"
#include "error_unit_tests.h"

/**
 * A status and its sentence.
 */
struct status_case {

  /**
   * The name of the check.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * The status.
   *
   * @var enum ndjson_status status.
   */
  enum ndjson_status status;

  /**
   * The sentence that it should have.
   *
   * @var const char *expected.
   */
  const char *expected;
};

/**
 * Every status, and numbers that are none.
 */
static const struct status_case status_cases[] = {
  {"the sentence of NDJSON_OK", NDJSON_OK, "It worked."},
  {"the sentence of NDJSON_BAD_ARGUMENT", NDJSON_BAD_ARGUMENT, "The call is wrong: something that it needs is missing or makes no sense."},
  {"the sentence of NDJSON_NO_MEMORY", NDJSON_NO_MEMORY, "There is not enough memory."},
  {"the sentence of NDJSON_NOT_FINITE", NDJSON_NOT_FINITE, "A number of the value is NaN or infinite, and JSON has neither."},
  {"the sentence of NDJSON_TOO_LARGE", NDJSON_TOO_LARGE, "A line or a value is above a limit."},
  {"the sentence of NDJSON_WRONG_FORM", NDJSON_WRONG_FORM, "A line isn't one JSON value."},
  {"the sentence of NDJSON_READ_FAILED", NDJSON_READ_FAILED, "The system could not read the file."},
  {"the sentence of NDJSON_WRITE_FAILED", NDJSON_WRITE_FAILED, "The system could not write the file."},
  {"the sentence of NDJSON_CALLBACK_FAILED", NDJSON_CALLBACK_FAILED, "The function of the caller refused a value."},
  {"the sentence of NDJSON_IN_USE", NDJSON_IN_USE, "Another program or thread is adding to the file right now."},
  {"the sentence of NDJSON_OPEN_LINE", NDJSON_OPEN_LINE, "The last line has no line break, so it may have been cut off."},
  {"the sentence of NDJSON_NAME_NOT_SYNCED", NDJSON_NAME_NOT_SYNCED, "The line is in the file, and the name of the file may not be on the disk."},
  {"the sentence of -1", (enum ndjson_status)-1, "This number is no status of libndjson."},
  {"the sentence of the number behind the last status", (enum ndjson_status)(NDJSON_NAME_NOT_SYNCED + 1), "This number is no status of libndjson."},
};

/**
 * Check the sentence of each status.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_status_texts(void) {
  size_t failure_count = 0;
  for (size_t i = 0; i < sizeof(status_cases) / sizeof(status_cases[0]); i++) {
    const char *text = ndjson_status_text(status_cases[i].status);
    failure_count += unit_test_text(status_cases[i].name, text, status_cases[i].expected);
  }
  return failure_count;
}

/**
 * Check the sentence of errors with a place and without one.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_error_texts(void) {
  char text[NDJSON_ERROR_TEXT_SIZE] = "nothing was written";
  ndjson_error_text(NULL, text);
  size_t failure_count = unit_test_text("the text without an error", text, "");
  struct ndjson_error error = {.status = NDJSON_BAD_ARGUMENT, .reason = "the stream is NULL"};
  ndjson_error_text(&error, text);
  failure_count += unit_test_text("the text of an error without a place", text, "the stream is NULL");
  error = (struct ndjson_error){.status = NDJSON_WRONG_FORM, .line = 3, .reason = "it is empty"};
  ndjson_error_text(&error, text);
  failure_count += unit_test_text("the text of an error with a line", text, "line 3: it is empty");
  error.column = 14;
  ndjson_error_text(&error, text);
  failure_count += unit_test_text("the text of an error with a line and a column", text, "line 3, column 14: it is empty");

  // The longest reason, and the largest numbers.
  error.line = SIZE_MAX;
  error.column = SIZE_MAX;
  memset(error.reason, 'x', sizeof(error.reason) - 1);
  error.reason[sizeof(error.reason) - 1] = '\0';
  char expected[NDJSON_ERROR_TEXT_SIZE + 1];
  int length = snprintf(expected, sizeof(expected), "line %zu, column %zu: %s", error.line, error.column, error.reason);
  ndjson_error_text(&error, text);
  bool is_whole = length < NDJSON_ERROR_TEXT_SIZE && strcmp(text, expected) == 0;
  return failure_count + unit_test_report("ndjson_error_text()", "the longest reason fits with the largest place", is_whole);
}

/**
 * Check the helper that refuses a value.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_refuse_record(void) {
  struct ndjson_error error = {.status = NDJSON_OK, .line = 4, .reason = "the old reason"};
  enum ndjson_status status = ndjson_refuse_record(&error, NULL);
  size_t failure_count = unit_test_report("ndjson_refuse_record()", "without a reason, it refuses too", status == NDJSON_CALLBACK_FAILED);
  failure_count += unit_test_text("the reason after ndjson_refuse_record() without one", error.reason, "the old reason");
  status = ndjson_refuse_record(NULL, "the id is missing");
  failure_count += unit_test_report("ndjson_refuse_record()", "without an error, it refuses too", status == NDJSON_CALLBACK_FAILED);
  status = ndjson_refuse_record(&error, "the id is missing");
  failure_count += unit_test_report("ndjson_refuse_record()", "a reason", status == NDJSON_CALLBACK_FAILED);
  failure_count += unit_test_text("the reason after ndjson_refuse_record()", error.reason, "the id is missing");

  // A reason with a letter of two bytes that is one byte too long.
  char reason[NDJSON_REASON_SIZE + 1];
  memset(reason, 'x', NDJSON_REASON_SIZE - 2);
  memcpy(reason + NDJSON_REASON_SIZE - 2, "\xC3\xA9", 3);
  status = ndjson_refuse_record(&error, reason);
  reason[NDJSON_REASON_SIZE - 2] = '\0';
  bool is_cut_right = status == NDJSON_CALLBACK_FAILED && strcmp(error.reason, reason) == 0;
  return failure_count + unit_test_report("ndjson_refuse_record()", "a reason that is too long is cut behind a whole letter", is_cut_right);
}

/** {@inheritdoc} */
size_t run_error_unit_tests(void) {
  size_t failure_count = check_status_texts();
  failure_count += check_error_texts();
  failure_count += check_refuse_record();
  return failure_count;
}
