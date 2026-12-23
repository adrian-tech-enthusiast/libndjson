#include <limits.h>
#include <stdint.h>
#include <string.h>
#include <allocator.h>
#include "line_reader.h"

_Static_assert(CHAR_BIT == 8, "libndjson needs bytes of 8 bits: the byte-order mark is three of them");

/**
 * The UTF-8 byte-order mark, which some programs write at the start of a file.
 */
#define BYTE_ORDER_MARK "\xEF\xBB\xBF"

/**
 * The number of bytes of the byte-order mark.
 */
#define BYTE_ORDER_MARK_LENGTH 3

/**
 * The room for the first line: more than most values need.
 */
#define FIRST_LINE_CAPACITY 256

/**
 * Read more of the file, once the lines have taken the whole block.
 *
 * @param struct ndjson_line_reader *lines
 *   The line reader.
 * @param size_t size
 *   The number of bytes to ask for.
 */
static void read_block(struct ndjson_line_reader *lines, size_t size) {
  lines->block_length = fread(lines->block, 1, size, lines->stream);
  lines->block_position = 0;
  lines->is_exhausted = (lines->block_length < size);
}

/**
 * Read the first bytes of the file, and drop the byte-order mark.
 *
 * @param struct ndjson_line_reader *lines
 *   The line reader.
 */
static void read_first_block(struct ndjson_line_reader *lines) {
  // No more than the mark is read, so that it is never cut in two.
  read_block(lines, BYTE_ORDER_MARK_LENGTH);
  if (lines->is_exhausted != 0) {
    return;
  }
  if (memcmp(lines->block, BYTE_ORDER_MARK, BYTE_ORDER_MARK_LENGTH) == 0) {
    lines->block_position = BYTE_ORDER_MARK_LENGTH;
  }
}

/**
 * Tell whether the line can take more bytes. One byte over the limit is let in,
 * because it may be the CR of a CRLF.
 *
 * @param const struct ndjson_line_reader *lines
 *   The line reader.
 * @param size_t length
 *   The number of bytes.
 *
 * @return int
 *   1 when it can; otherwise 0.
 */
static int has_room(const struct ndjson_line_reader *lines, size_t length) {
  if (length == 0) {
    return 1;
  }
  if (lines->line_length > lines->max_line_size) {
    return 0;
  }
  // Nothing is added to the limit, which may be the largest number there is.
  return ((length - 1) <= (lines->max_line_size - lines->line_length));
}

/**
 * Move bytes from the block to the line, up to an LF or the end of the block.
 *
 * @param struct ndjson_line_reader *lines
 *   The line reader.
 * @param int *is_complete
 *   Receives 1 when an LF ended the line; otherwise 0.
 *
 * @return enum ndjson_line_result
 *   NDJSON_LINE_TEXT, NDJSON_LINE_TOO_LONG or NDJSON_LINE_NO_MEMORY.
 */
static enum ndjson_line_result take_from_block(struct ndjson_line_reader *lines, int *is_complete) {
  const char *start = lines->block + lines->block_position;
  size_t length = lines->block_length - lines->block_position;
  const char *line_feed = memchr(start, '\n', length);
  *is_complete = (line_feed != NULL);
  if (line_feed != NULL) {
    length = (size_t)(line_feed - start);
  }
  if (has_room(lines, length) == 0) {
    return NDJSON_LINE_TOO_LONG;
  }
  if (ndjson_line_reader_add(lines, start, length) != 0) {
    return NDJSON_LINE_NO_MEMORY;
  }
  // The LF is taken from the block too, and is in no line.
  lines->block_position += length + (size_t)*is_complete;
  return NDJSON_LINE_TEXT;
}

/**
 * Take the CR off the end of a whole line, and check what is left.
 *
 * @param struct ndjson_line_reader *lines
 *   The line reader.
 *
 * @return enum ndjson_line_result
 *   NDJSON_LINE_TEXT, or what is wrong with the line.
 */
static enum ndjson_line_result check_line(struct ndjson_line_reader *lines) {
  if ((lines->line_length > 0) && (lines->line[lines->line_length - 1] == '\r')) {
    lines->line_length--;
    lines->line[lines->line_length] = '\0';
  }
  if (lines->line_length > lines->max_line_size) {
    return NDJSON_LINE_TOO_LONG;
  }
  if (lines->line_length == 0) {
    return NDJSON_LINE_EMPTY;
  }
  // A decoder would stop at a zero byte, and never see the rest.
  if (memchr(lines->line, '\0', lines->line_length) != NULL) {
    return NDJSON_LINE_ZERO_BYTE;
  }
  return NDJSON_LINE_TEXT;
}

/** {@inheritdoc} */
int ndjson_line_reader_init(struct ndjson_line_reader *lines, FILE *stream, size_t max_line_size, size_t block_size) {
  // The first block holds as many bytes as the byte-order mark has.
  size_t capacity = (block_size < BYTE_ORDER_MARK_LENGTH) ? BYTE_ORDER_MARK_LENGTH : block_size;
  lines->block = allocator_allocate(capacity, sizeof(char));
  if (lines->block == NULL) {
    return 1;
  }
  lines->stream = stream;
  lines->block_size = block_size;
  lines->block_length = 0;
  lines->block_position = 0;
  lines->is_started = 0;
  lines->is_exhausted = 0;
  lines->line = NULL;
  lines->line_length = 0;
  lines->line_capacity = 0;
  lines->max_line_size = max_line_size;
  lines->line_number = 0;
  return 0;
}

/** {@inheritdoc} */
enum ndjson_line_result ndjson_line_reader_next(struct ndjson_line_reader *lines) {
  if (lines->is_started == 0) {
    read_first_block(lines);
    lines->is_started = 1;
  }
  lines->line_length = 0;
  lines->line_number++;
  int is_complete = 0;
  while (is_complete == 0) {
    if (lines->block_position < lines->block_length) {
      enum ndjson_line_result result = take_from_block(lines, &is_complete);
      if (result != NDJSON_LINE_TEXT) {
        return result;
      }
    } else if (lines->is_exhausted == 0) {
      read_block(lines, lines->block_size);
    } else if (ferror(lines->stream) != 0) {
      return NDJSON_LINE_READ_ERROR;
    } else if (lines->line_length == 0) {
      // The line that was counted above doesn't exist.
      lines->line_number--;
      return NDJSON_LINE_END;
    } else {
      is_complete = 1;
    }
  }
  return check_line(lines);
}

/** {@inheritdoc} */
int ndjson_line_reader_add(struct ndjson_line_reader *lines, const char *bytes, size_t length) {
  // Not even the size of the line and its zero byte may pass the largest number.
  if (length >= (SIZE_MAX - lines->line_length)) {
    return 1;
  }
  size_t needed_capacity = lines->line_length + length + 1;
  size_t capacity = (lines->line_capacity == 0) ? FIRST_LINE_CAPACITY : lines->line_capacity;
  while (capacity < needed_capacity) {
    if (capacity > (SIZE_MAX / 2)) {
      return 1;
    }
    capacity *= 2;
  }
  if (capacity > lines->line_capacity) {
    char *line = allocator_resize(lines->line, capacity, sizeof(char));
    if (line == NULL) {
      return 1;
    }
    lines->line = line;
    lines->line_capacity = capacity;
  }
  memcpy(lines->line + lines->line_length, bytes, length);
  lines->line_length += length;
  lines->line[lines->line_length] = '\0';
  return 0;
}

/** {@inheritdoc} */
void ndjson_line_reader_clear(struct ndjson_line_reader *lines) {
  allocator_free(lines->block);
  allocator_free(lines->line);
  lines->block = NULL;
  lines->line = NULL;
}
