#include <stdint.h>
#include <allocator.h>
#include "reader.h"

_Static_assert(SIZE_MAX <= UINT64_MAX, "libndjson needs a size_t of at most 64 bits: a reader's error text has room for numbers of 20 digits");

/**
 * The number of bytes to read at a time: a few pages of memory, so that a large
 * file takes few calls and a small one little memory.
 */
#define BLOCK_SIZE 16384

/**
 * The room for the reason of a line that is too long: with a number of 20 digits,
 * it takes 45 bytes.
 */
#define LONG_LINE_REASON_SIZE 48

/**
 * Refuse the file because of its last line, and keep the reason.
 *
 * @param struct ndjson_reader *reader
 *   The reader.
 * @param const char *reason
 *   What is wrong, without the line. It has less than JSON_REASON_SIZE bytes.
 *
 * @return enum ndjson_status
 *   NDJSON_FAILURE.
 */
static enum ndjson_status refuse_line(struct ndjson_reader *reader, const char *reason) {
  reader->status = NDJSON_FAILURE;
  // At most 27 bytes stand before the reason, so it always fits.
  (void)snprintf(reader->error, sizeof(reader->error), "line %zu: %s", reader->lines.line_number, reason);
  return NDJSON_FAILURE;
}

/**
 * Refuse the file because its last line is over the limit.
 *
 * @param struct ndjson_reader *reader
 *   The reader.
 *
 * @return enum ndjson_status
 *   NDJSON_FAILURE.
 */
static enum ndjson_status refuse_long_line(struct ndjson_reader *reader) {
  char reason[LONG_LINE_REASON_SIZE];
  (void)snprintf(reason, sizeof(reason), "it is longer than %zu bytes", reader->lines.max_line_size);
  return refuse_line(reader, reason);
}

/**
 * Decode the text of the last line, or refuse the file because of it.
 *
 * @param struct ndjson_reader *reader
 *   The reader.
 * @param struct json **value_out
 *   Receives the value, or NULL when there is none.
 *
 * @return enum ndjson_status
 *   NDJSON_RECORD or NDJSON_FAILURE.
 */
static enum ndjson_status decode_line(struct ndjson_reader *reader, struct json **value_out) {
  struct json_error error;
  *value_out = json_decode_with_error(reader->lines.line, &error);
  if (*value_out != NULL) {
    return NDJSON_RECORD;
  }
  if (error.line == 0) {
    // The text isn't wrong: the memory is missing.
    return refuse_line(reader, error.reason);
  }
  // libjson got one line, and calls it line 1.
  error.line = reader->lines.line_number;
  reader->status = NDJSON_FAILURE;
  // The room is enough for every error.
  (void)json_error_text(&error, reader->error, sizeof(reader->error));
  return NDJSON_FAILURE;
}

/** {@inheritdoc} */
struct ndjson_reader *ndjson_reader_create_with_block(FILE *stream, size_t max_line_size, size_t block_size) {
  if ((stream == NULL) || (max_line_size == 0) || (block_size == 0)) {
    return NULL;
  }
  struct ndjson_reader *reader = allocator_allocate(1, sizeof(struct ndjson_reader));
  if (reader == NULL) {
    return NULL;
  }
  if (ndjson_line_reader_init(&reader->lines, stream, max_line_size, block_size) != 0) {
    allocator_free(reader);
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
  switch (result) {
    case NDJSON_LINE_TEXT:
      return decode_line(reader, value_out);
    case NDJSON_LINE_END:
      reader->status = NDJSON_END;
      return NDJSON_END;
    case NDJSON_LINE_EMPTY:
      return refuse_line(reader, "it is empty");
    case NDJSON_LINE_ZERO_BYTE:
      return refuse_line(reader, "it holds a zero byte");
    case NDJSON_LINE_TOO_LONG:
      return refuse_long_line(reader);
    case NDJSON_LINE_NO_MEMORY:
      return refuse_line(reader, "there is no memory left for the line");
    case NDJSON_LINE_READ_ERROR:
    default:
      return refuse_line(reader, "the file can't be read");
  }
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
  allocator_free(reader);
}
