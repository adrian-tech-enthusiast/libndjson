/**
 * @file reader.h
 * @brief The reader of a file, for the library and its tests.
 */
#ifndef READER_H
#define READER_H

#include "../include/ndjson.h"
#include "line_reader.h"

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
   * The lines of the file.
   *
   * @var struct ndjson_line_reader lines.
   */
  struct ndjson_line_reader lines;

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

/**
 * Create a reader that reads blocks of a given size.
 *
 * ndjson_reader_create() chooses the size itself. A test can choose a small
 * one, so that a block ends anywhere in a line.
 *
 * @param FILE *stream
 *   The file, at its start.
 * @param size_t max_line_size
 *   The most bytes a line may take, at least 1.
 * @param size_t block_size
 *   The number of bytes to read at a time, at least 1.
 *
 * @return struct ndjson_reader*
 *   The reader, which ndjson_reader_destroy() frees; NULL when an argument is
 *   refused or there is no memory left.
 */
struct ndjson_reader *ndjson_reader_create_with_block(FILE *stream, size_t max_line_size, size_t block_size);

#endif // READER_H
