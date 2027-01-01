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
 * @file unreadable_unit_tests.c
 * @brief The tests of files that can't be read.
 */

/**
 * For close(): plain C has no pipes.
 */
#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <file_stream.h>
#include <test.h>
#include <test_files.h>
#include <test_surroundings.h>
#include "../include/ndjson.h"
#include "answers.h"
#include "unreadable_unit_tests.h"

/**
 * The function that these tests check.
 */
#define SUBJECT "ndjson_read_all()"

/**
 * The file that can only be read.
 */
#define FILE_NAME "read_only.ndjson"

/**
 * What a file gives that can't be read to its end.
 */
struct lost_file {

  /**
   * What the file shows.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * The values before the refusal, as answers_add_value() writes them.
   *
   * @var const char *values.
   */
  const char *values;

  /**
   * The line that can't be read.
   *
   * @var size_t line.
   */
  size_t line;

  /**
   * The number of the system's reason.
   *
   * @var int error_number.
   */
  int error_number;
};

/**
 * Check what a file gives that can't be read to its end.
 *
 * @param FILE *stream
 *   The file.
 * @param const struct lost_file *test
 *   What it has to give.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_refusal(FILE *stream, const struct lost_file *test) {
  struct answers expected = {.status = NDJSON_READ_FAILED, .last_line = test->line, .system_error = test->error_number};
  (void)snprintf(expected.values, sizeof(expected.values), "%s", test->values); // The room is enough for each test.
  const char *system_reason = strerror(test->error_number);
  (void)snprintf(expected.text, sizeof(expected.text), "line %zu: the file can't be read: %s", test->line, system_reason); // It fits.
  struct answers actual;
  answers_read(stream, NDJSON_NO_LIMIT, NDJSON_LAST_LINE_BREAK_NOT_NEEDED, &actual);
  size_t wrong_count = answers_compare(&actual, &expected);
  return unit_test_report(SUBJECT, test->name, wrong_count == 0);
}

/**
 * Lose the file after its first value, for ndjson_read_all().
 *
 * @param const struct json *value
 *   Not used.
 * @param size_t line
 *   The line of the value.
 * @param struct ndjson_error *error
 *   Receives the reason when the file can't be opened again.
 * @param void *context
 *   The file, a FILE *. From here on it can only be written, so each read fails.
 *
 * @return enum ndjson_status
 *   NDJSON_OK for line 1, when the file is lost; otherwise NDJSON_CALLBACK_FAILED.
 */
static enum ndjson_status lose_file(const struct json *value, size_t line, struct ndjson_error *error, void *context) {
  (void)value;
  FILE *stream = context;
  const FILE *lost_stream = freopen(NULL, "a", stream);
  bool is_lost = line == 1 && lost_stream == stream;
  return is_lost ? NDJSON_OK : ndjson_refuse_record(error, "the file isn't lost");
}

/**
 * Lose a file between two lines.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_lost_file(void) {
  FILE *stream = unit_test_open_text("10\n2\n");
  if (stream == NULL) {
    return unit_test_report("unit_test_open_text()", "a temporary file can't be made", false);
  }
  struct ndjson_error error;
  enum ndjson_status status = ndjson_read_all(stream, NDJSON_NO_LIMIT, NDJSON_LAST_LINE_BREAK_NEEDED, lose_file, stream, &error);
  bool is_right = status == NDJSON_READ_FAILED && error.line == 2 && error.system_error == EBADF;
  size_t failure_count = unit_test_report(SUBJECT, "the file can't be read between two lines", is_right);
  char expected[NDJSON_REASON_SIZE];
  const char *system_reason = strerror(EBADF);
  (void)snprintf(expected, sizeof(expected), "the file can't be read: %s", system_reason); // It fits.
  failure_count += unit_test_text("the reason for a file that is lost between two lines", error.reason, expected);
  enum file_status close_status = file_close(stream, NULL);
  return failure_count + unit_test_report("file_close()", "tells that a read has failed", close_status != FILE_OK);
}

/**
 * Lose a pipe inside a line.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_lost_pipe(void) {
  static const struct lost_file lost_pipe = {.name = "the file can't be read inside a line", .values = "1:1", .line = 2, .error_number = EAGAIN};
  int writing_end = -1;
  FILE *stream = unit_test_open_unfinished_pipe("1\n2", &writing_end);
  if (stream == NULL) {
    return unit_test_report("unit_test_open_unfinished_pipe()", "a pipe can't be made", false);
  }
  size_t failure_count = check_refusal(stream, &lost_pipe);
  enum file_status close_status = file_close(stream, NULL);
  close(writing_end);
  return failure_count + unit_test_report("file_close()", "tells that a read from a pipe has failed", close_status == FILE_READ_FAILED);
}

/**
 * Read a folder.
 *
 * @param const char *name
 *   What this shows, for the line of the check.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_folder(const char *name) {
  const struct lost_file folder = {.name = name, .values = "", .line = 1, .error_number = EISDIR};
  FILE *stream = fopen(".", "rb");
  size_t failure_count = check_refusal(stream, &folder);
  enum file_status close_status = file_close(stream, NULL);
  return failure_count + unit_test_report(name, "the close tells that the read has failed", close_status != FILE_OK);
}

/**
 * Read a folder in Spanish: the system gives its reason in the language of the program. On a
 * machine without the messages of that language, the reason is the English one here too.
 *
 * @param void *context
 *   Not used.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_folder_in_language(void *context) {
  (void)context;
  return check_folder("a folder in Spanish");
}

/**
 * Read a file after a write on it has failed.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_failed_write(void) {
  static const struct lost_file written_file = {.name = "a stream on which a write has failed", .values = "", .line = 1, .error_number = EIO};
  size_t failure_count = unit_test_write_text(FILE_NAME, "1\n");

  // It can only be read, so the write fails.
  FILE *stream = fopen(FILE_NAME, "rb");
  bool is_ready = stream != NULL && fputc('x', stream) == EOF;
  failure_count += unit_test_report("fputc()", "a write fails on a file that can only be read", is_ready);
  failure_count += check_refusal(stream, &written_file);
  enum file_status close_status = file_close(stream, NULL);
  failure_count += unit_test_report("file_close()", "tells that a write has failed", close_status != FILE_OK);
  int remove_status = remove(FILE_NAME);
  return failure_count + unit_test_report("remove()", "the file is still there", remove_status == 0);
}

/** {@inheritdoc} */
size_t run_unreadable_unit_tests(void) {
  size_t failure_count = check_lost_file();
  failure_count += check_lost_pipe();
  failure_count += check_folder("a folder");
  failure_count += unit_test_in_language("es_ES.utf8", "0,5", check_folder_in_language, NULL);
  failure_count += check_failed_write();
  return failure_count;
}
