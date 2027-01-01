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
 * @file line.h
 * @brief What a line has besides its text: the byte-order mark and the line break.
 */

#ifndef LINE_H
#define LINE_H

#include <stdbool.h>
#include <stddef.h>

/**
 * A line in the memory, or what is left of it.
 */
struct text_line {

  /**
   * The bytes, with a zero byte behind them. There can be others among them too.
   *
   * @var char *bytes.
   */
  char *bytes;

  /**
   * Their number, without the zero byte behind them.
   *
   * @var size_t length.
   */
  size_t length;

  /**
   * True when its line break was taken off, and it ended with an LF. Only the last line of a file
   * can end without one.
   *
   * @var bool has_line_feed.
   */
  bool has_line_feed;
};

/**
 * Give the most bytes that a line may have with everything that its limit doesn't count. It
 * can be a few too many: the reader measures the text itself.
 *
 * @param size_t max_line_size
 *   The limit.
 *
 * @return size_t
 *   The number for file_read_line().
 */
size_t ndjson_internal_line_find_most_bytes(size_t max_line_size);

/**
 * Take the byte-order mark off the start of a line, if there is one.
 *
 * @param struct text_line *line
 *   The first line of the file. Nothing is left of it when it is the mark alone.
 */
void ndjson_internal_line_skip_mark(struct text_line *line);

/**
 * Take the line break off the end of a line: an LF or a CRLF (NDJSON 1.0.0, section 3.2).
 * The last line of a file can have none, and a CR alone at its end goes too.
 *
 * @param struct text_line *line
 *   The line. It has at least one byte, and a zero byte takes the place of its line break.
 */
void ndjson_internal_line_cut_break(struct text_line *line);

#endif // LINE_H
