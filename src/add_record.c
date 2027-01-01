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
 * @file add_record.c
 * @brief Add a value to a file, as the only program that adds to it.
 */

#include <stddef.h>
#include <allocator.h>
#include <file_contents.h>
#include <json_text.h>
#include "../include/ndjson.h"
#include "error.h"

/**
 * Say why libfile could not add the line.
 *
 * @param struct ndjson_error *error
 *   Receives the refusal. It may be NULL.
 * @param enum file_status file_status
 *   What file_add_line() gave, which isn't FILE_OK.
 * @param int system_error
 *   The number that it gave.
 *
 * @return enum ndjson_status
 *   The status that says the same.
 */
static enum ndjson_status refuse_file(struct ndjson_error *error, enum file_status file_status, int system_error) {
  if (file_status == FILE_IN_USE) {
    return ndjson_internal_refuse(error, NDJSON_IN_USE, 0, "another program or thread is adding to the file");
  }
  if (file_status == FILE_NO_MEMORY) {
    return ndjson_internal_refuse(error, NDJSON_NO_MEMORY, 0, "there is no memory left for the line");
  }
  if (file_status == FILE_BAD_ARGUMENT) {
    // The path is there, and a line of libjson has no line break. What is left is the third one.
    return ndjson_internal_refuse(error, NDJSON_BAD_ARGUMENT, 0, "the value for the disk is no enum file_sync");
  }
  enum ndjson_status status = (file_status == FILE_NAME_NOT_SYNCED) ? NDJSON_NAME_NOT_SYNCED : NDJSON_WRITE_FAILED;
  return ndjson_internal_refuse_system(error, status, 0, system_error);
}

/** {@inheritdoc} */
enum ndjson_status ndjson_add_record(const char *path, const struct json *value, enum file_sync sync, struct ndjson_error *error) {
  if (path == NULL || value == NULL) {
    return ndjson_internal_refuse(error, NDJSON_BAD_ARGUMENT, 0, (path == NULL) ? "the path is NULL" : "the value is NULL");
  }

  // The whole value is encoded first, so one that JSON can't hold creates no file.
  struct json_error json_error;
  char *line = json_encode(value, &json_error);
  if (line == NULL) {
    return ndjson_internal_refuse_json(error, 0, &json_error);
  }
  int system_error = 0;
  enum file_status file_status = file_add_line(path, line, sync, &system_error);
  allocator_free(line);
  if (file_status != FILE_OK) {
    return refuse_file(error, file_status, system_error);
  }
  ndjson_internal_clear_error(error);
  return NDJSON_OK;
}
