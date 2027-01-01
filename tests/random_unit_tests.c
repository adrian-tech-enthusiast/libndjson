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
 * @file random_unit_tests.c
 * @brief The tests with random values and random texts.
 */

/**
 * For fmemopen(): 100,000 files on a disk would take minutes.
 */
#define _POSIX_C_SOURCE 200809L

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <file_stream.h>
#include <json.h>
#include <prng.h>
#include <test.h>
#include <test_files.h>
#include "../include/ndjson.h"
#include "answers.h"
#include "random_unit_tests.h"
#include "random_values.h"
#include "rules.h"

/**
 * Where the random numbers start: a fixed number, so that every run is the same.
 */
#define SEED 20261222

/**
 * The number of random values.
 */
#define VALUE_COUNT 5000

/**
 * The number of random texts.
 */
#define TEXT_COUNT 100000

/**
 * The most bytes in a random text.
 */
#define MOST_BYTES 12

/**
 * The largest limit for the lines of a random text. Half of the texts have none.
 */
#define LARGEST_LIMIT 6

/**
 * The fewest random texts that must be read to their end, and that must be refused: less would
 * mean that they test only one side. As many must have an open last line.
 */
#define FEWEST_TEXTS 5000

/**
 * The bytes of the random texts. The ones that make values are there several times, so that
 * enough of the texts are read to their end.
 */
static const char text_bytes[] = {'1', '1', '1', '2', '2', '2', '[', '[', ']', ']', ',', '"', ' ', '\n', '\n', '\n', '\n', '\r', '\0', '{', '}', ':'};

/**
 * Write a random value in two ways: its text and an LF, and with the library.
 *
 * @param struct prng *prng
 *   The generator.
 * @param FILE *expected
 *   Where the text goes.
 * @param FILE *written
 *   Where the library writes.
 *
 * @return size_t
 *   0 on success; 1 when the value can't be made or written.
 */
static size_t write_random_value(struct prng *prng, FILE *expected, FILE *written) {
  struct random_value random_value;
  random_value_make(prng, &random_value);
  struct json *value = json_decode(random_value.text, NULL);
  enum ndjson_status status = ndjson_write_record(written, value, NULL);
  json_destroy(&value);
  int print_status = fprintf(expected, "%s\n", random_value.text);
  return (random_value.is_too_long || status != NDJSON_OK || print_status < 0) ? 1 : 0;
}

/**
 * Write random values, read them back and write them again.
 *
 * @param FILE *expected
 *   Receives the text of each value and an LF. So do the other two, from the library.
 * @param FILE *written
 *   Receives the values.
 * @param FILE *copied
 *   Receives the values that come back.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_values(FILE *expected, FILE *written, FILE *copied) {
  struct prng prng = prng_start(SEED);
  size_t wrong_count = 0;
  for (int i = 0; i < VALUE_COUNT; i++) {
    wrong_count += write_random_value(&prng, expected, written);
  }
  size_t failure_count = unit_test_report("ndjson_write_record()", "random values are written", wrong_count == 0);
  failure_count += unit_test_streams("each line is the text of its value", written, expected);
  size_t copied_count = answers_copy_values(written, copied);
  failure_count += unit_test_report("ndjson_read_all()", "random values come back", copied_count == VALUE_COUNT);
  return failure_count + unit_test_streams("the values that came back", copied, expected);
}

/**
 * Open the files for check_values(), and run it.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_values_in_files(void) {
  FILE *expected = unit_test_open_text("");
  FILE *written = unit_test_open_text("");
  FILE *copied = unit_test_open_text("");
  bool are_open = expected != NULL && written != NULL && copied != NULL;
  size_t failure_count = unit_test_report("unit_test_open_text()", "the files for the random values", are_open);
  if (are_open) {
    failure_count += check_values(expected, written, copied);
  }
  fclose(expected);
  fclose(written);
  fclose(copied);
  return failure_count;
}

/**
 * Make a random text. One in eight starts with a byte-order mark, and half of them have a limit.
 *
 * @param struct prng *prng
 *   The generator.
 * @param char *bytes
 *   Receives the bytes of the text; MOST_BYTES fit.
 *
 * @return struct ndjson_text
 *   The text, with at least one byte.
 */
static struct ndjson_text make_text(struct prng *prng, char *bytes) {
  size_t length = (size_t)prng_next_below(prng, MOST_BYTES) + 1;
  for (size_t i = 0; i < length; i++) {
    uint64_t kind = prng_next_below(prng, sizeof(text_bytes));
    bytes[i] = text_bytes[kind];
  }
  uint64_t start = prng_next_below(prng, 8);
  if (start == 0 && length >= BYTE_ORDER_MARK_LENGTH) {
    memcpy(bytes, BYTE_ORDER_MARK, BYTE_ORDER_MARK_LENGTH);
  }
  size_t limit = (size_t)prng_next_below(prng, 2 * LARGEST_LIMIT) + 1;
  return (struct ndjson_text){.bytes = bytes, .length = length, .max_line_size = (limit > LARGEST_LIMIT) ? NDJSON_NO_LIMIT : limit, .last_line_break = NDJSON_LAST_LINE_BREAK_NOT_NEEDED};
}

/**
 * Read a random text, and compare the answers with the rules.
 *
 * @param const struct ndjson_text *text
 *   The text.
 * @param struct answers *answers
 *   Receives the answers.
 *
 * @return size_t
 *   0 when they are right; otherwise 1.
 */
static size_t check_random_text(const struct ndjson_text *text, struct answers *answers) {
  struct answers expected;
  rules_apply(text, &expected);

  // fmemopen() wants bytes that could be written too.
  char bytes[MOST_BYTES];
  memcpy(bytes, text->bytes, text->length);
  FILE *stream = fmemopen(bytes, text->length, "r");
  answers_read(stream, text->max_line_size, text->last_line_break, answers);
  enum file_status close_status = file_close(stream, NULL);
  size_t wrong_count = answers_compare(answers, &expected);
  return (wrong_count > 0 || close_status != FILE_OK) ? 1 : 0;
}

/**
 * Read random texts, each one without and with the rule that its last line needs a line break.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_texts(void) {
  struct prng prng = prng_start(SEED);
  size_t wrong_count = 0;
  size_t read_count = 0;
  size_t refused_count = 0;
  size_t open_count = 0;
  for (int i = 0; i < TEXT_COUNT; i++) {
    char bytes[MOST_BYTES];
    struct ndjson_text text = make_text(&prng, bytes);
    struct answers answers;
    wrong_count += check_random_text(&text, &answers);
    read_count += (answers.status == NDJSON_OK) ? 1 : 0;
    refused_count += (answers.status != NDJSON_OK) ? 1 : 0;
    text.last_line_break = NDJSON_LAST_LINE_BREAK_NEEDED;
    wrong_count += check_random_text(&text, &answers);
    open_count += (answers.status == NDJSON_OPEN_LINE) ? 1 : 0;
  }
  printf("Of %d random texts, %zu are read and %zu are refused. %zu have an open last line that is refused.\n", TEXT_COUNT, read_count, refused_count, open_count);
  size_t failure_count = unit_test_report("ndjson_read_all()", "random texts, as the rules say", wrong_count == 0);
  bool is_both_sided = read_count >= FEWEST_TEXTS && refused_count >= FEWEST_TEXTS && open_count >= FEWEST_TEXTS;
  return failure_count + unit_test_report("ndjson_read_all()", "enough random texts of each kind", is_both_sided);
}

/** {@inheritdoc} */
size_t run_random_unit_tests(void) {
  size_t failure_count = check_values_in_files();
  failure_count += check_texts();
  return failure_count;
}
