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
 * @file damage_unit_tests.c
 * @brief The tests with the damaged copies of a text.
 */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <filehelper.h>
#include <test.h>
#include "../include/ndjson.h"
#include "answers.h"
#include "damage_unit_tests.h"
#include "rules.h"

/**
 * The text: three short records, the second with an escaped line feed. An LF stands after the
 * first and the third, and a CRLF after the second.
 */
static const char whole_text[] = "{\"id\": 1, \"name\": \"Ada Lovelace\"}\n{\"id\": 2, \"note\": \"one\\ntwo\"}\r\n[3, 2.5, null, true]\n";

/**
 * Read a file from its start, and compare what it gives.
 *
 * @param FILE *stream
 *   The file.
 * @param const struct answers *expected
 *   The right answers.
 *
 * @return int
 *   How many things were wrong.
 */
static int check_file(FILE *stream, const struct answers *expected) {
  if (stream == NULL || fseek(stream, 0, SEEK_SET) != 0) {
    return 1;
  }
  struct ndjson_reader *reader = ndjson_reader_create(stream, SIZE_MAX);
  struct answers actual;
  answers_read(reader, &actual);
  int wrong_count = answers_compare(&actual, expected);
  wrong_count += answers_ask_again(reader, &actual);
  ndjson_reader_destroy(reader);
  return wrong_count;
}

/**
 * Write the values of a file to another one. Read from there, they give the same answers: each
 * line has one value, so the lines have the same numbers.
 *
 * @param FILE *stream
 *   The file, which can be read to its end.
 * @param const struct answers *expected
 *   Its answers.
 *
 * @return int
 *   How many things were wrong.
 */
static int check_copied_values(FILE *stream, const struct answers *expected) {
  FILE *copy = unit_test_open_text("", 0);
  size_t value_count = answers_copy_values(stream, copy);
  int wrong_count = (value_count != expected->last_line);
  wrong_count += check_file(copy, expected);
  wrong_count += (file_close(copy) != 0);
  return wrong_count;
}

/**
 * Check one damaged copy, for unit_test_damaged_texts().
 *
 * @param const char *bytes
 *   The copy.
 * @param size_t length
 *   How many bytes it has.
 * @param void *context
 *   Not used.
 *
 * @return int
 *   0 when it gives what the rules say; otherwise another number.
 */
static int check_damaged_copy(const char *bytes, size_t length, void *context) {
  (void)context;
  const struct ndjson_text text = {.bytes = bytes, .length = length, .max_line_size = SIZE_MAX};
  struct answers expected;
  rules_apply(&text, &expected);
  FILE *stream = unit_test_open_text(bytes, length);
  int wrong_count = check_file(stream, &expected);
  if (expected.last_status == NDJSON_END) {
    wrong_count += check_copied_values(stream, &expected);
  }
  wrong_count += (file_close(stream) != 0);
  return wrong_count;
}

/** {@inheritdoc} */
int run_damage_unit_tests(void) {
  int failure_count = unit_test_damaged_texts("the reader, every damaged copy of one text", whole_text, sizeof(whole_text) - 1, check_damaged_copy, NULL);
  return (failure_count == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
