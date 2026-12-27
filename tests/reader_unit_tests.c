/**
 * @file reader_unit_tests.c
 * @brief Tests the reader: the texts and their limits, the streams that fail, and the damaged
 *   copies of a text.
 */

/**
 * For close(): plain C has no pipes.
 */
#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <allocator.h>
#include <test.h>
#include "../include/ndjson.h"
#include "description.h"
#include "reader_unit_tests.h"

/**
 * The function that these tests check.
 */
#define SUBJECT "ndjson_read_record()"

/**
 * The room for a text of these tests.
 */
#define MAX_TEXT_LENGTH 64

/**
 * The room for what is said about one check.
 */
#define MAX_NAME_LENGTH 64

/**
 * The letters of the longest string that is read: more than twice the room for the
 * first bytes of a line, so that some lines fill their room to the last byte.
 */
#define MAX_STRING_LENGTH 600

/**
 * The text that unit_test_damaged_texts() damages: three short records, the second
 * holding an escaped line feed, with an LF after the first and third and a CRLF
 * after the second.
 */
#define DAMAGED_TEXT "{\"id\": 1, \"name\": \"Ada Lovelace\"}\n{\"id\": 2, \"note\": \"one\\ntwo\"}\r\n[3, 2.5, null, true]\n"

/**
 * The number of bytes of DAMAGED_TEXT.
 */
#define DAMAGED_TEXT_LENGTH 86

/**
 * The room for the records of one damaged copy: one more than the number of its
 * bytes, so that a copy made of line ends alone still fits.
 */
#define DAMAGED_RECORD_ROOM (DAMAGED_TEXT_LENGTH + 1U)

/**
 * The room for one line of a damaged copy: more than the longest copy, the text
 * with one byte doubled, plus its closing zero byte.
 */
#define DAMAGED_LINE_ROOM 96

/**
 * Opens a stream that gives a text.
 */
typedef FILE *(*text_opener)(const char *text, size_t length);

/**
 * An NDJSON text, and what a reader finds in it.
 */
struct text_case {

  /**
   * The most bytes a line may take.
   *
   * @var size_t max_line_size.
   */
  size_t max_line_size;

  /**
   * What the text shows.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * The text. A @ stands for a zero byte.
   *
   * @var const char *text.
   */
  const char *text;

  /**
   * The values before the end or the refusal, as describe_value() writes them.
   *
   * @var const char *expected.
   */
  const char *expected;

  /**
   * The line that the reader names at the end.
   *
   * @var size_t last_line.
   */
  size_t last_line;

  /**
   * The reason of the refusal; empty when the text is read to its end.
   *
   * @var const char *error.
   */
  const char *error;
};

/**
 * The texts, which hold every rule of the format.
 */
static const struct text_case text_cases[] = {
  {SIZE_MAX, "LF", "{\"id\": 7}\n[1, 2]\n", "1:{\"id\":7} 2:[1,2]", 2, ""},
  {SIZE_MAX, "CRLF", "{\"id\": 7}\r\n[1, 2]\r\n", "1:{\"id\":7} 2:[1,2]", 2, ""},
  {SIZE_MAX, "LF and CRLF in one file", "1\r\n2\n3\r\n", "1:1 2:2 3:3", 3, ""},
  {SIZE_MAX, "no line break at the end", "1\n[2]", "1:1 2:[2]", 2, ""},
  {SIZE_MAX, "a CR as the last byte", "1\n2\r", "1:1 2:2", 2, ""},
  {SIZE_MAX, "an empty file", "", "", 0, ""},
  {SIZE_MAX, "each type that has no parts", "\"a b\"\n-2.5\ntrue\nfalse\nnull\n", "1:\"a b\" 2:-2.5 3:true 4:false 5:null", 5, ""},
  {SIZE_MAX, "empty values", "{}\n[]\n\"\"\n", "1:{} 2:[] 3:\"\"", 3, ""},
  {SIZE_MAX, "values inside one another", "{\"a\":[{\"b\":[]},null]}\n", "1:{\"a\":[{\"b\":[]},null]}", 1, ""},
  {SIZE_MAX, "spaces and tabs around a value", " \t[ 1 , 2 ] \t\r\n", "1:[1,2]", 1, ""},
  {SIZE_MAX, "letters above 127", "\"caf\xC3\xA9 \xE2\x82\xAC\"\n", "1:\"caf\xC3\xA9 \xE2\x82\xAC\"", 1, ""},
  {SIZE_MAX, "a byte-order mark alone", "\xEF\xBB\xBF", "", 0, ""},
  {SIZE_MAX, "a byte-order mark before a value", "\xEF\xBB\xBF" "1\n2\n", "1:1 2:2", 2, ""},

  {SIZE_MAX, "an empty line alone", "\n", "", 1, "line 1: it is empty"},
  {SIZE_MAX, "a CR after a byte-order mark", "\xEF\xBB\xBF\r", "", 1, "line 1: it is empty"},
  {SIZE_MAX, "a byte-order mark on the second line", "1\n\xEF\xBB\xBF" "2\n", "1:1", 2, "line 2, column 1: a byte order mark stands before the JSON text"},
  {SIZE_MAX, "two byte-order marks", "\xEF\xBB\xBF\xEF\xBB\xBF" "1\n", "", 1, "line 1, column 1: a byte order mark stands before the JSON text"},
  {SIZE_MAX, "a part of a byte-order mark", "\xEF\xBB", "", 1, "line 1, column 1: a value is expected here"},
  {SIZE_MAX, "a part of a byte-order mark before a value", "\xEF\xBB" "1\n", "", 1, "line 1, column 1: a value is expected here"},
  {SIZE_MAX, "an empty line that ends with a CRLF", "1\r\n\r\n2\r\n", "1:1", 2, "line 2: it is empty"},
  {SIZE_MAX, "an empty line between two values", "1\n\n2\n", "1:1", 2, "line 2: it is empty"},
  {SIZE_MAX, "an empty line at the end", "1\n2\n\n", "1:1 2:2", 3, "line 3: it is empty"},
  {SIZE_MAX, "a CR alone on the last line", "1\n\r", "1:1", 2, "line 2: it is empty"},
  {SIZE_MAX, "a line of one CR", "1\n\r\r\n", "1:1", 2, "line 2, column 2: a value is expected here"},
  {SIZE_MAX, "an empty line after a byte-order mark", "\xEF\xBB\xBF\n1\n", "", 1, "line 1: it is empty"},
  {SIZE_MAX, "a zero byte before a value", "1\n@2\n", "1:1", 2, "line 2, column 1: JSON has no zero byte"},
  {SIZE_MAX, "a zero byte after a value", "1\n2@\n3\n", "1:1", 2, "line 2, column 2: JSON has no zero byte"},
  {SIZE_MAX, "a zero byte in a string", "\"a@b\"\n", "", 1, "line 1, column 3: JSON has no zero byte"},
  {SIZE_MAX, "a zero byte after a byte-order mark", "\xEF\xBB\xBF" "[1,@2]\n", "", 1, "line 1, column 4: JSON has no zero byte"},
  {SIZE_MAX, "two zero bytes behind something that isn't JSON", "yes@@\n", "", 1, "line 1, column 4: JSON has no zero byte"},
  {SIZE_MAX, "a zero byte alone, and no line break", "@", "", 1, "line 1, column 1: JSON has no zero byte"},
  {SIZE_MAX, "a line of spaces", "1\n  \n", "1:1", 2, "line 2, column 3: a value is expected here"},
  {SIZE_MAX, "two values on one line", "1\n2 3\n4\n", "1:1", 2, "line 2, column 3: nothing may follow the value"},
  {SIZE_MAX, "two objects without a space", "{}{}\n", "", 1, "line 1, column 3: nothing may follow the value"},
  {SIZE_MAX, "a value on two lines", "[1,\n2]\n", "", 1, "line 1, column 4: a value is expected here"},
  {SIZE_MAX, "a last line that was cut short", "[1]\n[2,", "1:[1]", 2, "line 2, column 4: a value is expected here"},
  {SIZE_MAX, "a missing comma behind a byte-order mark", "\xEF\xBB\xBF" "[1 2]\n", "", 1, "line 1, column 4: a comma or ] is expected here"},
  {SIZE_MAX, "a string that never closes", "1\n\"ab\n", "1:1", 2, "line 2, column 1: this string never closes"},
  {SIZE_MAX, "a word that isn't JSON", "true\nyes\n", "1:true", 2, "line 2, column 1: a value is expected here"},
};

/**
 * Lines of exactly the limit, and of one byte more.
 */
static const struct text_case limit_cases[] = {
  {4, "the limit, and an LF", "1234\n5678\n", "1:1234 2:5678", 2, ""},
  {4, "the limit, and a CRLF", "1234\r\n5678\r\n", "1:1234 2:5678", 2, ""},
  {4, "the limit, and no line break", "1234", "1:1234", 1, ""},
  {4, "the limit, and a CR at the end", "1234\r", "1:1234", 1, ""},
  {4, "the limit after a byte-order mark", "\xEF\xBB\xBF" "1234\n", "1:1234", 1, ""},
  {4, "the limit between a byte-order mark and a CRLF", "\xEF\xBB\xBF" "1234\r\n5\n", "1:1234 2:5", 2, ""},
  {4, "spaces count", "1  \n 12 \n", "1:1 2:12", 2, ""},
  {SIZE_MAX - 4, "a limit that has no room for five bytes more", "1\n2\n", "1:1 2:2", 2, ""},
  {SIZE_MAX - 5, "a limit that has room for just five bytes more", "1\n2\n", "1:1 2:2", 2, ""},
  {1, "a limit of one byte", "1\n2\r\n3", "1:1 2:2 3:3", 3, ""},
  {4, "one byte more, and an LF", "12345\n", "", 1, "line 1: it is longer than 4 bytes"},
  {4, "one byte more, and a CRLF", "12345\r\n", "", 1, "line 1: it is longer than 4 bytes"},
  {4, "one byte more, and no line break", "12345", "", 1, "line 1: it is longer than 4 bytes"},
  {4, "one byte more after a byte-order mark", "\xEF\xBB\xBF" "12345\n", "", 1, "line 1: it is longer than 4 bytes"},
  {4, "four bytes more, and an LF", "12345678\n", "", 1, "line 1: it is longer than 4 bytes"},
  {4, "five bytes more, and an LF", "123456789\n", "", 1, "line 1: it is longer than 4 bytes"},
  {4, "a zero byte in a line that is too long", "1@345\n", "", 1, "line 1: it is longer than 4 bytes"},
  {4, "two CRs after the limit", "1234\r\r\n", "", 1, "line 1: it is longer than 4 bytes"},
  {4, "one byte more on the second line", "1\n12345\n2\n", "1:1", 2, "line 2: it is longer than 4 bytes"},
  {4, "many bytes more", "1\n[1,2,3,4,5,6,7,8,9]\n2\n", "1:1", 2, "line 2: it is longer than 4 bytes"},
};

/**
 * Read all the values of a reader, and compare them with the case.
 *
 * @param struct ndjson_reader *reader
 *   The reader, at the start of the text.
 * @param const struct text_case *text_case
 *   The case.
 *
 * @return int
 *   1 when the values, the last answer, its reason and its line are the ones
 *   expected, and stay when the reader is asked again; otherwise 0.
 */
static int gives_values(struct ndjson_reader *reader, const struct text_case *text_case) {
  struct description description;
  enum ndjson_status status = describe_all(reader, MAX_TEXT_LENGTH, &description);
  enum ndjson_status expected_status = (text_case->error[0] == '\0') ? NDJSON_END : NDJSON_FAILURE;
  if (status != expected_status || strcmp(description.text, text_case->expected) != 0) {
    return 0;
  }

  // Ask again, with a pointer that must be cleared.
  struct json *earlier_value = json_null();
  struct json *value = earlier_value;
  enum ndjson_status later_status = ndjson_read_record(reader, &value);
  json_destroy(earlier_value);
  if (later_status != status || value != NULL) {
    return 0;
  }
  later_status = ndjson_read_record(reader, NULL);
  const char *error = ndjson_reader_error(reader);
  size_t last_line = ndjson_reader_line(reader);
  return later_status == status && last_line == text_case->last_line && strcmp(error, text_case->error) == 0;
}

/**
 * Read a text to its end or to a refusal.
 *
 * @param const struct text_case *text_case
 *   The text, and what it gives.
 * @param text_opener open_text
 *   Opens the stream to read from.
 *
 * @return int
 *   1 when it gives what is expected; otherwise 0.
 */
static int is_text_read(const struct text_case *text_case, text_opener open_text) {
  char text[MAX_TEXT_LENGTH];
  size_t length = strlen(text_case->text);
  for (size_t i = 0; i < length; i++) {
    text[i] = (text_case->text[i] == '@') ? '\0' : text_case->text[i];
  }
  FILE *stream = open_text(text, length);
  if (stream == NULL) {
    printf("The text can't be opened.\n");
    return 0;
  }
  struct ndjson_reader *reader = ndjson_reader_create(stream, text_case->max_line_size);
  int is_as_expected = gives_values(reader, text_case);
  if (is_as_expected == 0) {
    const char *error = ndjson_reader_error(reader);
    printf("The reason given is \"%s\".\n", error);
  }
  ndjson_reader_destroy(reader);
  fclose(stream);
  return is_as_expected;
}

/**
 * Read each text of a table.
 *
 * @param const struct text_case *cases
 *   The table.
 * @param size_t case_count
 *   The number of texts.
 * @param text_opener open_text
 *   Opens the stream to read from.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_texts(const struct text_case *cases, size_t case_count, text_opener open_text) {
  int failures = 0;
  for (size_t i = 0; i < case_count; i++) {
    int is_as_expected = is_text_read(&cases[i], open_text);
    failures += unit_test_report(SUBJECT, is_as_expected, cases[i].name);
  }
  return failures;
}

/**
 * Check the arguments that ndjson_reader_create() refuses.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_refused_readers(void) {
  FILE *stream = unit_test_open_text("1\n", 2);
  if (stream == NULL) {
    return unit_test_report(SUBJECT, 0, "a temporary file can't be made");
  }
  errno = 0;
  struct ndjson_reader *reader = ndjson_reader_create(NULL, 1);
  int failures = unit_test_report("ndjson_reader_create()", reader == NULL && errno == EINVAL, "the stream is NULL");
  ndjson_reader_destroy(reader);
  errno = 0;
  reader = ndjson_reader_create(stream, 0);
  failures += unit_test_report("ndjson_reader_create()", reader == NULL && errno == EINVAL, "the limit is 0");
  ndjson_reader_destroy(reader);
  fclose(stream);
  return failures;
}

/**
 * Read with a NULL reader.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_null_reader(void) {
  struct json *earlier_value = json_null();
  struct json *value = earlier_value;
  enum ndjson_status status = ndjson_read_record(NULL, &value);
  json_destroy(earlier_value);
  const char *error = ndjson_reader_error(NULL);
  size_t line = ndjson_reader_line(NULL);
  int is_as_expected = status == NDJSON_FAILURE && value == NULL && strcmp(error, "there is no reader") == 0;
  int failures = unit_test_report(SUBJECT, is_as_expected, "the reader is NULL");
  failures += unit_test_report("ndjson_reader_line()", (line == 0), "the reader is NULL");
  return failures;
}

/**
 * Read with nowhere to put the value.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_null_value(void) {
  FILE *stream = unit_test_open_text("1\n2\n", 4);
  if (stream == NULL) {
    return unit_test_report(SUBJECT, 0, "a temporary file can't be made");
  }
  struct ndjson_reader *reader = ndjson_reader_create(stream, SIZE_MAX);
  enum ndjson_status status = ndjson_read_record(reader, NULL);
  const char *error = ndjson_reader_error(reader);
  int is_as_expected = status == NDJSON_FAILURE && strcmp(error, "there is nowhere to put the value") == 0;
  int failures = unit_test_report(SUBJECT, is_as_expected, "value_out is NULL");
  struct json *value = NULL;
  status = ndjson_read_record(reader, &value);
  is_as_expected = status == NDJSON_FAILURE && value == NULL;
  failures += unit_test_report(SUBJECT, is_as_expected, "a call after value_out was NULL");
  ndjson_reader_destroy(reader);
  json_destroy(value);
  fclose(stream);
  return failures;
}

/**
 * Check what is left when the reader is gone, and the line it names before.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_ownership(void) {
  FILE *stream = unit_test_open_text("[1,2]\n3\n", 8);
  if (stream == NULL) {
    return unit_test_report(SUBJECT, 0, "a temporary file can't be made");
  }
  struct ndjson_reader *reader = ndjson_reader_create(stream, SIZE_MAX);
  size_t first_line = ndjson_reader_line(reader);
  int failures = unit_test_report("ndjson_reader_line()", (first_line == 0), "no line was read yet");
  struct json *value = NULL;
  enum ndjson_status status = ndjson_read_record(reader, &value);
  failures += unit_test_report(SUBJECT, (status == NDJSON_RECORD), "the first value is read");
  ndjson_reader_destroy(reader);
  char *text = (value == NULL) ? NULL : json_encode(value);
  int is_as_expected = text != NULL && strcmp(text, "[1,2]") == 0;
  failures += unit_test_report("ndjson_reader_destroy()", is_as_expected, "a value stays the caller's");
  allocator_free(text);
  json_destroy(value);
  int seek_status = fseek(stream, 0, SEEK_SET);
  int first_byte = fgetc(stream);
  failures += unit_test_report("ndjson_reader_destroy()", seek_status == 0 && first_byte == '[', "the file stays open");
  fclose(stream);
  return failures;
}

/**
 * Read lines of every length around the room that a line gets, each with a CRLF.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_lengths(void) {
  char text[MAX_STRING_LENGTH + 1];
  memset(text, 'a', MAX_STRING_LENGTH);
  text[MAX_STRING_LENGTH] = '\0';
  FILE *stream = unit_test_open_text("", 0);
  if (stream == NULL) {
    return unit_test_report(SUBJECT, 0, "a temporary file can't be made");
  }
  for (int length = 0; length <= MAX_STRING_LENGTH; length++) {
    fprintf(stream, "\"%.*s\"\r\n", length, text);
  }
  int seek_status = fseek(stream, 0, SEEK_SET);
  struct ndjson_reader *reader = ndjson_reader_create(stream, SIZE_MAX);
  size_t right_count = 0;
  for (size_t length = 0; length <= MAX_STRING_LENGTH; length++) {
    struct json *value = NULL;
    enum ndjson_status status = ndjson_read_record(reader, &value);
    const char *string = json_node_to_text(value);
    size_t value_length = (status == NDJSON_RECORD && string != NULL) ? strlen(string) : SIZE_MAX;
    right_count += (value_length == length);
    json_destroy(value);
  }
  ndjson_reader_destroy(reader);
  fclose(stream);
  return unit_test_report(SUBJECT, seek_status == 0 && right_count == MAX_STRING_LENGTH + 1, "lines of every length, without their CR");
}

/**
 * Check that the reader takes no more from the file than the lines it was asked
 * for.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_position(void) {
  FILE *stream = unit_test_open_text("1\r\n[2]\n", 7);
  if (stream == NULL) {
    return unit_test_report(SUBJECT, 0, "a temporary file can't be made");
  }
  struct ndjson_reader *reader = ndjson_reader_create(stream, SIZE_MAX);
  long first_position = ftell(stream);
  struct json *value = NULL;
  enum ndjson_status status = ndjson_read_record(reader, &value);
  long position = ftell(stream);
  json_destroy(value);
  ndjson_reader_destroy(reader);
  fclose(stream);
  int is_right = first_position == 0 && status == NDJSON_RECORD && position == 3;
  return unit_test_report(SUBJECT, is_right, "the file stands at the start of the next line");
}

/**
 * Read a second line that can't be read, after a first one that can.
 *
 * @param struct ndjson_reader *reader
 *   The reader, after its first value.
 * @param enum ndjson_status first_status
 *   Its first answer.
 * @param int error_number
 *   Why the system can't read it.
 * @param const char *place
 *   Where the file is lost, for the names of the checks.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_lost_line(struct ndjson_reader *reader, enum ndjson_status first_status, int error_number, const char *place) {
  struct json *value = NULL;
  enum ndjson_status status = ndjson_read_record(reader, &value);
  const char *error = ndjson_reader_error(reader);
  int is_as_expected = first_status == NDJSON_RECORD && status == NDJSON_FAILURE && value == NULL;
  char name[MAX_NAME_LENGTH];
  snprintf(name, sizeof(name), "the file can't be read %s", place);
  int failures = unit_test_report(SUBJECT, is_as_expected, name);
  char expected[JSON_ERROR_TEXT_SIZE];
  const char *system_reason = strerror(error_number);
  snprintf(expected, sizeof(expected), "line 2: the file can't be read: %s", system_reason);
  snprintf(name, sizeof(name), "the reason when the file can't be read %s", place);
  return failures + unit_test_text(name, error, expected);
}

/**
 * Lose a file between two lines.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_lost_file(void) {
  FILE *stream = unit_test_open_text("10\n2\n", 5);
  if (stream == NULL) {
    return unit_test_report(SUBJECT, 0, "a temporary file can't be made");
  }
  struct ndjson_reader *reader = ndjson_reader_create(stream, SIZE_MAX);
  struct json *value = NULL;
  enum ndjson_status first_status = ndjson_read_record(reader, &value);
  json_destroy(value);
  // From here on the file can only be written, so each read fails.
  FILE *lost_stream = freopen(NULL, "a", stream);
  if (lost_stream == NULL) {
    ndjson_reader_destroy(reader);
    return unit_test_report(SUBJECT, 0, "the file can't be opened again");
  }
  int failures = check_lost_line(reader, first_status, EBADF, "between two lines");
  ndjson_reader_destroy(reader);
  fclose(lost_stream);
  return failures;
}

/**
 * Lose a pipe inside a line.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_lost_pipe(void) {
  int writing_end = -1;
  FILE *stream = unit_test_open_unfinished_pipe("1\n2", 3, &writing_end);
  if (stream == NULL) {
    return unit_test_report(SUBJECT, 0, "a pipe can't be made");
  }
  struct ndjson_reader *reader = ndjson_reader_create(stream, SIZE_MAX);
  struct json *value = NULL;
  enum ndjson_status first_status = ndjson_read_record(reader, &value);
  json_destroy(value);
  int failures = check_lost_line(reader, first_status, EAGAIN, "inside a line");
  ndjson_reader_destroy(reader);
  fclose(stream);
  close(writing_end);
  return failures;
}

/**
 * Read a stream that gives no line at all.
 *
 * @param FILE *stream
 *   The stream, or NULL when it couldn't be opened. It is closed.
 * @param const char *expected
 *   The reason expected.
 * @param const char *name
 *   Which stream it is.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_unreadable_stream(FILE *stream, const char *expected, const char *name) {
  if (stream == NULL) {
    return unit_test_report(SUBJECT, 0, name);
  }
  struct ndjson_reader *reader = ndjson_reader_create(stream, SIZE_MAX);
  struct json *value = NULL;
  enum ndjson_status status = ndjson_read_record(reader, &value);
  const char *error = ndjson_reader_error(reader);
  size_t line = ndjson_reader_line(reader);
  int failures = unit_test_report(SUBJECT, status == NDJSON_FAILURE && value == NULL && line == 1, name);
  failures += unit_test_text(name, error, expected);
  json_destroy(value);
  ndjson_reader_destroy(reader);
  fclose(stream);
  return failures;
}

/**
 * Read a folder, and a stream on which a write has failed.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_unreadable_streams(void) {
  FILE *folder = fopen(".", "rb");
  int failures = check_unreadable_stream(folder, "line 1: the file can't be read: Is a directory", "a folder");
  // This file can only be read, so the write fails.
  FILE *stream = fopen("README.md", "rb");
  int is_ready = stream != NULL && fputc('x', stream) == EOF;
  failures += unit_test_report("fputc()", is_ready, "a write fails on a file that can only be read");
  return failures + check_unreadable_stream(stream, "line 1: the file can't be read: Input/output error", "a stream on which a write has failed");
}

/**
 * What reading a damaged copy gave, while its records are still kept.
 */
struct collected_records {

  /**
   * The records read, in order; NULL for a slot that holds none.
   *
   * @var struct json *values[DAMAGED_RECORD_ROOM].
   */
  struct json *values[DAMAGED_RECORD_ROOM];

  /**
   * The number of records read.
   *
   * @var size_t count.
   */
  size_t count;

  /**
   * The last answer: NDJSON_END or NDJSON_FAILURE, or NDJSON_RECORD when the
   * room for records ran out first.
   *
   * @var enum ndjson_status status.
   */
  enum ndjson_status status;

  /**
   * The value that came with the last answer, or NULL. It is kept so that a
   * caller can free it when it stands with an answer that holds none.
   *
   * @var struct json *value.
   */
  struct json *value;

  /**
   * 1 when each record came on the line after the one before it and was the
   * value of its line; otherwise 0.
   *
   * @var int is_right.
   */
  int is_right;
};

/**
 * Count the lines of a copy: its line ends, plus one for a last line that has
 * none. A line end is an LF; a CR is an ordinary byte.
 *
 * @param const char *text
 *   The copy.
 * @param size_t length
 *   How many bytes the copy has.
 *
 * @return size_t
 *   The number of lines.
 */
static size_t count_lines(const char *text, size_t length) {
  size_t line_count = 0;
  for (size_t i = 0; i < length; i++) {
    if (text[i] == '\n') {
      line_count++;
    }
  }
  int has_partial_line = length > 0 && text[length - 1] != '\n';
  if (has_partial_line != 0) {
    line_count++;
  }
  return line_count;
}

/**
 * Take one line of a copy, without its line end and with one trailing CR taken
 * off, as the reader takes them.
 *
 * @param const char *text
 *   The copy.
 * @param size_t length
 *   How many bytes the copy has.
 * @param size_t line_number
 *   The line, from 1.
 * @param char *buffer
 *   Receives the line, with a zero byte after it; DAMAGED_LINE_ROOM bytes fit.
 * @param size_t *line_length_out
 *   Receives the number of bytes of the line, without the zero byte.
 *
 * @return int
 *   1 when the line was taken; otherwise 0.
 */
static int extract_line(const char *text, size_t length, size_t line_number, char *buffer, size_t *line_length_out) {
  // '?' stands for no byte of a line, so a byte past the line is seen.
  memset(buffer, '?', DAMAGED_LINE_ROOM);
  size_t start = 0;
  size_t current_line = 1;
  while (current_line < line_number) {
    const char *line_end = memchr(text + start, '\n', length - start);
    if (line_end == NULL) {
      return 0;
    }
    size_t line_length = (size_t)(line_end - (text + start));
    start += line_length + 1;
    current_line++;
  }
  const char *line_end = memchr(text + start, '\n', length - start);
  size_t line_length = (line_end == NULL) ? (length - start) : (size_t)(line_end - (text + start));
  memcpy(buffer, text + start, line_length);
  if (line_length > 0 && buffer[line_length - 1] == '\r') {
    line_length--;
  }
  buffer[line_length] = '\0';
  *line_length_out = line_length;
  return 1;
}

/**
 * Tell whether a line is one the reader must refuse: empty, holding a zero
 * byte, or not one JSON value.
 *
 * @param const char *line
 *   The line, without its line end.
 * @param size_t line_length
 *   How many bytes the line has.
 *
 * @return int
 *   1 when the line is refused; otherwise 0.
 */
static int is_bad_line(const char *line, size_t line_length) {
  if (line_length == 0) {
    return 1;
  }
  if (memchr(line, '\0', line_length) != NULL) {
    return 1;
  }
  struct json *value = json_decode(line);
  if (value == NULL) {
    return 1;
  }
  json_destroy(value);
  return 0;
}

/**
 * Tell whether a value is the one of a line, by decoding the line on its own
 * and comparing what both give when written out.
 *
 * @param const struct json *value
 *   The value the reader gave.
 * @param const char *line
 *   The line, without its line end, with a zero byte after it.
 *
 * @return int
 *   1 when they are the same value; otherwise 0.
 */
static int is_record_of_line(const struct json *value, const char *line) {
  struct json *expected = json_decode(line);
  if (expected == NULL) {
    return 0;
  }
  char *expected_text = json_encode(expected);
  char *actual_text = json_encode(value);
  int has_expected_text = expected_text != NULL;
  int has_actual_text = actual_text != NULL;
  int is_same = has_expected_text && has_actual_text && strcmp(expected_text, actual_text) == 0;
  allocator_free(expected_text);
  allocator_free(actual_text);
  json_destroy(expected);
  return is_same;
}

/**
 * Tell whether a record is the one of the line after the records before it.
 *
 * @param struct ndjson_reader *reader
 *   The reader, just after the record.
 * @param struct json *value
 *   The record.
 * @param size_t value_count
 *   The number of records read before it.
 * @param const char *text
 *   The copy.
 * @param size_t length
 *   How many bytes the copy has.
 *
 * @return int
 *   1 when the record is the value of its line; otherwise 0.
 */
static int check_record(struct ndjson_reader *reader, struct json *value, size_t value_count, const char *text, size_t length) {
  size_t line = ndjson_reader_line(reader);
  if (line != value_count + 1) {
    return 0;
  }
  char line_buffer[DAMAGED_LINE_ROOM];
  size_t line_length = 0;
  int extracted = extract_line(text, length, line, line_buffer, &line_length);
  if (extracted == 0) {
    return 0;
  }
  return is_record_of_line(value, line_buffer);
}

/**
 * Read a copy until its end or a refusal, keeping each record and checking
 * that it is the value of its line.
 *
 * @param struct ndjson_reader *reader
 *   The reader.
 * @param const char *text
 *   The copy.
 * @param size_t length
 *   How many bytes the copy has.
 *
 * @return struct collected_records
 *   The records, the last answer, and whether each record was right.
 */
static struct collected_records collect_records(struct ndjson_reader *reader, const char *text, size_t length) {
  struct collected_records collected;
  // A slot that holds no record holds NULL, so freeing every slot is safe.
  for (size_t i = 0; i < DAMAGED_RECORD_ROOM; i++) {
    collected.values[i] = NULL;
  }
  collected.count = 0;
  collected.is_right = 1;
  struct json *value = NULL;
  enum ndjson_status status = ndjson_read_record(reader, &value);
  while (status == NDJSON_RECORD && collected.count < DAMAGED_RECORD_ROOM) {
    int is_record_right = check_record(reader, value, collected.count, text, length);
    if (is_record_right == 0) {
      collected.is_right = 0;
    }
    collected.values[collected.count] = value;
    collected.count++;
    value = NULL;
    status = ndjson_read_record(reader, &value);
  }
  collected.status = status;
  collected.value = value;
  return collected;
}

/**
 * Free each record of a room, and set each slot to NULL.
 *
 * @param struct json **values
 *   The room.
 * @param size_t count
 *   How many slots it has.
 */
static void destroy_values(struct json **values, size_t count) {
  for (size_t i = 0; i < count; i++) {
    json_destroy(values[i]);
    values[i] = NULL;
  }
}

/**
 * Tell whether the line that was refused is one the reader must refuse.
 *
 * @param const char *text
 *   The copy.
 * @param size_t length
 *   How many bytes the copy has.
 * @param size_t line_number
 *   The refused line, from 1.
 *
 * @return int
 *   1 when the line is refused on its own; otherwise 0.
 */
static int is_refusal_line_bad(const char *text, size_t length, size_t line_number) {
  char line_buffer[DAMAGED_LINE_ROOM];
  size_t line_length = 0;
  int extracted = extract_line(text, length, line_number, line_buffer, &line_length);
  if (extracted == 0) {
    return 0;
  }
  return is_bad_line(line_buffer, line_length);
}

/**
 * Tell whether a refusal is right: a reason that isn't empty, a line between
 * 1 and the number of lines, records only for the lines before it, and a line
 * that is refused on its own.
 *
 * @param struct ndjson_reader *reader
 *   The reader, just after the refusal.
 * @param size_t value_count
 *   The number of records read before it.
 * @param const char *text
 *   The copy.
 * @param size_t length
 *   How many bytes the copy has.
 * @param size_t line_count
 *   The number of lines of the copy.
 *
 * @return int
 *   1 when the refusal is right; otherwise 0.
 */
static int check_refusal(struct ndjson_reader *reader, size_t value_count, const char *text, size_t length, size_t line_count) {
  size_t line = ndjson_reader_line(reader);
  const char *error = ndjson_reader_error(reader);
  int has_reason = error[0] != '\0';
  int is_line_in_range = line >= 1 && line <= line_count;
  int is_count_right = is_line_in_range && value_count == line - 1;
  int is_line_bad = is_refusal_line_bad(text, length, line);
  int is_right = has_reason && is_count_right;
  return is_right && is_line_bad;
}

/**
 * Tell whether the end of a copy is right: a record for each line, and no
 * reason.
 *
 * @param struct ndjson_reader *reader
 *   The reader, just after the end.
 * @param size_t value_count
 *   The number of records read.
 * @param size_t line_count
 *   The number of lines of the copy.
 *
 * @return int
 *   1 when the end is right; otherwise 0.
 */
static int check_end(struct ndjson_reader *reader, size_t value_count, size_t line_count) {
  const char *error = ndjson_reader_error(reader);
  return value_count == line_count && error[0] == '\0';
}

/**
 * Tell whether the last answer of a copy is right for what it is.
 *
 * @param struct ndjson_reader *reader
 *   The reader, just after the answer.
 * @param enum ndjson_status status
 *   The answer.
 * @param size_t value_count
 *   The number of records read.
 * @param const char *text
 *   The copy.
 * @param size_t length
 *   How many bytes the copy has.
 * @param size_t line_count
 *   The number of lines of the copy.
 *
 * @return int
 *   1 when the answer is right; otherwise 0.
 */
static int check_terminal(struct ndjson_reader *reader, enum ndjson_status status, size_t value_count, const char *text, size_t length, size_t line_count) {
  if (status == NDJSON_FAILURE) {
    return check_refusal(reader, value_count, text, length, line_count);
  }
  if (status == NDJSON_END) {
    return check_end(reader, value_count, line_count);
  }
  return 0;
}

/**
 * Ask a reader again after its end or refusal: the answer, the line and, on a
 * refusal, the reason must stay, and the output must be cleared.
 *
 * @param struct ndjson_reader *reader
 *   The reader.
 * @param enum ndjson_status first_status
 *   The answer of the last call.
 * @param size_t first_line
 *   The line it named.
 * @param const char *first_error
 *   The reason it gave, when it refused.
 *
 * @return int
 *   1 when the answer stays; otherwise 0.
 */
static int is_still_terminal(struct ndjson_reader *reader, enum ndjson_status first_status, size_t first_line, const char *first_error) {
  // A value stands in the output first, so that leaving it there is seen.
  struct json *earlier_value = json_null();
  struct json *value = earlier_value;
  enum ndjson_status status = ndjson_read_record(reader, &value);
  size_t line = ndjson_reader_line(reader);
  int is_same = status == first_status && value == NULL && line == first_line;
  json_destroy(earlier_value);
  if (first_status == NDJSON_FAILURE) {
    const char *error = ndjson_reader_error(reader);
    is_same = is_same && strcmp(error, first_error) == 0;
  }
  return is_same;
}

/**
 * Read back the records that were written, and tell whether they are the
 * ones that were written, each on its line.
 *
 * @param struct ndjson_reader *reader
 *   The reader, over the written records.
 * @param struct json **expected_values
 *   The records that were written.
 * @param size_t expected_count
 *   How many of them there are.
 *
 * @return int
 *   1 when the second reading gives the same records; otherwise 0.
 */
static int is_second_reading_same(struct ndjson_reader *reader, struct json **expected_values, size_t expected_count) {
  size_t index = 0;
  int is_same = 1;
  while (index < expected_count && is_same != 0) {
    struct json *value = NULL;
    enum ndjson_status status = ndjson_read_record(reader, &value);
    size_t line = ndjson_reader_line(reader);
    int is_next_line = status == NDJSON_RECORD && line == index + 1;
    if (is_next_line != 0) {
      char *expected_text = json_encode(expected_values[index]);
      char *actual_text = json_encode(value);
      int has_text = expected_text != NULL && actual_text != NULL;
      is_same = has_text && strcmp(expected_text, actual_text) == 0;
      allocator_free(expected_text);
      allocator_free(actual_text);
    } else {
      is_same = 0;
    }
    json_destroy(value);
    index++;
  }
  struct json *value = NULL;
  enum ndjson_status last_status = ndjson_read_record(reader, &value);
  json_destroy(value);
  if (last_status != NDJSON_END) {
    is_same = 0;
  }
  return is_same;
}

/**
 * Write the records of a copy read to its end, read them again, and tell
 * whether the second reading gives the same records.
 *
 * @param struct json **values
 *   The records.
 * @param size_t value_count
 *   How many of them there are.
 *
 * @return int
 *   1 when the second reading gives the same records; otherwise 0.
 */
static int check_round_trip(struct json **values, size_t value_count) {
  FILE *stream = unit_test_open_text("", 0);
  if (stream == NULL) {
    return 0;
  }
  int is_written = 1;
  for (size_t i = 0; i < value_count; i++) {
    int status = ndjson_write_record(stream, values[i]);
    if (status != 0) {
      is_written = 0;
    }
  }
  if (is_written == 0) {
    fclose(stream);
    return 0;
  }
  int seek_status = fseek(stream, 0, SEEK_SET);
  struct ndjson_reader *reader = (seek_status == 0) ? ndjson_reader_create(stream, SIZE_MAX) : NULL;
  if (reader == NULL) {
    fclose(stream);
    return 0;
  }
  int is_same = is_second_reading_same(reader, values, value_count);
  ndjson_reader_destroy(reader);
  fclose(stream);
  return is_same;
}

/**
 * Check one damaged copy: reading ends with records or a refusal, no record
 * comes after a refusal and the records before it are those of the lines
 * before it, and a copy read to its end round-trips through the writer.
 *
 * @param struct ndjson_reader *reader
 *   The reader, at the start of the copy.
 * @param const char *text
 *   The copy.
 * @param size_t length
 *   How many bytes the copy has.
 * @param size_t line_count
 *   The number of lines of the copy.
 *
 * @return int
 *   1 when the copy was read as it should; otherwise 0.
 */
static int check_copy(struct ndjson_reader *reader, const char *text, size_t length, size_t line_count) {
  struct collected_records collected = collect_records(reader, text, length);
  int is_right = collected.is_right;
  if (collected.status == NDJSON_RECORD) {
    // The room for records ran out, so reading never ended.
    is_right = 0;
  }
  if (collected.value != NULL) {
    // An end or a refusal holds no value.
    is_right = 0;
    json_destroy(collected.value);
  }
  int is_terminal_right = check_terminal(reader, collected.status, collected.count, text, length, line_count);
  if (is_terminal_right == 0) {
    is_right = 0;
  }
  size_t terminal_line = ndjson_reader_line(reader);
  // The reader gives its own text, and the next call could change it.
  char terminal_error[JSON_ERROR_TEXT_SIZE];
  const char *error = ndjson_reader_error(reader);
  (void)snprintf(terminal_error, sizeof(terminal_error), "%s", error);  // Every reason fits.
  int is_still_terminal_right = is_still_terminal(reader, collected.status, terminal_line, terminal_error);
  if (is_still_terminal_right == 0) {
    is_right = 0;
  }
  if (collected.status == NDJSON_END && is_right != 0) {
    int is_round_trip_right = check_round_trip(collected.values, collected.count);
    if (is_round_trip_right == 0) {
      is_right = 0;
    }
  }
  destroy_values(collected.values, DAMAGED_RECORD_ROOM);
  return is_right;
}

/**
 * Read one damaged copy of the text, and check it as check_copy() does.
 *
 * @param const char *text
 *   The copy, in a block of exactly length bytes.
 * @param size_t length
 *   How many bytes the copy has.
 * @param void *context
 *   Not used.
 *
 * @return int
 *   0 when the copy was read as it should; otherwise 1.
 */
static int read_damaged_copy(const char *text, size_t length, void *context) {
  (void)context;
  size_t line_count = count_lines(text, length);
  FILE *stream = unit_test_open_text(text, length);
  if (stream == NULL) {
    printf("A damaged copy can't be opened.\n");
    return 1;
  }
  struct ndjson_reader *reader = ndjson_reader_create(stream, SIZE_MAX);
  if (reader == NULL) {
    fclose(stream);
    return 1;
  }
  int is_right = check_copy(reader, text, length, line_count);
  ndjson_reader_destroy(reader);
  fclose(stream);
  return (is_right == 0) ? 1 : 0;
}

/**
 * Give the reader every damaged copy of one text, and check each one.
 *
 * @return int
 *   The number of copies that were read wrong, or 1 when the text's length
 *   doesn't match the one it says.
 */
static int check_damaged_copies(void) {
  size_t text_length = strlen(DAMAGED_TEXT);
  if (text_length != DAMAGED_TEXT_LENGTH) {
    return unit_test_report(SUBJECT, 0, "the damaged text has the length it says");
  }
  return unit_test_damaged_texts("the reader, every damaged copy of one text", DAMAGED_TEXT, DAMAGED_TEXT_LENGTH, read_damaged_copy, NULL);
}

/** {@inheritdoc} */
int run_reader_unit_tests(void) {
  size_t text_case_count = sizeof(text_cases) / sizeof(text_cases[0]);
  size_t limit_case_count = sizeof(limit_cases) / sizeof(limit_cases[0]);
  printf("From a file:\n");
  int failures = check_texts(text_cases, text_case_count, unit_test_open_text);
  printf("From a pipe:\n");
  failures += check_texts(text_cases, text_case_count, unit_test_open_pipe);
  printf("With a limit:\n");
  failures += check_texts(limit_cases, limit_case_count, unit_test_open_text);
  failures += check_damaged_copies();
  failures += check_refused_readers();
  failures += check_null_reader();
  failures += check_null_value();
  failures += check_ownership();
  failures += check_lengths();
  failures += check_position();
  failures += check_lost_file();
  failures += check_lost_pipe();
  failures += check_unreadable_streams();
  if (failures > 0) {
    printf("%d checks of the reader failed.\n", failures);
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
