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
 * @file rules.h
 * @brief What the rules of the format say about a text, found in another way than the library's.
 */

#ifndef RULES_H
#define RULES_H

#include <stddef.h>
#include "../include/ndjson.h"
#include "answers.h"

/**
 * The byte-order mark, which may stand at the start of a text.
 */
#define BYTE_ORDER_MARK "\xEF\xBB\xBF"

/**
 * The bytes of the mark, without the zero byte behind them.
 */
#define BYTE_ORDER_MARK_LENGTH 3

/**
 * The most bytes that a line of a text for rules_apply() may have.
 */
#define MOST_LINE_LENGTH 127

/**
 * An NDJSON text.
 */
struct ndjson_text {

  /**
   * Its bytes, with no zero byte behind them.
   *
   * @var const char *bytes.
   */
  const char *bytes;

  /**
   * How many there are.
   *
   * @var size_t length.
   */
  size_t length;

  /**
   * The most bytes that a line may take.
   *
   * @var size_t max_line_size.
   */
  size_t max_line_size;

  /**
   * Whether the last line needs a line break too.
   *
   * @var enum ndjson_last_line_break last_line_break.
   */
  enum ndjson_last_line_break last_line_break;
};

/**
 * Find the right answers for a text: cut the text into its lines in memory, and look at each line
 * for itself. libjson says what a line without a mistake of the format gives.
 *
 * @param const struct ndjson_text *text
 *   The text.
 * @param struct answers *answers
 *   Receives the answers.
 */
void rules_apply(const struct ndjson_text *text, struct answers *answers);

#endif // RULES_H
