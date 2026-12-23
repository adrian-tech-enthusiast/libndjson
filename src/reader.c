#include <errno.h>
#include <stdint.h>
#include <string.h>
#include <allocator.h>
#include <filehelper.h>
#include "reader.h"

_Static_assert(SIZE_MAX <= UINT64_MAX, "libndjson needs a size_t of at most 64 bits: a reader's error text has room for numbers of 20 digits");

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
  (void)snprintf(reader->error, sizeof(reader->error), "line %zu: %s", reader->line_number, reason);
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
  (void)snprintf(reason, sizeof(reason), "it is longer than %zu bytes", reader->max_line_size);
  return refuse_line(reader, reason);
}

/**
 * Refuse the file because its next line can't be read.
 *
 * @param struct ndjson_reader *reader
 *   The reader.
 * @param int reason
 *   Why file_read_line() failed: the errno after it.
 *
 * @return enum ndjson_status
 *   NDJSON_FAILURE.
 */
static enum ndjson_status refuse_unread_line(struct ndjson_reader *reader, int reason) {
  if (reason == EMSGSIZE) {
    return refuse_long_line(reader);
  }
  if (reason == ENOMEM) {
    return refuse_line(reader, "there is no memory left for the line");
  }
  return refuse_line(reader, "the file can't be read");
}

/**
 * Decode the text of the last line, or refuse the file because of it.
 *
 * @param struct ndjson_reader *reader
 *   The reader.
 * @param const char *text
 *   The text, without a zero byte before its end.
 * @param struct json **value_out
 *   Receives the value, or NULL when there is none.
 *
 * @return enum ndjson_status
 *   NDJSON_RECORD or NDJSON_FAILURE.
 */
static enum ndjson_status decode_text(struct ndjson_reader *reader, const char *text, struct json **value_out) {
  struct json_error error;
  *value_out = json_decode_with_error(text, &error);
  if (*value_out != NULL) {
    return NDJSON_RECORD;
  }
  if (error.line == 0) {
    // The text isn't wrong: the memory is missing.
    return refuse_line(reader, error.reason);
  }
  // libjson got one line, and calls it line 1.
  error.line = reader->line_number;
  reader->status = NDJSON_FAILURE;
  // The room is enough for every error.
  (void)json_error_text(&error, reader->error, sizeof(reader->error));
  return NDJSON_FAILURE;
}

/**
 * Take the line break off the end of a line, check what is left, and decode it.
 *
 * @param struct ndjson_reader *reader
 *   The reader.
 * @param char *line
 *   The line without a byte-order mark. A zero byte takes the place of its line
 *   break.
 * @param size_t length
 *   The number of its bytes with the line break, at least 1.
 * @param struct json **value_out
 *   Receives the value, or NULL when there is none.
 *
 * @return enum ndjson_status
 *   NDJSON_RECORD or NDJSON_FAILURE.
 */
static enum ndjson_status read_line(struct ndjson_reader *reader, char *line, size_t length, struct json **value_out) {
  // An LF or a CRLF (NDJSON 1.0.0, section 3.2). The last line may have none.
  size_t text_length = length;
  if (line[text_length - 1] == '\n') {
    text_length--;
  }
  if ((text_length > 0) && (line[text_length - 1] == '\r')) {
    text_length--;
  }
  line[text_length] = '\0';
  if (text_length > reader->max_line_size) {
    return refuse_long_line(reader);
  }
  if (text_length == 0) {
    // Section 3.2 would allow to skip it. But an empty line can be a lost value.
    return refuse_line(reader, "it is empty");
  }
  // The decoder would stop at a zero byte, and never see the rest.
  if (memchr(line, '\0', text_length) != NULL) {
    return refuse_line(reader, "it holds a zero byte");
  }
  return decode_text(reader, line, value_out);
}

/**
 * Read the first line, which can start with the byte-order mark.
 *
 * @param struct ndjson_reader *reader
 *   The reader.
 * @param char *line
 *   The line. It is changed.
 * @param size_t length
 *   The number of its bytes with the line break, at least 1.
 * @param struct json **value_out
 *   Receives the value, or NULL when there is none.
 *
 * @return enum ndjson_status
 *   NDJSON_RECORD, NDJSON_END or NDJSON_FAILURE.
 */
static enum ndjson_status read_first_line(struct ndjson_reader *reader, char *line, size_t length, struct json **value_out) {
  if ((length < BYTE_ORDER_MARK_LENGTH) || (memcmp(line, BYTE_ORDER_MARK, BYTE_ORDER_MARK_LENGTH) != 0)) {
    return read_line(reader, line, length, value_out);
  }
  if (length == BYTE_ORDER_MARK_LENGTH) {
    // The file holds the mark alone, which is no line.
    reader->line_number = 0;
    reader->status = NDJSON_END;
    return NDJSON_END;
  }
  return read_line(reader, line + BYTE_ORDER_MARK_LENGTH, length - BYTE_ORDER_MARK_LENGTH, value_out);
}

/** {@inheritdoc} */
struct ndjson_reader *ndjson_reader_create(FILE *stream, size_t max_line_size) {
  if ((stream == NULL) || (max_line_size == 0)) {
    return NULL;
  }
  struct ndjson_reader *reader = allocator_allocate(1, sizeof(struct ndjson_reader));
  if (reader == NULL) {
    return NULL;
  }
  reader->stream = stream;
  reader->max_line_size = max_line_size;
  reader->line_number = 0;
  reader->status = NDJSON_RECORD;
  reader->error[0] = '\0';
  return reader;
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
  // read_line() measures the text itself, so a few bytes too many do no harm.
  size_t max_length = (reader->max_line_size > (SIZE_MAX - UNCOUNTED_LENGTH)) ? SIZE_MAX : (reader->max_line_size + UNCOUNTED_LENGTH);
  char *line = NULL;
  size_t length = 0;
  enum file_line_status line_status = file_read_line(reader->stream, max_length, &line, &length);
  int reason = errno;
  if (line_status == FILE_END) {
    reader->status = NDJSON_END;
    return NDJSON_END;
  }
  reader->line_number++;
  if (line_status == FILE_FAILURE) {
    return refuse_unread_line(reader, reason);
  }
  enum ndjson_status status = (reader->line_number == 1) ? read_first_line(reader, line, length, value_out) : read_line(reader, line, length, value_out);
  allocator_free(line);
  return status;
}

/** {@inheritdoc} */
size_t ndjson_reader_line(const struct ndjson_reader *reader) {
  if (reader == NULL) {
    return 0;
  }
  return reader->line_number;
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
  allocator_free(reader);
}
