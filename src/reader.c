#include <stdlib.h>
#include "reader.h"

/**
 * The number of bytes to read at a time: a few pages of memory, so that a large
 * file takes few calls and a small one little memory.
 */
#define BLOCK_SIZE 16384

/**
 * Say what is wrong with a line.
 *
 * @param enum ndjson_line_result result
 *   What the line is; not NDJSON_LINE_TOO_LONG, whose text has a number.
 *
 * @return const char*
 *   The reason, without the line.
 */
static const char *describe_line(enum ndjson_line_result result) {
  switch (result) {
    case NDJSON_LINE_EMPTY:
      return "it is empty";
    case NDJSON_LINE_ZERO_BYTE:
      return "it holds a zero byte";
    case NDJSON_LINE_NO_MEMORY:
      return "there is no memory left for the line";
    case NDJSON_LINE_READ_ERROR:
      return "the file can't be read";
    default:
      return "it can't be read as one JSON value";
  }
}

/**
 * Refuse the file because of its last line, and keep the reason.
 *
 * @param struct ndjson_reader *reader
 *   The reader.
 * @param enum ndjson_line_result result
 *   What the line is; NDJSON_LINE_TEXT when its text is no JSON value.
 *
 * @return enum ndjson_status
 *   NDJSON_FAILURE.
 */
static enum ndjson_status refuse_line(struct ndjson_reader *reader, enum ndjson_line_result result) {
  const struct ndjson_line_reader *lines = &reader->lines;
  reader->status = NDJSON_FAILURE;
  if (result == NDJSON_LINE_TOO_LONG) {
    // At most 72 bytes, with two numbers of 20 digits: that always fits.
    (void)snprintf(reader->error, sizeof(reader->error), "line %zu: it is longer than %zu bytes", lines->line_number, lines->max_line_size);
    return NDJSON_FAILURE;
  }
  const char *reason = describe_line(result);
  // At most 64 bytes, with the longest reason.
  (void)snprintf(reader->error, sizeof(reader->error), "line %zu: %s", lines->line_number, reason);
  return NDJSON_FAILURE;
}

/** {@inheritdoc} */
struct ndjson_reader *ndjson_reader_create_with_block(FILE *stream, size_t max_line_size, size_t block_size) {
  if ((stream == NULL) || (max_line_size == 0) || (block_size == 0)) {
    return NULL;
  }
  struct ndjson_reader *reader = malloc(sizeof(struct ndjson_reader));
  if (reader == NULL) {
    return NULL;
  }
  if (ndjson_line_reader_init(&reader->lines, stream, max_line_size, block_size) != 0) {
    free(reader);
    return NULL;
  }
  reader->status = NDJSON_RECORD;
  reader->error[0] = '\0';
  return reader;
}

/** {@inheritdoc} */
struct ndjson_reader *ndjson_reader_create(FILE *stream, size_t max_line_size) {
  return ndjson_reader_create_with_block(stream, max_line_size, BLOCK_SIZE);
}

/** {@inheritdoc} */
enum ndjson_status ndjson_read_record(struct ndjson_reader *reader, struct json **value_out) {
  if (value_out != NULL) {
    *value_out = NULL;
  }
  if (reader == NULL) {
    return NDJSON_FAILURE;
  }
  // The end and a failure stay.
  if (reader->status != NDJSON_RECORD) {
    return reader->status;
  }
  if (value_out == NULL) {
    // The text is fixed, and fits.
    (void)snprintf(reader->error, sizeof(reader->error), "there is nowhere to put the value");
    reader->status = NDJSON_FAILURE;
    return NDJSON_FAILURE;
  }
  enum ndjson_line_result result = ndjson_line_reader_next(&reader->lines);
  if (result == NDJSON_LINE_END) {
    reader->status = NDJSON_END;
    return NDJSON_END;
  }
  if (result != NDJSON_LINE_TEXT) {
    return refuse_line(reader, result);
  }
  *value_out = json_decode(reader->lines.line);
  if (*value_out == NULL) {
    return refuse_line(reader, NDJSON_LINE_TEXT);
  }
  return NDJSON_RECORD;
}

/** {@inheritdoc} */
size_t ndjson_reader_line(const struct ndjson_reader *reader) {
  if (reader == NULL) {
    return 0;
  }
  return reader->lines.line_number;
}

/** {@inheritdoc} */
const char *ndjson_reader_error(const struct ndjson_reader *reader) {
  if (reader == NULL) {
    return "there is no reader";
  }
  return reader->error;
}

/** {@inheritdoc} */
void ndjson_reader_destroy(struct ndjson_reader *reader) {
  if (reader == NULL) {
    return;
  }
  ndjson_line_reader_clear(&reader->lines);
  free(reader);
}
