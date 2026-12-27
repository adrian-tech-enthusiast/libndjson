/**
 * @file reader.c
 * @brief Read an NDJSON file, one value after the other.
 */

#include <errno.h>
#include <stdint.h>
#include <string.h>
#include <allocator.h>
#include <filehelper.h>
#include "../include/ndjson.h"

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
 * The room for the reason of a refusal. The longest ones come from libjson, which
 * says how much they take.
 */
#define ERROR_SIZE JSON_ERROR_TEXT_SIZE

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
 * What stands before the system's reason why a file can't be read.
 */
#define UNREADABLE "the file can't be read: "

/**
 * The room for the system's reason. With UNREADABLE before it, it fits into the reason of a
 * line.
 */
#define SYSTEM_REASON_SIZE (JSON_REASON_SIZE - sizeof(UNREADABLE))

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
   * @var char error[ERROR_SIZE].
   */
  char error[ERROR_SIZE];
};

/**
 * A line in the memory, or what is left of it.
 */
struct text_line {

  /**
   * The bytes, with a NUL behind them. There can be zero bytes among them too.
   *
   * @var char *bytes.
   */
  char *bytes;

  /**
   * Their number, without the NUL.
   *
   * @var size_t length.
   */
  size_t length;
};

/**
 * Keep the reason why the last line is refused.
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
  // At most 27 bytes stand before the reason, so it always fits.
  (void)snprintf(reader->error, sizeof(reader->error), "line %zu: %s", reader->line_number, reason);
  return NDJSON_FAILURE;
}

/**
 * Keep the reason that the last line is over the limit.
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
 * Keep the reason that the last line has a zero byte, in the words that libjson has for a file.
 *
 * @param struct ndjson_reader *reader
 *   The reader.
 * @param size_t position
 *   Where the zero byte stands in the line, from 0. A byte-order mark isn't counted.
 *
 * @return enum ndjson_status
 *   NDJSON_FAILURE.
 */
static enum ndjson_status refuse_zero_byte(struct ndjson_reader *reader, size_t position) {
  // Two numbers of 20 digits and the words take less than half of the room.
  (void)snprintf(reader->error, sizeof(reader->error), "line %zu, column %zu: JSON has no zero byte", reader->line_number, position + 1);
  return NDJSON_FAILURE;
}

/**
 * Keep the reason that the system gave for a file that can't be read.
 *
 * @param struct ndjson_reader *reader
 *   The reader.
 * @param int error_number
 *   The errno of the read that failed.
 *
 * @return enum ndjson_status
 *   NDJSON_FAILURE.
 */
static enum ndjson_status refuse_unread_file(struct ndjson_reader *reader, int error_number) {
  char system_reason[SYSTEM_REASON_SIZE];
  errno = error_number;
  (void)file_error_text(NULL, system_reason, sizeof(system_reason)); // A reason that is cut off still helps.
  char reason[JSON_REASON_SIZE];
  (void)snprintf(reason, sizeof(reason), UNREADABLE "%s", system_reason);
  return refuse_line(reader, reason);
}

/**
 * Keep the reason why the next line can't be read.
 *
 * @param struct ndjson_reader *reader
 *   The reader.
 * @param int error_number
 *   Why file_read_line() failed: the errno after it.
 *
 * @return enum ndjson_status
 *   NDJSON_FAILURE.
 */
static enum ndjson_status refuse_failed_read(struct ndjson_reader *reader, int error_number) {
  if (error_number == EMSGSIZE) {
    return refuse_long_line(reader);
  }
  if (error_number == ENOMEM) {
    return refuse_line(reader, "there is no memory left for the line");
  }
  return refuse_unread_file(reader, error_number);
}

/**
 * Decode the text of the last line, or keep the reason why it is refused.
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
  // The room is enough for every error.
  (void)json_error_text(&error, reader->error, sizeof(reader->error));
  return NDJSON_FAILURE;
}

/**
 * Take the byte-order mark off the start of a line, if there is one.
 *
 * @param struct text_line *line
 *   The first line of the file. Nothing is left of it when it is the mark alone.
 */
static void skip_byte_order_mark(struct text_line *line) {
  if (line->length < BYTE_ORDER_MARK_LENGTH) {
    return;
  }
  if (memcmp(line->bytes, BYTE_ORDER_MARK, BYTE_ORDER_MARK_LENGTH) == 0) {
    line->bytes += BYTE_ORDER_MARK_LENGTH;
    line->length -= BYTE_ORDER_MARK_LENGTH;
  }
}

/**
 * Take the line break off the end of a line: an LF or a CRLF (NDJSON 1.0.0, section 3.2).
 * The last line of a file may have none, and a CR alone at its end goes too.
 *
 * @param struct text_line *line
 *   The line. It has at least one byte, and a NUL takes the place of its line break.
 */
static void cut_line_break(struct text_line *line) {
  if (line->bytes[line->length - 1] == '\n') {
    line->length--;
  }
  if (line->length > 0 && line->bytes[line->length - 1] == '\r') {
    line->length--;
  }
  line->bytes[line->length] = '\0';
}

/**
 * Check a line that was read, and decode its value.
 *
 * @param struct ndjson_reader *reader
 *   The reader.
 * @param struct text_line *line
 *   The line, with its line break. It has at least one byte, and is changed.
 * @param struct json **value_out
 *   Receives the value, or NULL when there is none.
 *
 * @return enum ndjson_status
 *   The answer.
 */
static enum ndjson_status decode_line(struct ndjson_reader *reader, struct text_line *line, struct json **value_out) {
  if (reader->line_number == 1) {
    skip_byte_order_mark(line);
  }
  if (line->length == 0) {
    // The file holds the mark alone, which is no line.
    reader->line_number = 0;
    return NDJSON_END;
  }

  cut_line_break(line);
  if (line->length > reader->max_line_size) {
    return refuse_long_line(reader);
  }
  if (line->length == 0) {
    // Section 3.2 would allow to skip it. But an empty line can be a lost value.
    return refuse_line(reader, "it is empty");
  }
  // The decoder would stop at a zero byte, and never see the rest.
  const char *zero_byte = memchr(line->bytes, '\0', line->length);
  if (zero_byte != NULL) {
    return refuse_zero_byte(reader, (size_t)(zero_byte - line->bytes));
  }
  return decode_text(reader, line->bytes, value_out);
}

/**
 * Give the most bytes that a line may have with everything that its limit doesn't count. It
 * can be a few too many: decode_line() measures the text itself.
 *
 * @param size_t max_line_size
 *   The limit.
 *
 * @return size_t
 *   The number for file_read_line().
 */
static size_t find_most_bytes(size_t max_line_size) {
  if (max_line_size > SIZE_MAX - UNCOUNTED_LENGTH) {
    return SIZE_MAX;
  }
  return max_line_size + UNCOUNTED_LENGTH;
}

/**
 * Read the next line, and decode its value.
 *
 * @param struct ndjson_reader *reader
 *   The reader. It has given neither the end nor a refusal.
 * @param struct json **value_out
 *   Receives the value, or NULL when there is none.
 *
 * @return enum ndjson_status
 *   The answer.
 */
static enum ndjson_status read_value(struct ndjson_reader *reader, struct json **value_out) {
  size_t most_bytes = find_most_bytes(reader->max_line_size);
  char *bytes = NULL;
  size_t length = 0;
  enum file_line_status line_status = file_read_line(reader->stream, most_bytes, &bytes, &length);
  int error_number = errno;
  if (line_status == FILE_END) {
    return NDJSON_END;
  }

  reader->line_number++;
  if (line_status == FILE_FAILURE) {
    return refuse_failed_read(reader, error_number);
  }
  struct text_line line = {bytes, length};
  enum ndjson_status status = decode_line(reader, &line, value_out);
  allocator_free(bytes);
  return status;
}

/** {@inheritdoc} */
struct ndjson_reader *ndjson_reader_create(FILE *stream, size_t max_line_size) {
  if (stream == NULL || max_line_size == 0) {
    errno = EINVAL;
    return NULL;
  }

  struct ndjson_reader *reader = allocator_allocate(1, sizeof(*reader));
  if (reader == NULL) {
    // An allocator of the program's own may leave errno alone.
    errno = ENOMEM;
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
  // The end and a refusal stay.
  if (reader->status != NDJSON_RECORD) {
    return reader->status;
  }
  if (value_out == NULL) {
    // The text is fixed, and fits.
    (void)snprintf(reader->error, sizeof(reader->error), "there is nowhere to put the value");
    reader->status = NDJSON_FAILURE;
    return NDJSON_FAILURE;
  }

  reader->status = read_value(reader, value_out);
  return reader->status;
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
