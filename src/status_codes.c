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
 * @file status_codes.c
 * @brief The sentence of each status.
 */

#include "../include/ndjson_status_codes.h"

/** {@inheritdoc} */
const char* ndjson_status_text(enum ndjson_status status) {
  switch (status) {
    case NDJSON_OK:
      return "It worked.";
    case NDJSON_BAD_ARGUMENT:
      return "The call is wrong: something that it needs is missing or makes no sense.";
    case NDJSON_NO_MEMORY:
      return "There is not enough memory.";
    case NDJSON_NOT_FINITE:
      return "A number of the value is NaN or infinite, and JSON has neither.";
    case NDJSON_TOO_LARGE:
      return "A line or a value is above a limit.";
    case NDJSON_WRONG_FORM:
      return "A line isn't one JSON value.";
    case NDJSON_READ_FAILED:
      return "The system could not read the file.";
    case NDJSON_WRITE_FAILED:
      return "The system could not write the file.";
    case NDJSON_CALLBACK_FAILED:
      return "The function of the caller refused a value.";
    case NDJSON_IN_USE:
      return "Another program or thread is adding to the file right now.";
    case NDJSON_OPEN_LINE:
      return "The last line has no line break, so it may have been cut off.";
    case NDJSON_NAME_NOT_SYNCED:
      return "The line is in the file, and the name of the file may not be on the disk.";
    default:
      return "This number is no status of libndjson.";
  }
}
