/**
 * @file ndjson.h
 * @brief Read and write NDJSON files, one JSON value on each line.
 *
 * All memory comes from liballocator, also that of the values.
 *
 * @see https://github.com/ndjson/ndjson-spec
 *   NDJSON 1.0.0 (2014), sections 3.1 and 3.2.
 * @see https://www.rfc-editor.org/rfc/rfc8259
 *   RFC 8259, The JavaScript Object Notation (JSON) Data Interchange Format (2017),
 *   for each value.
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
  NDJSON_FAILURE
};

/**
 * Reads the values of one open file, one line after another.
 */
struct ndjson_reader;

/**
 * Write one value on one line, and end the line with an LF. A line break in a
 * string or a key is written as \n or \r, so it doesn't end the line. This is
 * section 3.1 of NDJSON, but nobody checks that the strings are UTF-8.
 *
 * @param FILE *stream
 *   Where the line goes. The caller opens and closes it. When the disk is full,
 *   the error may show only in fclose().
 * @param struct json *value
 *   The value. It stays the caller's, and isn't changed.
 *
 * @return int
 *   0 on success. 1 when an argument is NULL, when json_encode() refuses the value,
 *   such as a number that isn't finite, or when there is no memory left; nothing is
 *   written then. 1 also when a write fails.
 */
int ndjson_write_record(FILE *stream, struct json *value);

/**
 * Create a reader over an open file.
 *
 * @param FILE *stream
 *   The file, at its start. The caller opens and closes it. After each value it
 *   stands at the start of the next line.
 * @param size_t max_line_size
 *   The most bytes a line may take, its line break not counted; at least 1.
 *
 * @return struct ndjson_reader*
 *   The reader, which ndjson_reader_destroy() frees; NULL when an argument is
 *   refused or there is no memory left.
 */
struct ndjson_reader *ndjson_reader_create(FILE *stream, size_t max_line_size);

/**
 * Read the value on the next line.
 *
 * A line ends with an LF or a CRLF, and one that isn't JSON is refused, as section
 * 3.2 of NDJSON says. An empty line is refused too, where it allows to skip it.
 *
 * After NDJSON_END or NDJSON_FAILURE, every later call gives the same answer. A
 * NULL value_out is a failure like any other.
 *
 * @param struct ndjson_reader *reader
 *   The reader.
 * @param struct json **value_out
 *   Receives the value, or NULL when there is none. The caller owns it and
 *   frees it with json_destroy(); it stays valid after the reader is gone.
 *
 * @return enum ndjson_status
 *   NDJSON_RECORD, NDJSON_END or NDJSON_FAILURE.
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
 *   The line's number, from 1. After a refusal, the refused line; at the end of
 *   the file, its last line. 0 before the first call, and for NULL.
 */
size_t ndjson_reader_line(const struct ndjson_reader *reader);

/**
 * Tell why the reader refused the file.
 *
 * @param const struct ndjson_reader *reader
 *   The reader.
 *
 * @return const char*
 *   The reason with its line, such as "line 3: it is empty", for the caller to
 *   put into a message of its own; an empty text when nothing was refused. A line
 *   that isn't one JSON value also has the byte where it goes wrong, from 1, such
 *   as "line 3, column 14: a comma or ] is expected here". A byte-order mark isn't
 *   counted. The reader owns the text.
 */
const char *ndjson_reader_error(const struct ndjson_reader *reader);

/**
 * Free a reader. The file stays open, and the values stay the caller's.
 *
 * @param struct ndjson_reader *reader
 *   The reader; NULL does nothing.
 */
void ndjson_reader_destroy(struct ndjson_reader *reader);

#endif // NDJSON_H
