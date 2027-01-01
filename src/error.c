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
 * @file error.c
 * @brief The error of a call: why something is refused, and in which place.
 */

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <file_status_codes.h>
#include <str.h>
#include "error.h"

_Static_assert(SIZE_MAX <= UINT64_MAX, "libndjson needs a size_t of at most 64 bits: each sentence has room for numbers of 20 digits");
_Static_assert(JSON_REASON_SIZE <= NDJSON_REASON_SIZE, "libndjson needs room for each reason of libjson");

/** {@inheritdoc} */
void ndjson_internal_clear_error(struct ndjson_error *error) {
  if (error == NULL) {
    return;
  }
  error->status = NDJSON_OK;
  error->line = 0;
  error->column = 0;
  error->system_error = 0;
  error->reason[0] = '\0';
}

/**
 * Fill the error of a refusal, without a column and without a number of the system.
 *
 * @param struct ndjson_error *error
 *   Receives the refusal. It may be NULL.
 * @param enum ndjson_status status
 *   The kind of the refusal.
 * @param size_t line
 *   The line, or 0.
 * @param const char *reason
 *   The reason. Its end is cut when it is too long.
 */
static void fill_error(struct ndjson_error *error, enum ndjson_status status, size_t line, const char *reason) {
  if (error == NULL) {
    return;
  }
  error->status = status;
  error->line = line;
  error->column = 0;
  error->system_error = 0;
  str_copy_text_into(reason, error->reason, sizeof(error->reason));
}

/** {@inheritdoc} */
enum ndjson_status ndjson_internal_refuse(struct ndjson_error *error, enum ndjson_status status, size_t line, const char *reason) {
  fill_error(error, status, line, reason);
  return status;
}

/**
 * Find the status that says the same as one of libjson.
 *
 * @param enum json_status json_status
 *   A refusal of json_decode() or json_encode().
 *
 * @return enum ndjson_status
 *   The status of this library.
 */
static enum ndjson_status find_status(enum json_status json_status) {
  if (json_status == JSON_NO_MEMORY) {
    return NDJSON_NO_MEMORY;
  }
  if (json_status == JSON_TOO_LARGE) {
    return NDJSON_TOO_LARGE;
  }
  if (json_status == JSON_NOT_FINITE) {
    return NDJSON_NOT_FINITE;
  }
  return (json_status == JSON_BAD_ARGUMENT) ? NDJSON_BAD_ARGUMENT : NDJSON_WRONG_FORM;
}

/** {@inheritdoc} */
enum ndjson_status ndjson_internal_refuse_json(struct ndjson_error *error, size_t line, const struct json_error *json_error) {
  enum ndjson_status status = find_status(json_error->status);
  fill_error(error, status, line, json_error->reason);
  if (error != NULL) {
    error->column = json_error->column;
  }
  return status;
}

/**
 * Find what stands in front of the reason of the system.
 *
 * @param enum ndjson_status status
 *   NDJSON_READ_FAILED, NDJSON_WRITE_FAILED or NDJSON_NAME_NOT_SYNCED.
 *
 * @return const char*
 *   The text, with a colon and a space at its end.
 */
static const char* find_beginning(enum ndjson_status status) {
  if (status == NDJSON_READ_FAILED) {
    return "the file can't be read: ";
  }
  return (status == NDJSON_WRITE_FAILED) ? "the file can't be written: " : "the line is in the file, and the name of the file may not be on the disk: ";
}

/** {@inheritdoc} */
enum ndjson_status ndjson_internal_refuse_system(struct ndjson_error *error, enum ndjson_status status, size_t line, int system_error) {
  const char *beginning = find_beginning(status);
  fill_error(error, status, line, beginning);
  if (error == NULL) {
    return status;
  }
  error->system_error = system_error;

  // The reason of the system takes the rest of the room, and its end is cut when it is too long.
  size_t length = strlen(error->reason);
  enum file_status file_status = (status == NDJSON_READ_FAILED) ? FILE_READ_FAILED : FILE_WRITE_FAILED;
  file_error_text(file_status, system_error, NULL, &error->reason[length], sizeof(error->reason) - length);
  return status;
}

/** {@inheritdoc} */
void ndjson_error_text(const struct ndjson_error *error, char text_out[static NDJSON_ERROR_TEXT_SIZE]) {
  if (error == NULL) {
    text_out[0] = '\0';
    return;
  }

  // Each sentence fits: the room has 64 bytes more than a reason, and two numbers of 20 digits
  // with the words around them take 57.
  if (error->line == 0) {
    (void)snprintf(text_out, NDJSON_ERROR_TEXT_SIZE, "%s", error->reason); // It fits.
  } else if (error->column == 0) {
    (void)snprintf(text_out, NDJSON_ERROR_TEXT_SIZE, "line %zu: %s", error->line, error->reason); // It fits.
  } else {
    (void)snprintf(text_out, NDJSON_ERROR_TEXT_SIZE, "line %zu, column %zu: %s", error->line, error->column, error->reason); // It fits.
  }
}
