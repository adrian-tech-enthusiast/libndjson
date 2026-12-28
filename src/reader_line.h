/**
 * @file reader_line.h
 * @brief What a line has besides its text: the byte-order mark and the line break.
 */

#ifndef READER_LINE_H
#define READER_LINE_H

#include <stddef.h>

/**
 * A line in the memory, or what is left of it.
 */
struct text_line {

  /**
   * The bytes, with a zero byte behind them. There can be others among them too.
   *
   * @var char *bytes.
   */
  char *bytes;

  /**
   * Their number, without the zero byte behind them.
   *
   * @var size_t length.
   */
  size_t length;
};

/**
 * Give the most bytes that a line may have with everything that its limit doesn't count. It
 * can be a few too many: the reader measures the text itself.
 *
 * @param size_t max_line_size
 *   The limit.
 *
 * @return size_t
 *   The number for file_read_line().
 */
size_t ndjson_internal_line_find_most_bytes(size_t max_line_size);

/**
 * Take the byte-order mark off the start of a line, if there is one.
 *
 * @param struct text_line *line
 *   The first line of the file. Nothing is left of it when it is the mark alone.
 */
void ndjson_internal_line_skip_mark(struct text_line *line);

/**
 * Take the line break off the end of a line: an LF or a CRLF (NDJSON 1.0.0, section 3.2).
 * The last line of a file may have none, and a CR alone at its end goes too.
 *
 * @param struct text_line *line
 *   The line. It has at least one byte, and a zero byte takes the place of its line break.
 */
void ndjson_internal_line_cut_break(struct text_line *line);

#endif // READER_LINE_H
