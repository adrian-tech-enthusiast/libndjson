/**
 * For pipe(), write(), close(), fcntl() and fdopen(): plain C has no pipes.
 */
#define _POSIX_C_SOURCE 200809L

#include <fcntl.h>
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
  {SIZE_MAX, "a byte-order mark on the second line", "1\n\xEF\xBB\xBF" "2\n", "1:1", 2, "line 2, column 1: a value is expected here"},
  {SIZE_MAX, "two byte-order marks", "\xEF\xBB\xBF\xEF\xBB\xBF" "1\n", "", 1, "line 1, column 1: a value is expected here"},
  {SIZE_MAX, "a part of a byte-order mark", "\xEF\xBB", "", 1, "line 1, column 1: a value is expected here"},
  {SIZE_MAX, "a part of a byte-order mark before a value", "\xEF\xBB" "1\n", "", 1, "line 1, column 1: a value is expected here"},
  {SIZE_MAX, "an empty line that ends with a CRLF", "1\r\n\r\n2\r\n", "1:1", 2, "line 2: it is empty"},
  {SIZE_MAX, "an empty line between two values", "1\n\n2\n", "1:1", 2, "line 2: it is empty"},
  {SIZE_MAX, "an empty line at the end", "1\n2\n\n", "1:1 2:2", 3, "line 3: it is empty"},
  {SIZE_MAX, "a CR alone on the last line", "1\n\r", "1:1", 2, "line 2: it is empty"},
  {SIZE_MAX, "a line of one CR", "1\n\r\r\n", "1:1", 2, "line 2, column 2: a value is expected here"},
  {SIZE_MAX, "an empty line after a byte-order mark", "\xEF\xBB\xBF\n1\n", "", 1, "line 1: it is empty"},
  {SIZE_MAX, "a zero byte before a value", "1\n@2\n", "1:1", 2, "line 2: it holds a zero byte"},
  {SIZE_MAX, "a zero byte after a value", "1\n2@\n3\n", "1:1", 2, "line 2: it holds a zero byte"},
  {SIZE_MAX, "a zero byte in a string", "\"a@b\"\n", "", 1, "line 1: it holds a zero byte"},
  {SIZE_MAX, "a zero byte alone, and no line break", "@", "", 1, "line 1: it holds a zero byte"},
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
  if ((status != expected_status) || (strcmp(description.text, text_case->expected) != 0)) {
    return 0;
  }

  // Ask again, with a pointer that must be cleared.
  struct json *earlier_value = json_null();
  struct json *value = earlier_value;
  enum ndjson_status later_status = ndjson_read_record(reader, &value);
  json_destroy(earlier_value);
  if ((later_status != status) || (value != NULL)) {
    return 0;
  }
  later_status = ndjson_read_record(reader, NULL);
  const char *error = ndjson_reader_error(reader);
  size_t last_line = ndjson_reader_line(reader);
  return (later_status == status) && (last_line == text_case->last_line) && (strcmp(error, text_case->error) == 0);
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
  struct ndjson_reader *reader = ndjson_reader_create(NULL, 1);
  int failures = unit_test_report("ndjson_reader_create()", (reader == NULL), "the stream is NULL");
  ndjson_reader_destroy(reader);
  reader = ndjson_reader_create(stream, 0);
  failures += unit_test_report("ndjson_reader_create()", (reader == NULL), "the limit is 0");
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
  int is_as_expected = (status == NDJSON_FAILURE) && (value == NULL) && (strcmp(error, "there is no reader") == 0);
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
  int is_as_expected = (status == NDJSON_FAILURE) && (strcmp(error, "there is nowhere to put the value") == 0);
  int failures = unit_test_report(SUBJECT, is_as_expected, "value_out is NULL");
  struct json *value = NULL;
  status = ndjson_read_record(reader, &value);
  is_as_expected = (status == NDJSON_FAILURE) && (value == NULL);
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
  int is_as_expected = (text != NULL) && (strcmp(text, "[1,2]") == 0);
  failures += unit_test_report("ndjson_reader_destroy()", is_as_expected, "a value stays the caller's");
  allocator_free(text);
  json_destroy(value);
  rewind(stream);
  int first_byte = fgetc(stream);
  failures += unit_test_report("ndjson_reader_destroy()", (first_byte == '['), "the file stays open");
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
  rewind(stream);
  struct ndjson_reader *reader = ndjson_reader_create(stream, SIZE_MAX);
  size_t right_count = 0;
  for (size_t length = 0; length <= MAX_STRING_LENGTH; length++) {
    struct json *value = NULL;
    enum ndjson_status status = ndjson_read_record(reader, &value);
    size_t value_length = (status == NDJSON_RECORD) ? strlen(value->value) : SIZE_MAX;
    right_count += (value_length == length);
    json_destroy(value);
  }
  ndjson_reader_destroy(reader);
  fclose(stream);
  return unit_test_report(SUBJECT, (right_count == MAX_STRING_LENGTH + 1), "lines of every length, without their CR");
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
  int is_right = (first_position == 0) && (status == NDJSON_RECORD) && (position == 3);
  return unit_test_report(SUBJECT, is_right, "the file stands at the start of the next line");
}

/**
 * Read a second line that can't be read, after a first one that can.
 *
 * @param struct ndjson_reader *reader
 *   The reader, after its first value.
 * @param enum ndjson_status first_status
 *   Its first answer.
 * @param const char *place
 *   Where the file is lost, for the names of the checks.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_lost_line(struct ndjson_reader *reader, enum ndjson_status first_status, const char *place) {
  struct json *value = NULL;
  enum ndjson_status status = ndjson_read_record(reader, &value);
  const char *error = ndjson_reader_error(reader);
  int is_as_expected = (first_status == NDJSON_RECORD) && (status == NDJSON_FAILURE) && (value == NULL);
  char name[MAX_NAME_LENGTH];
  snprintf(name, sizeof(name), "the file can't be read %s", place);
  int failures = unit_test_report(SUBJECT, is_as_expected, name);
  int is_reason_right = (strcmp(error, "line 2: the file can't be read") == 0);
  snprintf(name, sizeof(name), "the reason when the file can't be read %s", place);
  failures += unit_test_report(SUBJECT, is_reason_right, name);
  return failures;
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
  int failures = check_lost_line(reader, first_status, "between two lines");
  ndjson_reader_destroy(reader);
  fclose(lost_stream);
  return failures;
}

/**
 * Open a pipe that gives a text and stays open after it. A read that would have to
 * wait for more fails.
 *
 * @param const char *text
 *   The text. It is shorter than what a pipe holds, so writing it doesn't wait.
 * @param size_t length
 *   The length of the text.
 * @param int *writing_end
 *   Receives the end to write to. The caller closes it after the stream.
 *
 * @return FILE*
 *   The end to read from; NULL when it can't be made, and nothing is left open.
 */
static FILE *open_unfinished_pipe(const char *text, size_t length, int *writing_end) {
  int ends[2];
  if (pipe(ends) != 0) {
    return NULL;
  }
  ssize_t written_length = write(ends[1], text, length);
  int status = fcntl(ends[0], F_SETFL, O_NONBLOCK);
  int is_ready = (written_length == (ssize_t)length) && (status == 0);
  FILE *stream = (is_ready != 0) ? fdopen(ends[0], "r") : NULL;
  if (stream == NULL) {
    close(ends[0]);
    close(ends[1]);
    return NULL;
  }
  *writing_end = ends[1];
  return stream;
}

/**
 * Lose a pipe inside a line.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_lost_pipe(void) {
  int writing_end = -1;
  FILE *stream = open_unfinished_pipe("1\n2", 3, &writing_end);
  if (stream == NULL) {
    return unit_test_report(SUBJECT, 0, "a pipe can't be made");
  }
  struct ndjson_reader *reader = ndjson_reader_create(stream, SIZE_MAX);
  struct json *value = NULL;
  enum ndjson_status first_status = ndjson_read_record(reader, &value);
  json_destroy(value);
  int failures = check_lost_line(reader, first_status, "inside a line");
  ndjson_reader_destroy(reader);
  fclose(stream);
  close(writing_end);
  return failures;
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
  failures += check_refused_readers();
  failures += check_null_reader();
  failures += check_null_value();
  failures += check_ownership();
  failures += check_lengths();
  failures += check_position();
  failures += check_lost_file();
  failures += check_lost_pipe();
  if (failures > 0) {
    printf("%d checks of the reader failed.\n", failures);
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
