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
 * @file error.h
 * @brief Fill the struct ndjson_error of a caller.
 */

#ifndef ERROR_H
#define ERROR_H

#include <stddef.h>
#include <json_status_codes.h>
#include "../include/ndjson_status_codes.h"

/**
 * Say that a call worked: NDJSON_OK, no place, no number of the system and no reason.
 *
 * @param struct ndjson_error *error
 *   The error. With NULL, nothing is written.
 */
void ndjson_internal_clear_error(struct ndjson_error *error);

/**
 * Say why something is refused, and on which line. The column and the number of the system are 0.
 *
 * @param struct ndjson_error *error
 *   The error. With NULL, nothing is written.
 * @param enum ndjson_status status
 *   The kind of the refusal.
 * @param size_t line
 *   The line that it is about, or 0.
 * @param const char *reason
 *   The reason, without the line.
 *
 * @return enum ndjson_status
 *   The status, as it was given.
 */
enum ndjson_status ndjson_internal_refuse(struct ndjson_error *error, enum ndjson_status status, size_t line, const char *reason);

/**
 * Say what libjson has refused.
 *
 * @param struct ndjson_error *error
 *   The error. With NULL, nothing is written.
 * @param size_t line
 *   The line whose text libjson got, or 0 for a value that it can't write.
 * @param const struct json_error *json_error
 *   The error of libjson.
 *
 * @return enum ndjson_status
 *   The status that says the same as the one of libjson.
 */
enum ndjson_status ndjson_internal_refuse_json(struct ndjson_error *error, size_t line, const struct json_error *json_error);

/**
 * Say what the system has refused, with its number, and with its reason behind a beginning.
 *
 * @param struct ndjson_error *error
 *   The error. With NULL, nothing is written.
 * @param enum ndjson_status status
 *   NDJSON_READ_FAILED, NDJSON_WRITE_FAILED or NDJSON_NAME_NOT_SYNCED.
 * @param size_t line
 *   The line that it is about, or 0.
 * @param int system_error
 *   The number of the system.
 *
 * @return enum ndjson_status
 *   The status, as it was given.
 */
enum ndjson_status ndjson_internal_refuse_system(struct ndjson_error *error, enum ndjson_status status, size_t line, int system_error);

#endif // ERROR_H
