/**
 * @file reader_line.c
 * @brief Take off what a line has besides its text: the byte-order mark and the line break.
 */

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "reader_line.h"

/**
 * The UTF-8 byte-order mark, which some programs write at the start of a file. A
 * reader may ignore it (RFC 8259, section 8.1).
 */
#define BYTE_ORDER_MARK "\xEF\xBB\xBF"

/**
 * The number of bytes of the byte-order mark.
 */
#define BYTE_ORDER_MARK_LENGTH 3

/**
 * The most bytes of a line that its limit doesn't count: the byte-order mark, a CR
 * and an LF.
 */
#define UNCOUNTED_LENGTH (BYTE_ORDER_MARK_LENGTH + 2)

/** {@inheritdoc} */
size_t ndjson_internal_line_find_most_bytes(size_t max_line_size) {
  if (max_line_size > SIZE_MAX - UNCOUNTED_LENGTH) {
    return SIZE_MAX;
  }
  return max_line_size + UNCOUNTED_LENGTH;
}

/** {@inheritdoc} */
void ndjson_internal_line_skip_mark(struct text_line *line) {
  if (line->length < BYTE_ORDER_MARK_LENGTH) {
    return;
  }
  if (memcmp(line->bytes, BYTE_ORDER_MARK, BYTE_ORDER_MARK_LENGTH) == 0) {
    line->bytes += BYTE_ORDER_MARK_LENGTH;
    line->length -= BYTE_ORDER_MARK_LENGTH;
  }
}

/** {@inheritdoc} */
void ndjson_internal_line_cut_break(struct text_line *line) {
  if (line->bytes[line->length - 1] == '\n') {
    line->length--;
  }
  if (line->length > 0 && line->bytes[line->length - 1] == '\r') {
    line->length--;
  }
  line->bytes[line->length] = '\0';
}
