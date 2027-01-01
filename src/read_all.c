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
 * @file read_all.c
 * @brief Read an NDJSON file to its end: take each line, check it, let libjson decode it, and give
 *   its value to the function of the caller.
 */

#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include <allocator.h>
#include <file_stream.h>
#include <json_text.h>
#include <str.h>
#include "../include/ndjson.h"
#include "error.h"
#include "line.h"

/**
 * The room for the reason of a line that is too long: with a number of 20 digits, it takes 45
 * bytes.
 */
#define LONG_LINE_REASON_SIZE 48

/**
 * The reading of one file: what the caller of ndjson_read_all() gave, and the place in the file.
 */
struct reading {

  /**
   * The file.
   *
   * @var FILE *stream.
   */
  FILE *stream;

  /**
   * The most bytes a line may take, its line break not counted.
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

  /**
   * Handles each value.
   *
   * @var ndjson_visit_function visit.
   */
  ndjson_visit_function visit;

  /**
   * What that function gets back.
   *
   * @var void *context.
   */
  void *context;

  /**
   * The error of the call. It is there, also when the caller gave none.
   *
   * @var struct ndjson_error *error.
   */
  struct ndjson_error *error;

  /**
   * The number of the last line, from 1; 0 before the first one.
   *
   * @var size_t line_number.
   */
  size_t line_number;
};

/**
 * Look for an argument that ndjson_read_all() can't work with.
 *
 * @param FILE *stream
 *   The file.
 * @param size_t max_line_size
 *   The limit.
 * @param enum ndjson_last_line_break last_line_break
 *   Whether the last line needs a line break too.
 * @param ndjson_visit_function visit
 *   The function for each value.
 *
 * @return const char*
 *   What is wrong with the first one; NULL when all are fine.
 */
static const char* find_wrong_argument(FILE *stream, size_t max_line_size, enum ndjson_last_line_break last_line_break, ndjson_visit_function visit) {
  if (stream == NULL) {
    return "the stream is NULL";
  }
  if (fwide(stream, 0) > 0) {
    // Such a stream gives no byte, so it would read like an empty file.
    return "the stream was set to wide characters";
  }
  if (max_line_size == 0) {
    return "the limit is 0";
  }
  if (last_line_break != NDJSON_LAST_LINE_BREAK_NEEDED && last_line_break != NDJSON_LAST_LINE_BREAK_NOT_NEEDED) {
    return "the rule for the last line break is unknown";
  }
  return (visit == NULL) ? "the function for the values is NULL" : NULL;
}

/**
 * Refuse a line that is over the limit.
 *
 * @param const struct reading *reading
 *   The reading. Its error gets the refusal.
 * @param size_t line_number
 *   The number of the line.
 *
 * @return enum ndjson_status
 *   NDJSON_TOO_LARGE.
 */
static enum ndjson_status refuse_long_line(const struct reading *reading, size_t line_number) {
  char reason[LONG_LINE_REASON_SIZE];
  (void)snprintf(reason, sizeof(reason), "it is longer than %zu bytes", reading->max_line_size); // It fits.
  return ndjson_internal_refuse(reading->error, NDJSON_TOO_LARGE, line_number, reason);
}

/**
 * Say why there is no next line.
 *
 * @param const struct reading *reading
 *   The reading. Its error gets the refusal.
 * @param enum file_line_status found
 *   What file_read_line() gave: FILE_LINE_TOO_LONG or FILE_LINE_FAILED.
 * @param int system_error
 *   The number that it gave.
 *
 * @return enum ndjson_status
 *   NDJSON_TOO_LARGE, NDJSON_NO_MEMORY or NDJSON_READ_FAILED.
 */
static enum ndjson_status refuse_missing_line(const struct reading *reading, enum file_line_status found, int system_error) {
  size_t line_number = reading->line_number + 1;
  if (found == FILE_LINE_TOO_LONG) {
    return refuse_long_line(reading, line_number);
  }
  if (system_error == ENOMEM) {
    return ndjson_internal_refuse(reading->error, NDJSON_NO_MEMORY, line_number, "there is no memory left for the line");
  }
  return ndjson_internal_refuse_system(reading->error, NDJSON_READ_FAILED, line_number, system_error);
}

/**
 * Complete the error of a value that the function of the caller refused. It wrote the reason, or
 * nothing.
 *
 * @param const struct reading *reading
 *   The reading, with the error that the function got.
 *
 * @return enum ndjson_status
 *   NDJSON_CALLBACK_FAILED.
 */
static enum ndjson_status refuse_value(const struct reading *reading) {
  // The function may have filled the whole room, without a zero byte at its end.
  struct ndjson_error *error = reading->error;
  error->reason[NDJSON_REASON_SIZE - 1] = '\0';
  size_t length = strlen(error->reason);
  if (length == 0) {
    return ndjson_internal_refuse(error, NDJSON_CALLBACK_FAILED, reading->line_number, "the function of the caller refused the value");
  }

  // A reason that fills the room may have been cut, in the middle of a character too.
  str_end_cut_text(error->reason, NDJSON_REASON_SIZE, (int)length + 1);
  error->status = NDJSON_CALLBACK_FAILED;
  error->line = reading->line_number;
  error->column = 0;
  error->system_error = 0;
  return NDJSON_CALLBACK_FAILED;
}

/**
 * Decode the text of a line, and give its value to the function of the caller.
 *
 * @param const struct reading *reading
 *   The reading. Its error gets a refusal.
 * @param const char *text
 *   The text, without a zero byte before its end.
 *
 * @return enum ndjson_status
 *   NDJSON_OK when the text is a value, and the function took it.
 */
static enum ndjson_status visit_text(const struct reading *reading, const char *text) {
  struct json_error json_error;
  struct json *value = json_decode(text, &json_error);
  if (value == NULL) {
    return ndjson_internal_refuse_json(reading->error, reading->line_number, &json_error);
  }

  // What the function wrote for an earlier value, which it took, goes.
  ndjson_internal_clear_error(reading->error);
  reading->error->line = reading->line_number;
  enum ndjson_status status = reading->visit(value, reading->line_number, reading->error, reading->context);
  json_destroy(&value);
  return (status == NDJSON_OK) ? NDJSON_OK : refuse_value(reading);
}

/**
 * Check a line that was read, and give its value to the function of the caller.
 *
 * @param const struct reading *reading
 *   The reading. Its error gets a refusal.
 * @param struct text_line *line
 *   The line, with its line break and without a byte-order mark. It has at least one byte, and is
 *   changed.
 *
 * @return enum ndjson_status
 *   NDJSON_OK when the line has a value, and the function took it.
 */
static enum ndjson_status visit_line(const struct reading *reading, struct text_line *line) {
  ndjson_internal_line_cut_break(line);
  if (line->length > reading->max_line_size) {
    return refuse_long_line(reading, reading->line_number);
  }
  if (!line->has_line_feed && reading->last_line_break == NDJSON_LAST_LINE_BREAK_NEEDED) {
    return ndjson_internal_refuse(reading->error, NDJSON_OPEN_LINE, reading->line_number, "the file ends without a line break, so it can be cut off");
  }
  if (line->length == 0) {
    // Section 3.2 would allow to skip it. But an empty line can be a lost value.
    return ndjson_internal_refuse(reading->error, NDJSON_WRONG_FORM, reading->line_number, "it is empty");
  }

  // The decoder would stop at a zero byte, and never see the rest.
  const char *zero_byte = memchr(line->bytes, '\0', line->length);
  if (zero_byte != NULL) {
    size_t column = (size_t)(zero_byte - line->bytes) + 1;
    const struct json_error json_error = {.status = JSON_WRONG_FORM, .column = column, .reason = "JSON has no zero byte"};
    return ndjson_internal_refuse_json(reading->error, reading->line_number, &json_error);
  }
  return visit_text(reading, line->bytes);
}

/**
 * Take a line that was read, without the byte-order mark that the first one can have.
 *
 * @param struct reading *reading
 *   The reading. It counts the line, and its error gets a refusal.
 * @param struct text_line line
 *   The line, with at least one byte. Its bytes are changed.
 *
 * @return enum ndjson_status
 *   NDJSON_OK when the line has a value, and the function of the caller took it.
 */
static enum ndjson_status take_line(struct reading *reading, struct text_line line) {
  if (reading->line_number == 0) {
    ndjson_internal_line_skip_mark(&line);
  }
  if (line.length == 0) {
    // The file is the mark alone, and has no line.
    return NDJSON_OK;
  }
  reading->line_number++;
  return visit_line(reading, &line);
}

/**
 * Read every line, up to the end of the file or to the first refusal.
 *
 * @param struct reading *reading
 *   The reading. Its error says afterwards how it went.
 *
 * @return enum ndjson_status
 *   NDJSON_OK at the end of the file; otherwise the kind of the refusal.
 */
static enum ndjson_status read_lines(struct reading *reading) {
  size_t most_bytes = ndjson_internal_line_find_most_bytes(reading->max_line_size);
  struct text_line line = {.bytes = NULL, .length = 0, .has_line_feed = false};
  int system_error = 0;
  enum file_line_status found = file_read_line(reading->stream, most_bytes, &line.bytes, &line.length, &system_error);
  while (found == FILE_LINE) {
    enum ndjson_status status = take_line(reading, line);
    allocator_free(line.bytes);
    if (status != NDJSON_OK) {
      return status;
    }
    found = file_read_line(reading->stream, most_bytes, &line.bytes, &line.length, &system_error);
  }
  if (found != FILE_END) {
    return refuse_missing_line(reading, found, system_error);
  }
  ndjson_internal_clear_error(reading->error);
  return NDJSON_OK;
}

/** {@inheritdoc} */
enum ndjson_status ndjson_read_all(FILE *stream, size_t max_line_size, enum ndjson_last_line_break last_line_break, ndjson_visit_function visit, void *context, struct ndjson_error *error) {
  const char *wrong_argument = find_wrong_argument(stream, max_line_size, last_line_break, visit);
  if (wrong_argument != NULL) {
    return ndjson_internal_refuse(error, NDJSON_BAD_ARGUMENT, 0, wrong_argument);
  }

  // The function of the caller always gets an error that it can fill.
  struct ndjson_error own_error;
  struct reading reading = {.stream = stream, .max_line_size = max_line_size, .last_line_break = last_line_break, .visit = visit, .context = context, .line_number = 0};
  reading.error = (error != NULL) ? error : &own_error;
  return read_lines(&reading);
}

/** {@inheritdoc} */
enum ndjson_status ndjson_refuse_record(struct ndjson_error *error, const char *reason) {
  if (error != NULL && reason != NULL) {
    str_copy_text_into(reason, error->reason, sizeof(error->reason));
  }
  return NDJSON_CALLBACK_FAILED;
}
