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
 * @brief What a reader answers from its first value to its last answer.
 */

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <allocator.h>
#include "answers.h"

/**
 * The most values that are read, so that a reader that never ends doesn't hold the tests. No
 * text has so many.
 */
#define MOST_VALUES 200

/** {@inheritdoc} */
void answers_add_value(struct answers *answers, size_t line, const struct json *value) {
  size_t length = strlen(answers->values);
  const char *separator = (length > 0) ? " " : "";
  char *text = json_encode(value);
  const char *shown_text = (text == NULL) ? "a value that can't be written" : text;
  (void)snprintf(answers->values + length, sizeof(answers->values) - length, "%s%zu:%s", separator, line, shown_text); // A test with too little room fails.
  allocator_free(text);
}

/**
 * Copy what a reader says about its last answer: the line and the reason.
 *
 * @param const struct ndjson_reader *reader
 *   The reader.
 * @param struct answers *answers
 *   Receives both.
 */
static void copy_last_words(const struct ndjson_reader *reader, struct answers *answers) {
  answers->last_line = ndjson_reader_line(reader);
  const char *reason = ndjson_reader_error(reader);
  (void)snprintf(answers->reason, sizeof(answers->reason), "%s", reason); // Every reason of the library fits.
}

/** {@inheritdoc} */
void answers_read(struct ndjson_reader *reader, struct answers *answers) {
  *answers = (struct answers){.values = ""};
  struct json *value = NULL;
  answers->last_status = ndjson_read_record(reader, &value);
  for (size_t i = 0; i < MOST_VALUES && answers->last_status == NDJSON_RECORD; i++) {
    size_t line = ndjson_reader_line(reader);
    answers_add_value(answers, line, value);
    json_destroy(value);
    value = NULL;
    answers->last_status = ndjson_read_record(reader, &value);
  }
  if (value != NULL) {
    // The last answer has no value. With line 0, it is like no right answer.
    answers_add_value(answers, 0, value);
    json_destroy(value);
  }
  copy_last_words(reader, answers);
}

/**
 * Tell whether two readers gave the same answers.
 *
 * @param const struct answers *first
 *   The answers of one.
 * @param const struct answers *second
 *   The answers of the other.
 *
 * @return int
 *   1 when they did; otherwise 0.
 */
static int are_same(const struct answers *first, const struct answers *second) {
  if (first->last_status != second->last_status || first->last_line != second->last_line) {
    return 0;
  }
  return strcmp(first->values, second->values) == 0 && strcmp(first->reason, second->reason) == 0;
}

/**
 * Print the answers of a reader on one line.
 *
 * @param const char *title
 *   Whose answers they are.
 * @param const struct answers *answers
 *   The answers.
 */
static void print_answers(const char *title, const struct answers *answers) {
  printf("  %s: values \"%s\", last answer %d on line %zu, reason \"%s\".\n", title, answers->values, (int)answers->last_status, answers->last_line, answers->reason);
}

/** {@inheritdoc} */
int answers_compare(const struct answers *actual, const struct answers *expected) {
  if (are_same(actual, expected)) {
    return 0;
  }
  print_answers("The reader", actual);
  print_answers("Expected", expected);
  return 1;
}

/** {@inheritdoc} */
int answers_ask_again(struct ndjson_reader *reader, const struct answers *answers) {
  // A value stands in the place first, so that leaving it there is seen.
  struct json *earlier_value = json_null();
  struct json *value = earlier_value;
  struct answers later = *answers;
  later.last_status = ndjson_read_record(reader, &value);
  int is_cleared = (value == NULL);
  json_destroy(earlier_value);
  copy_last_words(reader, &later);
  int wrong_count = answers_compare(&later, answers);
  later.last_status = ndjson_read_record(reader, NULL);
  copy_last_words(reader, &later);
  wrong_count += answers_compare(&later, answers);
  return (is_cleared != 0 && wrong_count == 0) ? 0 : 1;
}

/**
 * Copy the next value of a reader.
 *
 * @param struct ndjson_reader *reader
 *   The reader.
 * @param size_t number
 *   The number of the value, from 1. It has to stand on the line with this number.
 * @param FILE *copy
 *   Where the value goes.
 *
 * @return int
 *   1 when it is copied; otherwise 0.
 */
static int copy_next_value(struct ndjson_reader *reader, size_t number, FILE *copy) {
  struct json *value = NULL;
  enum ndjson_status status = ndjson_read_record(reader, &value);
  size_t line = ndjson_reader_line(reader);
  int is_copied = status == NDJSON_RECORD && line == number && ndjson_write_record(copy, value) == 0;
  json_destroy(value);
  return is_copied;
}

/** {@inheritdoc} */
size_t answers_copy_values(FILE *source, FILE *copy) {
  if (source == NULL || fseek(source, 0, SEEK_SET) != 0) {
    return 0;
  }
  struct ndjson_reader *reader = ndjson_reader_create(source, SIZE_MAX);
  size_t count = 0;
  while (copy_next_value(reader, count + 1, copy)) {
    count++;
  }
  ndjson_reader_destroy(reader);
  return count;
}
