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
 * @file ndjson.h
 * @brief Read and write NDJSON files, one JSON value on each line.
 *
 * All memory comes from liballocator, also that of the values.
 *
 * A number is kept as a double. Whole numbers up to 2^53 (9007199254740992) on both sides of 0
 * are exact, and a larger one can become its neighbor. So an id above that belongs in a string
 * (RFC 8259, section 6).
 *
 * One thread at a time may read from a stream, and one at a time may write to it. Several may
 * write the same value, as long as none changes it.
 *
 * One program at a time may add to a file: the lines of two would be mixed, because a stream
 * writes its buffer in pieces, and not line by line. libfile's file_extend() says how a lock
 * keeps the second one away.
 *
 * @see https://github.com/ndjson/ndjson-spec
 *   NDJSON 1.0.0 (2014), sections 3.1 and 3.2.
 * @see https://www.rfc-editor.org/rfc/rfc8259
 *   RFC 8259, The JavaScript Object Notation (JSON) Data Interchange Format (2017), for each
 *   value.
 */

#ifndef NDJSON_H
#define NDJSON_H

#include <stddef.h>
#include <stdio.h>
#include <json_tree.h>
#include "ndjson_status_codes.h"

/**
 * Handle one value of a file, for ndjson_read_all().
 *
 * The value is valid only while the function runs: the library frees it afterwards, so copy what
 * is to be kept.
 *
 * @param const struct json *value
 *   The value of the line.
 * @param size_t line
 *   The number of the line, from 1.
 * @param struct ndjson_error *error
 *   The error of the call, never NULL, with an empty reason before each value. A function that
 *   refuses the value writes its sentence into the reason: ndjson_refuse_record() does it for a
 *   text, and snprintf() with sizeof(error->reason) for one with numbers. The line is filled in
 *   already: the function leaves it out of its sentence.
 * @param void *context
 *   What the caller of ndjson_read_all() has given for it. It may be NULL.
 *
 * @return enum ndjson_status
 *   NDJSON_OK to go on. Every other status refuses the value: ndjson_read_all() stops and gives
 *   NDJSON_CALLBACK_FAILED, with what was written into the reason, or its own sentence when
 *   nothing was.
 */
typedef enum ndjson_status (*ndjson_visit_function)(const struct json *value, size_t line, struct ndjson_error *error, void *context);

/**
 * Read a file to its end, and give the value of each line to a function of the caller.
 *
 * It is the one way to read: the library frees each value after the function has seen it, so
 * nothing is left for the caller to free. Reading stops at the first refusal, and nothing is
 * printed. When the function has refused a value, the stream stands at the start of the next line.
 *
 * A line ends with an LF or a CRLF, and one that isn't JSON is refused, as section 3.2 of NDJSON
 * says. An empty line is refused too, where it allows to skip it. A byte-order mark at the start
 * of the file is skipped.
 *
 * A last line without a line break counts as a whole one. When the program that wrote it was
 * stopped inside a number, the part that is there is a number too: 285 of 2850. Only a line break
 * at the end of the file says that the last line is whole.
 *
 * A stream on which an earlier read or write has failed is refused like a file that can't be
 * read. A call that is wrong reads nothing.
 *
 * @param FILE *stream
 *   The file, at its start. The caller opens and closes it, and doesn't read from it during the
 *   call.
 * @param size_t max_line_size
 *   The most bytes a line may take. Its line break isn't counted, nor is a byte-order mark at the
 *   start of the file. SIZE_MAX takes every line, and 0 is refused.
 * @param ndjson_visit_function visit
 *   Handles each value.
 * @param void *context
 *   Handed to visit as it is. It may be NULL.
 * @param struct ndjson_error *error
 *   Receives the line and the reason of a refusal: the library's own, or what visit wrote. It may
 *   be NULL.
 *
 * @return enum ndjson_status
 *   NDJSON_OK when every value was accepted, also for an empty file. NDJSON_WRONG_FORM for a line
 *   that is empty or isn't one JSON value. NDJSON_CALLBACK_FAILED when visit refuses a value.
 *   NDJSON_TOO_LARGE for a line above the limit, and for a value that is nested too deep or has a
 *   number that is too large for a double. NDJSON_READ_FAILED when the system refuses, with its
 *   number, NDJSON_NO_MEMORY, and NDJSON_BAD_ARGUMENT for a stream or a function that is NULL, for
 *   a stream of wide characters, and for a limit of 0.
 */
enum ndjson_status ndjson_read_all(FILE *stream, size_t max_line_size, ndjson_visit_function visit, void *context, struct ndjson_error *error);

/**
 * Refuse a value with a sentence, in an ndjson_visit_function:
 * return ndjson_refuse_record(error, "the id is missing").
 *
 * @param struct ndjson_error *error
 *   The error that the function got. With NULL, nothing is written.
 * @param const char *reason
 *   The sentence, without the line. One that is too long for the room is cut behind a whole
 *   character of UTF-8. With NULL, the reason stays as it is.
 *
 * @return enum ndjson_status
 *   NDJSON_CALLBACK_FAILED in every case, for the function to give back.
 */
enum ndjson_status ndjson_refuse_record(struct ndjson_error *error, const char *reason);

/**
 * Write one value on one line of an open stream, and end the line with an LF.
 *
 * A line break in a string or a key is written as \n or \r, so it doesn't end the line. This is
 * section 3.1 of NDJSON, but nobody checks that the strings are UTF-8.
 *
 * To add values to a file that is there, open it with file_extend() of libfile. When the last line
 * of the file has no line break, it gets one first. With fopen(), the new value would be glued to
 * that line, and 12 and 34 become 1234.
 *
 * After a write that failed, nobody knows how the file ends: with a part of the line, with the
 * whole value and no LF, or even before values of earlier calls, because the stream has a buffer.
 * So the stream takes no value any more. Close it, and open the file with file_extend() to go on:
 * what is there stays on a line of its own. ndjson_read_all() refuses a part of a value, but a
 * part of a number is a number too.
 *
 * @param FILE *stream
 *   Where the line goes. The caller opens and closes it. When the disk is full, the error may show
 *   only when the stream is closed, so look at what file_close() or fclose() returns. It has to be
 *   a stream of bytes, as fopen() gives it. One that was set to wide characters takes nothing.
 * @param const struct json *value
 *   The value.
 * @param struct ndjson_error *error
 *   Receives the kind and the reason of a refusal, and the system's number for a write that
 *   failed. It may be NULL.
 *
 * @return enum ndjson_status
 *   NDJSON_OK when the stream has taken the line. Nothing is written after NDJSON_BAD_ARGUMENT for
 *   a pointer that is NULL or a stream of wide characters, NDJSON_NOT_FINITE and NDJSON_TOO_LARGE
 *   for a value that JSON can't hold, and NDJSON_NO_MEMORY. An array or an object that could not
 *   take one of its children gives the reason for that, as json_encode() says it.
 *   NDJSON_WRITE_FAILED when an earlier read or write on the stream has failed, with nothing
 *   written and no number of the system, or when this write fails, with the number: a part of the
 *   line may be there then.
 */
enum ndjson_status ndjson_write_record(FILE *stream, const struct json *value, struct ndjson_error *error);

#endif // NDJSON_H
