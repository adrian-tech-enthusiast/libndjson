/**
 * @file reader.h
 * @brief The reader of a file.
 */
#ifndef READER_H
#define READER_H

#include "../include/ndjson.h"

/**
 * The room for the reason of a refusal. The longest ones come from libjson, which
 * says how much they take.
 */
#define NDJSON_READER_ERROR_SIZE JSON_ERROR_TEXT_SIZE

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
   * The last answer. NDJSON_END and NDJSON_FAILURE stay.
   *
   * @var enum ndjson_status status.
   */
  enum ndjson_status status;

  /**
   * The reason of the refusal; empty without one.
   *
   * @var char error[NDJSON_READER_ERROR_SIZE].
   */
  char error[NDJSON_READER_ERROR_SIZE];
};

#endif // READER_H
