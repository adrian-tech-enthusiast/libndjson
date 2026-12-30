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
 * One thread at a time may use a reader, and one at a time may write to a stream. Several may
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
#include <json.h>

/**
 * What ndjson_read_record() found.
 */
enum ndjson_status {

  /**
   * A value.
   */
  NDJSON_RECORD,

  /**
   * The end of the file: every line was read.
   */
  NDJSON_END,

  /**
   * A refusal; ndjson_reader_error() says why.
   */
  NDJSON_FAILURE,
};

/**
 * Reads the values of one open file, one line after another.
 */
struct ndjson_reader;

/**
 * Write one value on one line, and end the line with an LF. A line break in a string or a key
 * is written as \n or \r, so it doesn't end the line. This is section 3.1 of NDJSON, but nobody
 * checks that the strings are UTF-8.
 *
 * To add values to a file that is there, open it with file_extend() of libfile. When the last
 * line of the file has no line break, it gets one first. With fopen(), the new value would be
 * glued to that line, and 12 and 34 become 1234.
 *
 * After a write that failed, nobody knows how the file ends: with a part of the line, with the
 * whole value and no LF, or even before values of earlier calls, because the stream has a
 * buffer. So the stream takes no value any more. Close it, and open the file with file_extend()
 * to go on: what is there stays on a line of its own. ndjson_read_record() refuses a part of a
 * value, but a part of a number is a number too.
 *
 * @param FILE *stream
 *   Where the line goes. The caller opens and closes it. When the disk is full, the error may
 *   show only when the stream is closed, so look at what file_close() or fclose() returns. It has
 *   to be a stream of bytes, as fopen() gives it. One that was set to wide characters takes
 *   nothing: the call returns 1, and errno has no reason then.
 * @param const struct json *value
 *   The value.
 *
 * @return int
 *   0 on success. 1 with the reason in errno. It is EINVAL when an argument is NULL, or when
 *   arrays and objects lie deeper inside each other than JSON_MAX_DEPTH levels, and ENOMEM when
 *   there is no memory left for the text. It is EIO when an earlier read or write on the stream
 *   has failed. In these cases nothing is written. When this write fails, it is what the system
 *   said, such as ENOSPC for a full disk, and a part of the line may be there. The system can say
 *   EIO and ENOMEM too, so only EINVAL proves that nothing was written.
 */
int ndjson_write_record(FILE *stream, const struct json *value);

/**
 * Create a reader over an open file.
 *
 * @param FILE *stream
 *   The file, at its start. The caller opens and closes it. After each value it stands at the
 *   start of the next line.
 * @param size_t max_line_size
 *   The most bytes a line may take, at least 1. Its line break isn't counted, nor is a
 *   byte-order mark at the start of the file.
 *
 * @return struct ndjson_reader*
 *   The reader, which ndjson_reader_destroy() frees. NULL with the reason in errno: EINVAL
 *   when the stream is NULL or the size is 0, and ENOMEM when there is no memory left.
 */
struct ndjson_reader* ndjson_reader_create(FILE *stream, size_t max_line_size);

/**
 * Read the value on the next line.
 *
 * A line ends with an LF or a CRLF, and one that isn't JSON is refused, as section 3.2 of
 * NDJSON says. An empty line is refused too, where it allows to skip it.
 *
 * A last line without a line break counts as a whole one. When the program that wrote it was
 * stopped inside a number, the part that is there is a number too: 285 of 2850. Only a line
 * break at the end of the file says that the last line is whole.
 *
 * After NDJSON_END or NDJSON_FAILURE, every later call gives the same answer, also when the file
 * has grown. For its new lines, call clearerr() on the stream, and create a new reader. A
 * NULL value_out is a failure like any other, and so is a stream on which an earlier read or
 * write has failed.
 *
 * @param struct ndjson_reader *reader
 *   The reader.
 * @param struct json **value_out
 *   Receives the value, or NULL when there is none. The caller owns it and frees it with
 *   json_destroy(); it stays valid after the reader is gone.
 *
 * @return enum ndjson_status
 *   NDJSON_RECORD, NDJSON_END or NDJSON_FAILURE, which is also the answer without a reader.
 */
enum ndjson_status ndjson_read_record(struct ndjson_reader *reader, struct json **value_out);

/**
 * Tell which line the last value came from.
 *
 * A caller that finds something wrong with a value names its line with it.
 *
 * @param const struct ndjson_reader *reader
 *   The reader.
 *
 * @return size_t
 *   The line's number, from 1. After a refusal, the refused line; at the end of the file, its last
 *   line. A call without a place for the value reads no line, so the number stays the one of the
 *   last value. 0 before the first call, and for NULL.
 */
size_t ndjson_reader_line(const struct ndjson_reader *reader);

/**
 * Tell why the reader refused the file.
 *
 * @param const struct ndjson_reader *reader
 *   The reader.
 *
 * @return const char*
 *   The reason with its line, such as "line 3: it is empty", for the caller to put into a
 *   message of its own; an empty text when nothing was refused. A line that isn't one JSON
 *   value also has the byte where it goes wrong, from 1, such as "line 3, column 14: a comma or
 *   ] is expected here". A byte-order mark isn't counted. A file that can't be read has the
 *   system's reason, such as "line 1: the file can't be read: Is a directory", in the language
 *   that the program has set. Missing memory is "line 2: there is no memory left for the line",
 *   or "line 2: the memory is missing" when the line was read, and its value needs more. Two
 *   reasons have no line: "there is no reader", for NULL, and "there is nowhere to put the
 *   value". The reader owns the text.
 */
const char* ndjson_reader_error(const struct ndjson_reader *reader);

/**
 * Free a reader. The file stays open, and the values stay the caller's.
 *
 * @param struct ndjson_reader *reader
 *   The reader; NULL does nothing.
 */
void ndjson_reader_destroy(struct ndjson_reader *reader);

#endif // NDJSON_H
