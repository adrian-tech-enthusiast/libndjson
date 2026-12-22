/**
 * @file line_reader.h
 * @brief Give the lines of a file one after another, whatever their length.
 *
 * It knows nothing about JSON.
 */
#ifndef LINE_READER_H
#define LINE_READER_H

#include <stddef.h>
#include <stdio.h>

/**
 * What the next line is.
 */
enum ndjson_line_result {

  /**
   * A line that holds text.
   */
  NDJSON_LINE_TEXT,

  /**
   * The end of the file: there is no further line.
   */
  NDJSON_LINE_END,

  /**
   * A line that holds nothing.
   */
  NDJSON_LINE_EMPTY,

  /**
   * A line with a zero byte.
   */
  NDJSON_LINE_ZERO_BYTE,

  /**
   * A line over the limit.
   */
  NDJSON_LINE_TOO_LONG,

  /**
   * A line there is no memory left for.
   */
  NDJSON_LINE_NO_MEMORY,

  /**
   * The file can't be read.
   */
  NDJSON_LINE_READ_ERROR
};

/**
 * The lines of one open file.
 */
struct ndjson_line_reader {

  /**
   * The file. It is the caller's, and is never closed here.
   *
   * @var FILE *stream.
   */
  FILE *stream;

  /**
   * The bytes that were read last.
   *
   * @var char *block.
   */
  char *block;

  /**
   * The number of bytes that are read at a time, after the first block.
   *
   * @var size_t block_size.
   */
  size_t block_size;

  /**
   * The number of bytes in the block.
   *
   * @var size_t block_length.
   */
  size_t block_length;

  /**
   * The number of bytes of the block that lines have taken.
   *
   * @var size_t block_position.
   */
  size_t block_position;

  /**
   * 1 once the first block was read; otherwise 0.
   *
   * @var int is_started.
   */
  int is_started;

  /**
   * 1 once the file gave fewer bytes than it was asked for: it has ended, or it
   * can't be read. Otherwise 0.
   *
   * @var int is_exhausted.
   */
  int is_exhausted;

  /**
   * The text of the line, with a zero byte after it. Every line uses it again.
   *
   * @var char *line.
   */
  char *line;

  /**
   * The number of bytes in the line, the zero byte not counted.
   *
   * @var size_t line_length.
   */
  size_t line_length;

  /**
   * The number of bytes the line has room for.
   *
   * @var size_t line_capacity.
   */
  size_t line_capacity;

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
};

/**
 * Prepare to read the lines of a file.
 *
 * @param struct ndjson_line_reader *lines
 *   The line reader.
 * @param FILE *stream
 *   The file, at its start.
 * @param size_t max_line_size
 *   The most bytes a line may take, its line break not counted.
 * @param size_t block_size
 *   The number of bytes to read at a time, at least 1. The first block has room
 *   for the byte-order mark, whatever the size.
 *
 * @return int
 *   0 on success; 1 when there is no memory left.
 */
int ndjson_line_reader_init(struct ndjson_line_reader *lines, FILE *stream, size_t max_line_size, size_t block_size);

/**
 * Read the next line. Its text is in the line reader until the next call.
 *
 * @param struct ndjson_line_reader *lines
 *   The line reader. After an answer other than NDJSON_LINE_TEXT, it isn't
 *   asked again.
 *
 * @return enum ndjson_line_result
 *   What the line is.
 */
enum ndjson_line_result ndjson_line_reader_next(struct ndjson_line_reader *lines);

/**
 * Add bytes to the line, and a zero byte after them.
 *
 * @param struct ndjson_line_reader *lines
 *   The line reader.
 * @param const char *bytes
 *   The bytes.
 * @param size_t length
 *   The number of bytes.
 *
 * @return int
 *   0 on success; 1 when there is no memory left.
 */
int ndjson_line_reader_add(struct ndjson_line_reader *lines, const char *bytes, size_t length);

/**
 * Free the blocks of a line reader, but not the line reader.
 *
 * @param struct ndjson_line_reader *lines
 *   The line reader.
 */
void ndjson_line_reader_clear(struct ndjson_line_reader *lines);

#endif // LINE_READER_H
