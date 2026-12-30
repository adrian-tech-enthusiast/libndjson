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
 * @file write_record.c
 * @brief Write a value on a line of its own.
 */

#include <errno.h>
#include <stdio.h>
#include <allocator.h>
#include "../include/ndjson.h"

/**
 * Write a text that takes one line, and an LF after it (NDJSON 1.0.0, section 3.1).
 *
 * @param FILE *stream
 *   Where the line goes.
 * @param const char *text
 *   The text.
 *
 * @return int
 *   0 on success; 1 when a write fails, with the reason in errno.
 */
static int write_line(FILE *stream, const char *text) {
  if (fputs(text, stream) == EOF) {
    return 1;
  }
  if (fputc('\n', stream) == EOF) {
    return 1;
  }
  return 0;
}

/** {@inheritdoc} */
int ndjson_write_record(FILE *stream, const struct json *value) {
  if (stream == NULL) {
    errno = EINVAL;
    return 1;
  }

  // After a write that failed, the stream can end with a part of a line, and this value would
  // be glued to it.
  if (ferror(stream) != 0) {
    errno = EIO;
    return 1;
  }

  // The whole value is encoded before the first byte is written. json_encode() refuses a
  // NULL, and says why in errno. Its text has no line break: it writes one in a string or a
  // key as \n or \r.
  char *text = json_encode(value);
  if (text == NULL) {
    return 1;
  }
  int write_status = write_line(stream, text);
  allocator_free(text); // It keeps errno.
  return write_status;
}
