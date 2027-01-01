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
 * @brief What ndjson_read_all() gives for a file, in a form that a test can compare.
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
 * Everything that a call gives.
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
   * How the call ended.
   *
   * @var enum ndjson_status status.
   */
  enum ndjson_status status;

  /**
   * The line of the error, or the line of the last value when nothing was refused.
   *
   * @var size_t last_line.
   */
  size_t last_line;

  /**
   * The number of the system in the error.
   *
   * @var int system_error.
   */
  int system_error;

  /**
   * The sentence of the error; empty when nothing was refused.
   *
   * @var char text[NDJSON_ERROR_TEXT_SIZE].
   */
  char text[NDJSON_ERROR_TEXT_SIZE];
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
 * Read a file with ndjson_read_all(), and keep everything that it gives.
 *
 * @param FILE *stream
 *   The file. Without one, the answer is the refusal that the library gives then.
 * @param size_t max_line_size
 *   The limit for a line.
 * @param enum ndjson_last_line_break last_line_break
 *   Whether the last line needs a line break too.
 * @param struct answers *answers
 *   Receives the answers. The function for the values refuses one when there are more than any
 *   test has.
 */
void answers_read(FILE *stream, size_t max_line_size, enum ndjson_last_line_break last_line_break, struct answers *answers);

/**
 * Compare the answers for a file with the right ones, and print both when they differ.
 *
 * @param const struct answers *actual
 *   The answers.
 * @param const struct answers *expected
 *   The right ones.
 *
 * @return size_t
 *   0 when they are the same; otherwise 1.
 */
size_t answers_compare(const struct answers *actual, const struct answers *expected);

/**
 * Read all values of a file, and write each one to another file.
 *
 * @param FILE *source
 *   The file with the values. It is read from its start.
 * @param FILE *copy
 *   Where they go.
 *
 * @return size_t
 *   How many values were copied. 0 when one can't be read or written, or has another line than
 *   its number.
 */
size_t answers_copy_values(FILE *source, FILE *copy);

#endif // ANSWERS_H
