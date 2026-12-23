/**
 * For pipe(), write(), close() and fdopen(): plain C has no pipes.
 */
#define _POSIX_C_SOURCE 200809L

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "../src/reader.h"
#include "allocation_wrapper.h"
#include "description.h"
#include "reader_unit_tests.h"
#include "report.h"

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
 * The numbers in the long line: enough for the line to grow while it is read.
 */
#define LONG_LINE_COUNT 300

/**
 * The allocations while the long line is read: the reader, its block, two for
 * the line, and the value.
 */
#define LONG_LINE_ALLOCATION_COUNT 5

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
 * The sizes of the blocks that each text is read in. The small ones end a block
 * at every place of a line; the last one is the size that programs get.
 */
static const size_t block_sizes[] = {1, 2, 3, 7, 16384};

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
  {SIZE_MAX, "an empty line that ends with a CRLF", "1\r\n\r\n2\r\n", "1:1", 2, "line 2: it is empty"},
  {SIZE_MAX, "an empty line between two values", "1\n\n2\n", "1:1", 2, "line 2: it is empty"},
  {SIZE_MAX, "an empty line at the end", "1\n2\n\n", "1:1 2:2", 3, "line 3: it is empty"},
  {SIZE_MAX, "a CR alone on the last line", "1\n\r", "1:1", 2, "line 2: it is empty"},
  {SIZE_MAX, "a line of one CR", "1\n\r\r\n", "1:1", 2, "line 2: it can't be read as one JSON value"},
  {SIZE_MAX, "an empty line after a byte-order mark", "\xEF\xBB\xBF\n1\n", "", 1, "line 1: it is empty"},
  {SIZE_MAX, "a zero byte before a value", "1\n@2\n", "1:1", 2, "line 2: it holds a zero byte"},
  {SIZE_MAX, "a zero byte after a value", "1\n2@\n3\n", "1:1", 2, "line 2: it holds a zero byte"},
  {SIZE_MAX, "a zero byte in a string", "\"a@b\"\n", "", 1, "line 1: it holds a zero byte"},
  {SIZE_MAX, "a zero byte alone, and no line break", "@", "", 1, "line 1: it holds a zero byte"},
  {SIZE_MAX, "a line of spaces", "1\n  \n", "1:1", 2, "line 2: it can't be read as one JSON value"},
  {SIZE_MAX, "two values on one line", "1\n2 3\n4\n", "1:1", 2, "line 2: it can't be read as one JSON value"},
  {SIZE_MAX, "two objects without a space", "{}{}\n", "", 1, "line 1: it can't be read as one JSON value"},
  {SIZE_MAX, "a value on two lines", "[1,\n2]\n", "", 1, "line 1: it can't be read as one JSON value"},
  {SIZE_MAX, "a last line that was cut short", "[1]\n[2,", "1:[1]", 2, "line 2: it can't be read as one JSON value"},
  {SIZE_MAX, "a word that isn't JSON", "true\nyes\n", "1:true", 2, "line 2: it can't be read as one JSON value"},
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
  {4, "spaces count", "1  \n 12 \n", "1:1 2:12", 2, ""},
  {1, "a limit of one byte", "1\n2\r\n3", "1:1 2:2 3:3", 3, ""},
  {4, "one byte more, and an LF", "12345\n", "", 1, "line 1: it is longer than 4 bytes"},
  {4, "one byte more, and a CRLF", "12345\r\n", "", 1, "line 1: it is longer than 4 bytes"},
  {4, "one byte more, and no line break", "12345", "", 1, "line 1: it is longer than 4 bytes"},
  {4, "two CRs after the limit", "1234\r\r\n", "", 1, "line 1: it is longer than 4 bytes"},
  {4, "one byte more on the second line", "1\n12345\n2\n", "1:1", 2, "line 2: it is longer than 4 bytes"},
  {4, "many bytes more", "1\n[1,2,3,4,5,6,7,8,9]\n2\n", "1:1", 2, "line 2: it is longer than 4 bytes"},
};

/**
 * Open a temporary file that holds a text.
 *
 * @param const char *text
 *   The text.
 * @param size_t length
 *   The length of the text.
 *
 * @return FILE*
 *   The file, at its start; NULL when it can't be made.
 */
static FILE *open_file(const char *text, size_t length) {
  FILE *stream = tmpfile();
  if (stream == NULL) {
    return NULL;
  }
  size_t written_length = fwrite(text, 1, length, stream);
  rewind(stream);
  if (written_length != length) {
    fclose(stream);
    return NULL;
  }
  return stream;
}

/**
 * Open a pipe that gives a text, and that can't go back.
 *
 * @param const char *text
 *   The text. It is shorter than what a pipe holds, so writing it doesn't wait.
 * @param size_t length
 *   The length of the text.
 *
 * @return FILE*
 *   The end to read from; NULL when it can't be made.
 */
static FILE *open_pipe(const char *text, size_t length) {
  int ends[2];
  if (pipe(ends) != 0) {
    return NULL;
  }
  ssize_t written_length = write(ends[1], text, length);
  close(ends[1]);
  FILE *stream = fdopen(ends[0], "r");
  if (stream == NULL) {
    close(ends[0]);
    return NULL;
  }
  if (written_length != (ssize_t)length) {
    fclose(stream);
    return NULL;
  }
  return stream;
}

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
 * Read a text in blocks of each size.
 *
 * @param const struct text_case *text_case
 *   The text, and what it gives.
 * @param text_opener open_text
 *   Opens the stream to read from.
 *
 * @return int
 *   1 when every size gives what is expected; otherwise 0.
 */
static int gives_values_in_blocks(const struct text_case *text_case, text_opener open_text) {
  char text[MAX_TEXT_LENGTH];
  size_t length = strlen(text_case->text);
  for (size_t i = 0; i < length; i++) {
    text[i] = (text_case->text[i] == '@') ? '\0' : text_case->text[i];
  }
  size_t size_count = sizeof(block_sizes) / sizeof(block_sizes[0]);
  int is_as_expected = 1;
  for (size_t i = 0; i < size_count; i++) {
    FILE *stream = open_text(text, length);
    if (stream == NULL) {
      printf("The text can't be opened.\n");
      return 0;
    }
    struct ndjson_reader *reader = ndjson_reader_create_with_block(stream, text_case->max_line_size, block_sizes[i]);
    if (gives_values(reader, text_case) == 0) {
      const char *error = ndjson_reader_error(reader);
      printf("Wrong in blocks of %zu bytes; the reason given is \"%s\".\n", block_sizes[i], error);
      is_as_expected = 0;
    }
    ndjson_reader_destroy(reader);
    fclose(stream);
  }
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
    int is_as_expected = gives_values_in_blocks(&cases[i], open_text);
    failures += report_check(SUBJECT, is_as_expected, cases[i].name);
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
  FILE *stream = open_file("1\n", 2);
  if (stream == NULL) {
    return report_check(SUBJECT, 0, "a temporary file can't be made");
  }
  struct ndjson_reader *reader = ndjson_reader_create(NULL, 1);
  int failures = report_check("ndjson_reader_create()", (reader == NULL), "the stream is NULL");
  ndjson_reader_destroy(reader);
  reader = ndjson_reader_create(stream, 0);
  failures += report_check("ndjson_reader_create()", (reader == NULL), "the limit is 0");
  ndjson_reader_destroy(reader);
  reader = ndjson_reader_create_with_block(stream, 1, 0);
  failures += report_check("ndjson_reader_create()", (reader == NULL), "the block has no bytes");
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
  int failures = report_check(SUBJECT, is_as_expected, "the reader is NULL");
  failures += report_check("ndjson_reader_line()", (line == 0), "the reader is NULL");
  return failures;
}

/**
 * Read with nowhere to put the value.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_null_value(void) {
  FILE *stream = open_file("1\n2\n", 4);
  if (stream == NULL) {
    return report_check(SUBJECT, 0, "a temporary file can't be made");
  }
  struct ndjson_reader *reader = ndjson_reader_create(stream, SIZE_MAX);
  enum ndjson_status status = ndjson_read_record(reader, NULL);
  const char *error = ndjson_reader_error(reader);
  int is_as_expected = (status == NDJSON_FAILURE) && (strcmp(error, "there is nowhere to put the value") == 0);
  int failures = report_check(SUBJECT, is_as_expected, "value_out is NULL");
  struct json *value = NULL;
  status = ndjson_read_record(reader, &value);
  is_as_expected = (status == NDJSON_FAILURE) && (value == NULL);
  failures += report_check(SUBJECT, is_as_expected, "a call after value_out was NULL");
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
  FILE *stream = open_file("[1,2]\n3\n", 8);
  if (stream == NULL) {
    return report_check(SUBJECT, 0, "a temporary file can't be made");
  }
  struct ndjson_reader *reader = ndjson_reader_create(stream, SIZE_MAX);
  size_t first_line = ndjson_reader_line(reader);
  int failures = report_check("ndjson_reader_line()", (first_line == 0), "no line was read yet");
  struct json *value = NULL;
  enum ndjson_status status = ndjson_read_record(reader, &value);
  failures += report_check(SUBJECT, (status == NDJSON_RECORD), "the first value is read");
  ndjson_reader_destroy(reader);
  char *text = (value == NULL) ? NULL : json_encode(value);
  int is_as_expected = (text != NULL) && (strcmp(text, "[1,2]") == 0);
  failures += report_check("ndjson_reader_destroy()", is_as_expected, "a value stays the caller's");
  free(text);
  json_destroy(value);
  rewind(stream);
  int first_byte = fgetc(stream);
  failures += report_check("ndjson_reader_destroy()", (first_byte == '['), "the file stays open");
  fclose(stream);
  return failures;
}

/**
 * Lose a file after its first value.
 *
 * @param const char *text
 *   The text of the file. Its first block, of three bytes, holds the first line.
 * @param const char *place
 *   Where the file is lost, for the names of the checks.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_lost_file(const char *text, const char *place) {
  size_t length = strlen(text);
  FILE *stream = open_file(text, length);
  if (stream == NULL) {
    return report_check(SUBJECT, 0, "a temporary file can't be made");
  }
  struct ndjson_reader *reader = ndjson_reader_create_with_block(stream, SIZE_MAX, 1);
  struct json *value = NULL;
  enum ndjson_status first_status = ndjson_read_record(reader, &value);
  json_destroy(value);
  // From here on the file can only be written, so each read fails.
  FILE *lost_stream = freopen(NULL, "a", stream);
  if (lost_stream == NULL) {
    ndjson_reader_destroy(reader);
    return report_check(SUBJECT, 0, "the file can't be opened again");
  }
  enum ndjson_status status = ndjson_read_record(reader, &value);
  const char *error = ndjson_reader_error(reader);
  int is_as_expected = (first_status == NDJSON_RECORD) && (status == NDJSON_FAILURE) && (value == NULL);
  char name[MAX_NAME_LENGTH];
  snprintf(name, sizeof(name), "the file can't be read %s", place);
  int failures = report_check(SUBJECT, is_as_expected, name);
  int is_reason_right = (strcmp(error, "line 2: the file can't be read") == 0);
  snprintf(name, sizeof(name), "the reason when the file can't be read %s", place);
  failures += report_check(SUBJECT, is_reason_right, name);
  ndjson_reader_destroy(reader);
  fclose(lost_stream);
  return failures;
}

/**
 * Lose a file in the two places where it can happen. After a whole line, a file
 * that was cut short looks like one that ends there.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_read_error(void) {
  int failures = check_lost_file("1\n2\n3\n", "inside a line");
  failures += check_lost_file("10\n2\n", "between two lines");
  return failures;
}

/**
 * Give the reason that is expected when an allocation of the long line fails.
 *
 * @param int call_number
 *   The allocation, from 1.
 *
 * @return const char*
 *   The reason.
 */
static const char *expect_reason(int call_number) {
  // The first two are the reader's own, and give no reader.
  if (call_number <= 2) {
    return "there is no reader";
  }
  // libjson doesn't say why it gives no value.
  if (call_number == LONG_LINE_ALLOCATION_COUNT) {
    return "line 1: it can't be read as one JSON value";
  }
  return "line 1: there is no memory left for the line";
}

/**
 * Read the long line while each allocation fails in turn.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_failed_allocations(void) {
  FILE *stream = tmpfile();
  if (stream == NULL) {
    return report_check(SUBJECT, 0, "a temporary file can't be made");
  }
  fputs("[0", stream);
  for (int i = 1; i < LONG_LINE_COUNT; i++) {
    fprintf(stream, ",%d", i % 10);
  }
  fputs("]\n", stream);
  int failures = 0;
  // The last round has one more than there are, so that nothing fails in it.
  for (int call_number = 1; call_number <= LONG_LINE_ALLOCATION_COUNT + 1; call_number++) {
    rewind(stream);
    allocation_wrapper_fail_call(call_number);
    struct ndjson_reader *reader = ndjson_reader_create(stream, SIZE_MAX);
    struct json *value = NULL;
    enum ndjson_status status = ndjson_read_record(reader, &value);
    allocation_wrapper_fail_call(0);
    const char *error = ndjson_reader_error(reader);
    char name[MAX_NAME_LENGTH];
    snprintf(name, sizeof(name), "allocation %d of %d fails", call_number, LONG_LINE_ALLOCATION_COUNT);
    if (call_number <= LONG_LINE_ALLOCATION_COUNT) {
      const char *expected_error = expect_reason(call_number);
      int is_as_expected = (status == NDJSON_FAILURE) && (value == NULL) && (strcmp(error, expected_error) == 0);
      failures += report_check(SUBJECT, is_as_expected, name);
    } else {
      failures += report_check(SUBJECT, (status == NDJSON_RECORD), "every allocation was failed once");
    }
    json_destroy(value);
    ndjson_reader_destroy(reader);
  }
  fclose(stream);
  return failures;
}

/** {@inheritdoc} */
int run_reader_unit_tests(void) {
  size_t text_case_count = sizeof(text_cases) / sizeof(text_cases[0]);
  size_t limit_case_count = sizeof(limit_cases) / sizeof(limit_cases[0]);
  printf("From a file:\n");
  int failures = check_texts(text_cases, text_case_count, open_file);
  printf("From a pipe:\n");
  failures += check_texts(text_cases, text_case_count, open_pipe);
  printf("With a limit:\n");
  failures += check_texts(limit_cases, limit_case_count, open_file);
  failures += check_refused_readers();
  failures += check_null_reader();
  failures += check_null_value();
  failures += check_ownership();
  failures += check_read_error();
  failures += check_failed_allocations();
  if (failures > 0) {
    printf("%d checks of the reader failed.\n", failures);
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
