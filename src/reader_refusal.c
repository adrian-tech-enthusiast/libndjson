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
 * @file reader_refusal.c
 * @brief Keep why a line is refused, in words and with its number. ndjson_reader_error() gives them
 *   to the caller.
 */

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <filehelper.h>
#include "reader_fields.h"
#include "reader_refusal.h"

/**
 * What this file assumes about the machine. A compiler that has it otherwise stops here
 * with the message.
 */
_Static_assert(SIZE_MAX <= UINT64_MAX, "libndjson needs a size_t of at most 64 bits: a reader's error text has room for numbers of 20 digits");

/**
 * The room for the reason of a line that is too long: with a number of 20 digits,
 * it takes 45 bytes.
 */
#define LONG_LINE_REASON_SIZE 48

/**
 * What stands before the system's reason why a file can't be read.
 */
#define UNREADABLE "the file can't be read: "

/**
 * The room for the system's reason. With UNREADABLE before it, it fits into the reason of a
 * line.
 */
#define SYSTEM_REASON_SIZE (JSON_REASON_SIZE - sizeof(UNREADABLE))

/** {@inheritdoc} */
enum ndjson_status ndjson_internal_refuse_line(struct ndjson_reader *reader, const char *reason) {
  // At most 27 bytes stand before the reason, so it always fits.
  (void)snprintf(reader->error, sizeof(reader->error), "line %zu: %s", reader->line_number, reason);
  return NDJSON_FAILURE;
}

/** {@inheritdoc} */
enum ndjson_status ndjson_internal_refuse_long_line(struct ndjson_reader *reader) {
  char reason[LONG_LINE_REASON_SIZE];

  // It takes at most 45 bytes, and the room has 48.
  (void)snprintf(reason, sizeof(reason), "it is longer than %zu bytes", reader->max_line_size);
  return ndjson_internal_refuse_line(reader, reason);
}

/** {@inheritdoc} */
enum ndjson_status ndjson_internal_refuse_json(struct ndjson_reader *reader, const struct json_error *error) {
  if (error->line == 0) {
    // The text isn't wrong: the memory is missing.
    return ndjson_internal_refuse_line(reader, error->reason);
  }

  // libjson got one line, and calls it line 1.
  struct json_error placed_error = *error;
  placed_error.line = reader->line_number;

  // The room is enough for every error.
  (void)json_error_text(&placed_error, reader->error, sizeof(reader->error));
  return NDJSON_FAILURE;
}

/** {@inheritdoc} */
enum ndjson_status ndjson_internal_refuse_zero_byte(struct ndjson_reader *reader, size_t position) {
  const struct json_error error = {.line = 1, .column = position + 1, .reason = "JSON has no zero byte"};
  return ndjson_internal_refuse_json(reader, &error);
}

/**
 * Keep the reason that the system gave for a file that can't be read.
 *
 * @param struct ndjson_reader *reader
 *   The reader.
 * @param int error_number
 *   The errno of the read that failed.
 *
 * @return enum ndjson_status
 *   NDJSON_FAILURE.
 */
static enum ndjson_status refuse_unread_file(struct ndjson_reader *reader, int error_number) {
  char system_reason[SYSTEM_REASON_SIZE];
  errno = error_number;
  (void)file_error_text(NULL, system_reason, sizeof(system_reason)); // A reason that is cut off still helps.
  char reason[JSON_REASON_SIZE];

  // The words take 24 bytes and the system's reason at most 134, and the room has 160.
  (void)snprintf(reason, sizeof(reason), UNREADABLE "%s", system_reason);
  return ndjson_internal_refuse_line(reader, reason);
}

/** {@inheritdoc} */
enum ndjson_status ndjson_internal_refuse_failed_read(struct ndjson_reader *reader, int error_number) {
  if (error_number == EMSGSIZE) {
    return ndjson_internal_refuse_long_line(reader);
  }
  if (error_number == ENOMEM) {
    return ndjson_internal_refuse_line(reader, "there is no memory left for the line");
  }
  return refuse_unread_file(reader, error_number);
}

/** {@inheritdoc} */
enum ndjson_status ndjson_internal_refuse_missing_place(struct ndjson_reader *reader) {
  // The text is fixed, and fits.
  (void)snprintf(reader->error, sizeof(reader->error), "there is nowhere to put the value");
  return NDJSON_FAILURE;
}
