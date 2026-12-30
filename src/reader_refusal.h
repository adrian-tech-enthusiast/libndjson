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
 * @file reader_refusal.h
 * @brief Keep why a line is refused, in words and with its number.
 */

#ifndef READER_REFUSAL_H
#define READER_REFUSAL_H

#include <stddef.h>
#include <json.h>
#include "../include/ndjson.h"

/**
 * Keep the reason why the last line is refused.
 *
 * @param struct ndjson_reader *reader
 *   The reader.
 * @param const char *reason
 *   What is wrong, without the line. It has less than JSON_REASON_SIZE bytes.
 *
 * @return enum ndjson_status
 *   NDJSON_FAILURE.
 */
enum ndjson_status ndjson_internal_refuse_line(struct ndjson_reader *reader, const char *reason);

/**
 * Keep the reason that the last line is over the limit.
 *
 * @param struct ndjson_reader *reader
 *   The reader.
 *
 * @return enum ndjson_status
 *   NDJSON_FAILURE.
 */
enum ndjson_status ndjson_internal_refuse_long_line(struct ndjson_reader *reader);

/**
 * Keep the reason that libjson gave for the text of the last line.
 *
 * @param struct ndjson_reader *reader
 *   The reader.
 * @param const struct json_error *error
 *   What json_decode_with_error() wrote.
 *
 * @return enum ndjson_status
 *   NDJSON_FAILURE.
 */
enum ndjson_status ndjson_internal_refuse_json(struct ndjson_reader *reader, const struct json_error *error);

/**
 * Keep the reason that the last line has a zero byte. libjson never sees it, because a text ends
 * there for json_decode_with_error(). So this is the error that json_open_with_error() gives.
 *
 * @param struct ndjson_reader *reader
 *   The reader.
 * @param size_t position
 *   Where the zero byte stands in the line, from 0. A byte-order mark isn't counted.
 *
 * @return enum ndjson_status
 *   NDJSON_FAILURE.
 */
enum ndjson_status ndjson_internal_refuse_zero_byte(struct ndjson_reader *reader, size_t position);

/**
 * Keep the reason why the next line can't be read.
 *
 * @param struct ndjson_reader *reader
 *   The reader.
 * @param int error_number
 *   Why file_read_line() failed: the errno after it.
 *
 * @return enum ndjson_status
 *   NDJSON_FAILURE.
 */
enum ndjson_status ndjson_internal_refuse_failed_read(struct ndjson_reader *reader, int error_number);

/**
 * Keep the reason that a call has no place for the value.
 *
 * @param struct ndjson_reader *reader
 *   The reader.
 *
 * @return enum ndjson_status
 *   NDJSON_FAILURE.
 */
enum ndjson_status ndjson_internal_refuse_missing_place(struct ndjson_reader *reader);

#endif // READER_REFUSAL_H
