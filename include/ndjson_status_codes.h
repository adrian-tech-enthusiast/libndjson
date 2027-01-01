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
 * @file ndjson_status_codes.h
 * @brief All answers of libndjson: how a call ended, the error with its line and its reason, and
 *   a sentence for each status.
 */

#ifndef NDJSON_STATUS_CODES_H
#define NDJSON_STATUS_CODES_H

#include <stddef.h>

/**
 * The room for a reason, with its closing zero byte. A longer one is cut behind a whole character
 * of UTF-8.
 */
#define NDJSON_REASON_SIZE 256

/**
 * The room for the sentence of an error, with its line and its column: what ndjson_error_text()
 * writes.
 */
#define NDJSON_ERROR_TEXT_SIZE (NDJSON_REASON_SIZE + 64)

/**
 * How a call ended.
 */
enum ndjson_status {

  /**
   * It worked.
   */
  NDJSON_OK = 0,

  /**
   * The call is wrong: a pointer that it needs is NULL, a limit is 0, or a stream was set to wide
   * characters.
   */
  NDJSON_BAD_ARGUMENT = 1,

  /**
   * There is not enough memory.
   */
  NDJSON_NO_MEMORY = 2,

  /**
   * A number of the value is NaN or infinite. JSON has neither, so the value can't be written.
   * The reason names its member.
   */
  NDJSON_NOT_FINITE = 3,

  /**
   * A line has more bytes than the limit of the call, the arrays and objects of a value lie
   * deeper inside each other than JSON_MAX_DEPTH levels, or a number of a line is above the
   * largest double.
   */
  NDJSON_TOO_LARGE = 4,

  /**
   * A line isn't one JSON value, or it is empty. The error has the line, the column and the
   * reason.
   */
  NDJSON_WRONG_FORM = 5,

  /**
   * The system could not read the file, or an earlier read or write on the stream has failed. The
   * error has the system's number, when there is one.
   */
  NDJSON_READ_FAILED = 6,

  /**
   * The system could not write, or an earlier read or write on the stream has failed. The error
   * has the system's number, when there is one.
   */
  NDJSON_WRITE_FAILED = 7,

  /**
   * The function of the caller refused a value. The error has its reason.
   */
  NDJSON_CALLBACK_FAILED = 8,

  /**
   * Another program or thread is adding to the file right now. A second call a moment later can
   * work.
   */
  NDJSON_IN_USE = 9,

  /**
   * The last line of the file has no line break, and the call needs one: the line may have been
   * cut off. The error has the line.
   */
  NDJSON_OPEN_LINE = 10,

  /**
   * The line is in the file, and waiting until the name of a new file is on the disk has failed. A
   * second call would add the line twice. The error has the system's number.
   */
  NDJSON_NAME_NOT_SYNCED = 11,
};

/**
 * Why a call was refused, and where. A call that takes one fills it in every case: after a good
 * answer the status is NDJSON_OK, the numbers are 0 and the reason is the empty text.
 */
struct ndjson_error {

  /**
   * The kind of the refusal: the status that the call gave.
   *
   * @var enum ndjson_status status.
   */
  enum ndjson_status status;

  /**
   * The line of the file, from 1. 0 when the reason has no line: a call is wrong, or a value
   * can't be written.
   *
   * @var size_t line.
   */
  size_t line;

  /**
   * The byte in that line where it stops being JSON, from 1. A byte-order mark isn't counted. 0
   * when the reason has no such place.
   *
   * @var size_t column.
   */
  size_t column;

  /**
   * The number that the system gave for a read or a write that failed, as errno has it. 0 when
   * the system refused nothing.
   *
   * @var int system_error.
   */
  int system_error;

  /**
   * The reason without its place, such as "it is empty". A file that can't be read has the
   * system's reason behind it, in the language that the program has set.
   *
   * @var char reason[NDJSON_REASON_SIZE].
   */
  char reason[NDJSON_REASON_SIZE];
};

/**
 * Give the sentence for a status, for a message.
 *
 * It says the kind of a refusal. The reason of an error says more.
 *
 * @param enum ndjson_status status
 *   The status.
 *
 * @return const char*
 *   The sentence, in English, with a point at its end. It is a constant, so nobody frees it. A
 *   number that is no status gives a sentence that says so.
 */
const char* ndjson_status_text(enum ndjson_status status);

/**
 * Write the sentence of an error, with its place in front: "line 3: it is empty", or
 * "line 3, column 14: a comma or ] is expected here".
 *
 * An error without a line gives its reason alone, and one without a refusal the empty text. A
 * program puts the sentence into a message of its own.
 *
 * @param const struct ndjson_error *error
 *   The error. NULL gives the empty text.
 * @param char text_out[static NDJSON_ERROR_TEXT_SIZE]
 *   Receives the sentence, which always fits and ends with a zero byte.
 */
void ndjson_error_text(const struct ndjson_error *error, char text_out[static NDJSON_ERROR_TEXT_SIZE]);

#endif // NDJSON_STATUS_CODES_H
