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
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <filehelper.h>
#include <test.h>
#include "../include/ndjson.h"
#include "answers.h"
#include "unreadable_unit_tests.h"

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
 * Check what a reader gives from where it stands, and destroy it.
 *
 * @param struct ndjson_reader *reader
 *   The reader.
 * @param const struct lost_file *test
 *   What it has to give.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_refusal(struct ndjson_reader *reader, const struct lost_file *test) {
  struct answers expected = {.last_status = NDJSON_FAILURE, .last_line = test->line};
  (void)snprintf(expected.values, sizeof(expected.values), "%s", test->values); // The room is enough for each test.
  const char *system_reason = strerror(test->error_number);
  (void)snprintf(expected.reason, sizeof(expected.reason), "line %zu: the file can't be read: %s", test->line, system_reason); // It fits.
  struct answers actual;
  answers_read(reader, &actual);
  int wrong_count = answers_compare(&actual, &expected);
  wrong_count += answers_ask_again(reader, &actual);
  ndjson_reader_destroy(reader);
  return unit_test_report("ndjson_read_record()", wrong_count == 0, test->name);
}

/**
 * Lose a file between two lines.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_lost_file(void) {
  static const struct lost_file lost_file = {.name = "the file can't be read between two lines", .values = "", .line = 2, .error_number = EBADF};
  FILE *stream = unit_test_open_text("10\n2\n", 5);
  if (stream == NULL) {
    return unit_test_report("unit_test_open_text()", 0, "a temporary file can't be made");
  }
  struct ndjson_reader *reader = ndjson_reader_create(stream, SIZE_MAX);
  struct json *value = NULL;
  enum ndjson_status first_status = ndjson_read_record(reader, &value);
  json_destroy(value);
  int failure_count = unit_test_report("ndjson_read_record()", first_status == NDJSON_RECORD, "the line before the file is lost");

  // From here on the file can only be written, so each read fails.
  FILE *lost_stream = freopen(NULL, "a", stream);
  if (lost_stream == NULL) {
    ndjson_reader_destroy(reader);
    return failure_count + unit_test_report("freopen()", 0, "the file can't be opened again");
  }
  failure_count += check_refusal(reader, &lost_file);
  int close_status = file_close(lost_stream);
  return failure_count + unit_test_report("file_close()", close_status == 1, "tells that a read has failed");
}

/**
 * Lose a pipe inside a line.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_lost_pipe(void) {
  static const struct lost_file lost_pipe = {.name = "the file can't be read inside a line", .values = "1:1", .line = 2, .error_number = EAGAIN};
  int writing_end = -1;
  FILE *stream = unit_test_open_unfinished_pipe("1\n2", 3, &writing_end);
  if (stream == NULL) {
    return unit_test_report("unit_test_open_unfinished_pipe()", 0, "a pipe can't be made");
  }
  struct ndjson_reader *reader = ndjson_reader_create(stream, SIZE_MAX);
  int failure_count = check_refusal(reader, &lost_pipe);
  int close_status = file_close(stream);
  close(writing_end);
  return failure_count + unit_test_report("file_close()", close_status == 1, "tells that a read from a pipe has failed");
}

/**
 * Read a folder.
 *
 * @param const char *name
 *   What this shows, for the line of the check.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_folder(const char *name) {
  const struct lost_file folder = {.name = name, .values = "", .line = 1, .error_number = EISDIR};
  FILE *stream = fopen(".", "rb");
  struct ndjson_reader *reader = ndjson_reader_create(stream, SIZE_MAX);
  int failure_count = check_refusal(reader, &folder);
  (void)file_close(stream); // It fails, because the read has failed.
  return failure_count;
}

/**
 * Read a folder in Spanish: the system gives its reason in the language of the program. On a
 * machine without the messages of that language, the reason is the English one here too.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_other_language(void) {
  int failure_count = unit_test_enter_language("es_ES.utf8", "0,5");
  failure_count += check_folder("a folder in Spanish");
  unit_test_leave_language();
  return failure_count;
}

/**
 * Read a file after a write on it has failed.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_failed_write(void) {
  static const struct lost_file written_file = {.name = "a stream on which a write has failed", .values = "", .line = 1, .error_number = EIO};
  int write_status = unit_test_write_file(FILE_NAME, "1\n", 2);

  // It can only be read, so the write fails.
  FILE *stream = fopen(FILE_NAME, "rb");
  int is_ready = write_status == 0 && stream != NULL && fputc('x', stream) == EOF;
  int failure_count = unit_test_report("fputc()", is_ready, "a write fails on a file that can only be read");
  struct ndjson_reader *reader = ndjson_reader_create(stream, SIZE_MAX);
  failure_count += check_refusal(reader, &written_file);
  (void)file_close(stream); // It fails, because the write has failed.
  int remove_status = remove(FILE_NAME);
  return failure_count + unit_test_report("remove()", remove_status == 0, "the file is still there");
}

/** {@inheritdoc} */
int run_unreadable_unit_tests(void) {
  int failure_count = check_lost_file();
  failure_count += check_lost_pipe();
  failure_count += check_folder("a folder");
  failure_count += check_other_language();
  failure_count += check_failed_write();
  return (failure_count == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
