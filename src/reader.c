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
 * @file reader.c
 * @brief Read an NDJSON file, one value after the other: take a line, check it, and let
 *   libjson decode it.
 */

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <allocator.h>
#include <filehelper.h>
#include <json.h>
#include "../include/ndjson.h"
#include "reader_fields.h"
#include "reader_line.h"
#include "reader_refusal.h"

/**
 * Decode the text of the last line, or keep the reason why it is refused.
 *
 * @param struct ndjson_reader *reader
 *   The reader.
 * @param const char *text
 *   The text, without a zero byte before its end.
 * @param struct json **value_out
 *   Receives the value, or NULL when there is none.
 *
 * @return enum ndjson_status
 *   NDJSON_RECORD or NDJSON_FAILURE.
 */
static enum ndjson_status decode_text(struct ndjson_reader *reader, const char *text, struct json **value_out) {
  struct json_error error;
  *value_out = json_decode_with_error(text, &error);
  if (*value_out == NULL) {
    return ndjson_internal_refuse_json(reader, &error);
  }
  return NDJSON_RECORD;
}

/**
 * Check a line that was read, and decode its value.
 *
 * @param struct ndjson_reader *reader
 *   The reader.
 * @param struct text_line *line
 *   The line, with its line break and without a byte-order mark. It has at least one byte, and
 *   is changed.
 * @param struct json **value_out
 *   Receives the value, or NULL when there is none.
 *
 * @return enum ndjson_status
 *   NDJSON_RECORD or NDJSON_FAILURE.
 */
static enum ndjson_status decode_line(struct ndjson_reader *reader, struct text_line *line, struct json **value_out) {
  ndjson_internal_line_cut_break(line);
  if (line->length > reader->max_line_size) {
    return ndjson_internal_refuse_long_line(reader);
  }
  if (line->length == 0) {
    // Section 3.2 would allow to skip it. But an empty line can be a lost value.
    return ndjson_internal_refuse_line(reader, "it is empty");
  }

  // The decoder would stop at a zero byte, and never see the rest.
  const char *zero_byte = memchr(line->bytes, '\0', line->length);
  if (zero_byte != NULL) {
    return ndjson_internal_refuse_zero_byte(reader, (size_t)(zero_byte - line->bytes));
  }
  return decode_text(reader, line->bytes, value_out);
}

/**
 * Read the next line, and decode its value.
 *
 * @param struct ndjson_reader *reader
 *   The reader. It has given neither the end nor a refusal.
 * @param struct json **value_out
 *   Receives the value, or NULL when there is none.
 *
 * @return enum ndjson_status
 *   The answer.
 */
static enum ndjson_status read_value(struct ndjson_reader *reader, struct json **value_out) {
  size_t most_bytes = ndjson_internal_line_find_most_bytes(reader->max_line_size);
  struct text_line line = {.bytes = NULL, .length = 0};
  enum file_line_status line_status = file_read_line(reader->stream, most_bytes, &line.bytes, &line.length);
  if (line_status == FILE_FAILURE) {
    int error_number = errno;
    reader->line_number++;
    return ndjson_internal_refuse_failed_read(reader, error_number);
  }
  char *bytes = line.bytes;
  if (line_status == FILE_LINE && reader->line_number == 0) {
    ndjson_internal_line_skip_mark(&line);
  }

  // At the end of the file there is no line. A file that holds the mark alone has none either.
  enum ndjson_status status = NDJSON_END;
  if (line.length > 0) {
    reader->line_number++;
    status = decode_line(reader, &line, value_out);
  }
  allocator_free(bytes);
  return status;
}

/** {@inheritdoc} */
struct ndjson_reader* ndjson_reader_create(FILE *stream, size_t max_line_size) {
  if (stream == NULL || max_line_size == 0) {
    errno = EINVAL;
    return NULL;
  }

  struct ndjson_reader *reader = allocator_allocate(1, sizeof(*reader));
  if (reader == NULL) {
    // An allocator of the program's own may leave errno alone.
    errno = ENOMEM;
    return NULL;
  }
  reader->stream = stream;
  reader->max_line_size = max_line_size;
  reader->line_number = 0;
  reader->status = NDJSON_RECORD;
  reader->error[0] = '\0';
  return reader;
}

/** {@inheritdoc} */
enum ndjson_status ndjson_read_record(struct ndjson_reader *reader, struct json **value_out) {
  if (value_out != NULL) {
    *value_out = NULL;
  }
  if (reader == NULL) {
    return NDJSON_FAILURE;
  }

  // The end and a refusal stay.
  if (reader->status != NDJSON_RECORD) {
    return reader->status;
  }
  if (value_out == NULL) {
    reader->status = ndjson_internal_refuse_missing_place(reader);
    return reader->status;
  }

  reader->status = read_value(reader, value_out);
  return reader->status;
}

/** {@inheritdoc} */
size_t ndjson_reader_line(const struct ndjson_reader *reader) {
  if (reader == NULL) {
    return 0;
  }
  return reader->line_number;
}

/** {@inheritdoc} */
const char* ndjson_reader_error(const struct ndjson_reader *reader) {
  if (reader == NULL) {
    return "there is no reader";
  }
  return reader->error;
}

/** {@inheritdoc} */
void ndjson_reader_destroy(struct ndjson_reader *reader) {
  allocator_free(reader);
}
