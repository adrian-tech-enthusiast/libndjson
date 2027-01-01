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
 * @file answers.c
 * @brief What ndjson_read_all() gives for a file.
 */

#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <allocator.h>
#include <json.h>
#include "answers.h"

/**
 * The most values that are read, so that a file that never ends doesn't hold the tests. No text
 * has so many.
 */
#define MOST_VALUES 200

/**
 * The reading of one file by the tests.
 */
struct visits {

  /**
   * Receives the values.
   *
   * @var struct answers *answers.
   */
  struct answers *answers;

  /**
   * How many values came.
   *
   * @var size_t count.
   */
  size_t count;
};

/**
 * The copying of one file.
 */
struct copying {

  /**
   * Where the values go.
   *
   * @var FILE *copy.
   */
  FILE *copy;

  /**
   * How many are there.
   *
   * @var size_t count.
   */
  size_t count;
};

/** {@inheritdoc} */
void answers_add_value(struct answers *answers, size_t line, const struct json *value) {
  size_t length = strlen(answers->values);
  const char *separator = (length > 0) ? " " : "";
  char *text = json_encode(value, NULL);
  const char *shown_text = (text == NULL) ? "a value that can't be written" : text;
  (void)snprintf(answers->values + length, sizeof(answers->values) - length, "%s%zu:%s", separator, line, shown_text); // A test with too little room fails.
  allocator_free(text);
}

/**
 * Tell whether an error is as the function for the values must get it: with the line, and with
 * nothing else.
 *
 * @param const struct ndjson_error *error
 *   The error.
 * @param size_t line
 *   The line of the value.
 *
 * @return bool
 *   True when it is.
 */
static bool is_error_ready(const struct ndjson_error *error, size_t line) {
  if (error == NULL || error->status != NDJSON_OK || error->line != line) {
    return false;
  }
  return error->column == 0 && error->system_error == 0 && error->reason[0] == '\0';
}

/**
 * Keep a value, for ndjson_read_all().
 *
 * @param const struct json *value
 *   The value.
 * @param size_t line
 *   Its line.
 * @param struct ndjson_error *error
 *   The error of the call.
 * @param void *context
 *   The struct visits.
 *
 * @return enum ndjson_status
 *   NDJSON_OK, up to the most values.
 */
static enum ndjson_status keep_value(const struct json *value, size_t line, struct ndjson_error *error, void *context) {
  struct visits *visits = context;

  // With line 0, the value is like no right answer.
  size_t shown_line = is_error_ready(error, line) ? line : 0;
  answers_add_value(visits->answers, shown_line, value);
  visits->answers->last_line = line;
  visits->count++;
  return (visits->count < MOST_VALUES) ? NDJSON_OK : ndjson_refuse_record(error, "there are more values than any test has");
}

/** {@inheritdoc} */
void answers_read(FILE *stream, size_t max_line_size, enum ndjson_last_line_break last_line_break, struct answers *answers) {
  *answers = (struct answers){.values = ""};
  struct visits visits = {.answers = answers, .count = 0};
  struct ndjson_error error = {.status = NDJSON_OK, .line = 77, .column = 77, .system_error = 77, .reason = "what was there before"};
  answers->status = ndjson_read_all(stream, max_line_size, last_line_break, keep_value, &visits, &error);
  answers->system_error = error.system_error;
  if (error.line != 0) {
    answers->last_line = error.line;
  }
  ndjson_error_text(&error, answers->text);
  if (error.status != answers->status) {
    (void)snprintf(answers->text, sizeof(answers->text), "the error has the status %d", (int)error.status); // It fits.
  }
}

/**
 * Tell whether two files gave the same.
 *
 * @param const struct answers *first
 *   The answers for one.
 * @param const struct answers *second
 *   The answers for the other.
 *
 * @return bool
 *   True when they did.
 */
static bool are_same(const struct answers *first, const struct answers *second) {
  if (first->status != second->status || first->last_line != second->last_line || first->system_error != second->system_error) {
    return false;
  }
  return strcmp(first->values, second->values) == 0 && strcmp(first->text, second->text) == 0;
}

/**
 * Print the answers for a file on one line.
 *
 * @param const char *title
 *   Whose answers they are.
 * @param const struct answers *answers
 *   The answers.
 */
static void print_answers(const char *title, const struct answers *answers) {
  printf("  %s: values \"%s\", status %d, line %zu, number %d, text \"%s\".\n", title, answers->values, (int)answers->status, answers->last_line, answers->system_error, answers->text);
}

/** {@inheritdoc} */
size_t answers_compare(const struct answers *actual, const struct answers *expected) {
  if (are_same(actual, expected)) {
    return 0;
  }
  print_answers("The library", actual);
  print_answers("Expected", expected);
  return 1;
}

/**
 * Write a value to the other file, for ndjson_read_all().
 *
 * @param const struct json *value
 *   The value.
 * @param size_t line
 *   Its line. It has to be the number of the value, from 1.
 * @param struct ndjson_error *error
 *   Receives the reason when the value can't be written.
 * @param void *context
 *   The struct copying.
 *
 * @return enum ndjson_status
 *   NDJSON_OK when the value is copied.
 */
static enum ndjson_status copy_value(const struct json *value, size_t line, struct ndjson_error *error, void *context) {
  struct copying *copying = context;
  if (line != copying->count + 1) {
    return ndjson_refuse_record(error, "the line isn't the number of the value");
  }
  enum ndjson_status status = ndjson_write_record(copying->copy, value, error);
  copying->count += (status == NDJSON_OK) ? 1 : 0;
  return status;
}

/** {@inheritdoc} */
size_t answers_copy_values(FILE *source, FILE *copy) {
  if (source == NULL || fseek(source, 0, SEEK_SET) != 0) {
    return 0;
  }
  struct copying copying = {.copy = copy, .count = 0};
  enum ndjson_status status = ndjson_read_all(source, NDJSON_NO_LIMIT, NDJSON_LAST_LINE_BREAK_NEEDED, copy_value, &copying, NULL);
  return (status == NDJSON_OK) ? copying.count : 0;
}
