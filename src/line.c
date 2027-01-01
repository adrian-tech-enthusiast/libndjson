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
 * @file line.c
 * @brief Take off what a line has besides its text: the byte-order mark and the line break.
 */

#include <stddef.h>
#include <stdint.h>
#include <utf8.h>
#include "line.h"

/**
 * The number of bytes of the UTF-8 byte-order mark, which some programs write at the start of a
 * file. A reader may ignore it (RFC 8259, section 8.1).
 */
#define BYTE_ORDER_MARK_LENGTH 3

/**
 * The most bytes of a line that its limit doesn't count: the byte-order mark, a CR
 * and an LF.
 */
#define UNCOUNTED_LENGTH (BYTE_ORDER_MARK_LENGTH + 2)

/** {@inheritdoc} */
size_t ndjson_internal_line_find_most_bytes(size_t max_line_size) {
  if (max_line_size > SIZE_MAX - UNCOUNTED_LENGTH) {
    return SIZE_MAX;
  }
  return max_line_size + UNCOUNTED_LENGTH;
}

/** {@inheritdoc} */
void ndjson_internal_line_skip_mark(struct text_line *line) {
  size_t mark_length = utf8_measure_byte_order_mark(line->bytes, line->length);
  line->bytes += mark_length;
  line->length -= mark_length;
}

/** {@inheritdoc} */
void ndjson_internal_line_cut_break(struct text_line *line) {
  line->has_line_feed = (line->bytes[line->length - 1] == '\n');
  if (line->has_line_feed) {
    line->length--;
  }
  if (line->length > 0 && line->bytes[line->length - 1] == '\r') {
    line->length--;
  }
  line->bytes[line->length] = '\0';
}
