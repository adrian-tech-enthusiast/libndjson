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
#include <file_stream.h>
#include <json_text.h>
#include "../include/ndjson.h"
#include "error.h"

/**
 * Look for an argument that ndjson_write_record() can't work with.
 *
 * @param FILE *stream
 *   Where the line goes.
 * @param const struct json *value
 *   The value.
 *
 * @return const char*
 *   What is wrong with the first one; NULL when both are fine.
 */
static const char* find_wrong_argument(FILE *stream, const struct json *value) {
  if (stream == NULL) {
    return "the stream is NULL";
  }
  if (file_is_wide_stream(stream)) {
    return "the stream was set to wide characters";
  }
  return (value == NULL) ? "the value is NULL" : NULL;
}

/**
 * Write a text that takes one line, and an LF after it (NDJSON 1.0.0, section 3.1).
 *
 * @param FILE *stream
 *   Where the line goes.
 * @param const char *text
 *   The text.
 * @param struct ndjson_error *error
 *   Receives the number and the reason of the system when a write fails. It may be NULL.
 *
 * @return enum ndjson_status
 *   NDJSON_OK or NDJSON_WRITE_FAILED.
 */
static enum ndjson_status write_line(FILE *stream, const char *text, struct ndjson_error *error) {
  errno = 0;
  if (fputs(text, stream) == EOF || fputc('\n', stream) == EOF) {
    return ndjson_internal_refuse_system(error, NDJSON_WRITE_FAILED, 0, errno);
  }
  ndjson_internal_clear_error(error);
  return NDJSON_OK;
}

/** {@inheritdoc} */
enum ndjson_status ndjson_write_record(FILE *stream, const struct json *value, struct ndjson_error *error) {
  const char *wrong_argument = find_wrong_argument(stream, value);
  if (wrong_argument != NULL) {
    return ndjson_internal_refuse(error, NDJSON_BAD_ARGUMENT, 0, wrong_argument);
  }

  // After a write that failed, the stream can end with a part of a line, and this value would
  // be glued to it.
  if (ferror(stream) != 0) {
    return ndjson_internal_refuse(error, NDJSON_WRITE_FAILED, 0, "an earlier read or write on the stream has failed");
  }

  // The whole value is encoded before the first byte is written. Its text has no line break:
  // json_encode() writes one in a string or a key as \n or \r.
  struct json_error json_error;
  char *text = json_encode(value, &json_error);
  if (text == NULL) {
    return ndjson_internal_refuse_json(error, 0, &json_error);
  }
  enum ndjson_status status = write_line(stream, text, error);
  allocator_free(text);
  return status;
}
