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
 * @file answers.h
 * @brief What a reader answers from its first value to its last answer, in a form that a test
 *   can compare.
 */

#ifndef ANSWERS_H
#define ANSWERS_H

#include <stddef.h>
#include <stdio.h>
#include "../include/ndjson.h"

/**
 * The room for the values of a text: more than any test needs.
 */
#define VALUES_SIZE 512

/**
 * All answers of a reader.
 */
struct answers {

  /**
   * The values, each with its line: 1:{"id":7} 2:[1] is an object on line 1 and an array on
   * line 2.
   *
   * @var char values[VALUES_SIZE].
   */
  char values[VALUES_SIZE];

  /**
   * The last answer.
   *
   * @var enum ndjson_status last_status.
   */
  enum ndjson_status last_status;

  /**
   * The line that the reader names then.
   *
   * @var size_t last_line.
   */
  size_t last_line;

  /**
   * Its reason; empty when nothing was refused.
   *
   * @var char reason[JSON_ERROR_TEXT_SIZE].
   */
  char reason[JSON_ERROR_TEXT_SIZE];
};

/**
 * Add a value to the ones that are there. What doesn't fit is left out, and the comparison
 * then fails.
 *
 * @param struct answers *answers
 *   The answers.
 * @param size_t line
 *   The line of the value.
 * @param const struct json *value
 *   The value.
 */
void answers_add_value(struct answers *answers, size_t line, const struct json *value);

/**
 * Read all values of a reader, and its last answer.
 *
 * @param struct ndjson_reader *reader
 *   The reader. Without one, the answer is the refusal that the library gives then.
 * @param struct answers *answers
 *   Receives the answers. The last one is NDJSON_RECORD when the reader doesn't end after more
 *   values than any test has.
 */
void answers_read(struct ndjson_reader *reader, struct answers *answers);

/**
 * Compare the answers of a reader with the right ones, and print both when they differ.
 *
 * @param const struct answers *actual
 *   The answers of the reader.
 * @param const struct answers *expected
 *   The right ones.
 *
 * @return int
 *   0 when they are the same; otherwise 1.
 */
int answers_compare(const struct answers *actual, const struct answers *expected);

/**
 * Ask a reader again after its last answer, with a place for a value and without one. It has to
 * stay with its answer, its line and its reason, and clear the place.
 *
 * @param struct ndjson_reader *reader
 *   The reader, after answers_read().
 * @param const struct answers *answers
 *   What that gave.
 *
 * @return int
 *   0 when everything stays; otherwise 1.
 */
int answers_ask_again(struct ndjson_reader *reader, const struct answers *answers);

/**
 * Read all values of a file, and write each one to another file.
 *
 * @param FILE *source
 *   The file with the values. It is read from its start.
 * @param FILE *copy
 *   Where they go.
 *
 * @return size_t
 *   How many values were copied: up to the end, or up to the first one that can't be read or
 *   written, or that has another line than its number.
 */
size_t answers_copy_values(FILE *source, FILE *copy);

#endif // ANSWERS_H
