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

#include <stdbool.h>
#include <stdio.h>
#include <file_stream.h>
#include <test_damaged_texts.h>
#include <test_files.h>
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
 * @param enum ndjson_last_line_break last_line_break
 *   Whether the last line needs a line break too.
 * @param const struct answers *expected
 *   The right answers.
 *
 * @return size_t
 *   How many things were wrong.
 */
static size_t check_file(FILE *stream, enum ndjson_last_line_break last_line_break, const struct answers *expected) {
  if (stream == NULL || fseek(stream, 0, SEEK_SET) != 0) {
    return 1;
  }
  struct answers actual;
  answers_read(stream, NDJSON_NO_LIMIT, last_line_break, &actual);
  return answers_compare(&actual, expected);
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
 * @return size_t
 *   How many things were wrong.
 */
static size_t check_copied_values(FILE *stream, const struct answers *expected) {
  FILE *copy = unit_test_open_text("");
  size_t value_count = answers_copy_values(stream, copy);
  size_t wrong_count = (value_count != expected->last_line) ? 1 : 0;
  wrong_count += check_file(copy, NDJSON_LAST_LINE_BREAK_NEEDED, expected);
  wrong_count += (file_close(copy, NULL) != FILE_OK) ? 1 : 0;
  return wrong_count;
}

/**
 * Check one damaged copy, with a last line that needs its line break, or that doesn't.
 *
 * @param const struct ndjson_text *text
 *   The copy.
 *
 * @return size_t
 *   How many things were wrong.
 */
static size_t check_damaged_text(const struct ndjson_text *text) {
  struct answers expected;
  rules_apply(text, &expected);
  FILE *stream = unit_test_open_bytes(text->bytes, text->length);
  size_t wrong_count = check_file(stream, text->last_line_break, &expected);
  if (expected.status == NDJSON_OK && text->last_line_break == NDJSON_LAST_LINE_BREAK_NEEDED) {
    wrong_count += check_copied_values(stream, &expected);
  }
  wrong_count += (file_close(stream, NULL) != FILE_OK) ? 1 : 0;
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
 * @return bool
 *   True when it gives what the rules say.
 */
static bool is_damaged_copy_read(const char *bytes, size_t length, void *context) {
  (void)context;
  struct ndjson_text text = {.bytes = bytes, .length = length, .max_line_size = NDJSON_NO_LIMIT, .last_line_break = NDJSON_LAST_LINE_BREAK_NOT_NEEDED};
  size_t wrong_count = check_damaged_text(&text);
  text.last_line_break = NDJSON_LAST_LINE_BREAK_NEEDED;
  wrong_count += check_damaged_text(&text);
  return wrong_count == 0;
}

/** {@inheritdoc} */
size_t run_damage_unit_tests(void) {
  return unit_test_damaged_texts("the reader, every damaged copy of one text", whole_text, sizeof(whole_text) - 1, is_damaged_copy_read, NULL);
}
