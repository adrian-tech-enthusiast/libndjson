/**
 * @file reader_fields.h
 * @brief The fields of a reader, for the files that have a part in it.
 */

#ifndef READER_FIELDS_H
#define READER_FIELDS_H

#include <stddef.h>
#include <stdio.h>
#include "../include/ndjson.h"

/**
 * The room for the reason of a refusal. The longest ones come from libjson, which
 * says how much they take.
 */
#define READER_ERROR_SIZE JSON_ERROR_TEXT_SIZE

/**
 * A reader: it gives the lines of a file to the JSON decoder.
 */
struct ndjson_reader {

  /**
   * The file. It is the caller's, and is never closed here.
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
   * The number of the last line, from 1; 0 before the first one.
   *
   * @var size_t line_number.
   */
  size_t line_number;

  /**
   * Whether the reader goes on: NDJSON_RECORD as long as it does, also before its first
   * answer. NDJSON_END and NDJSON_FAILURE are its last answer, and stay.
   *
   * @var enum ndjson_status status.
   */
  enum ndjson_status status;

  /**
   * The reason of the refusal; empty without one.
   *
   * @var char error[READER_ERROR_SIZE].
   */
  char error[READER_ERROR_SIZE];
};

#endif // READER_FIELDS_H
