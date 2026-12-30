/*
  +----------------------------------------------------------------------+
  | Copyright 2026 Adrián Morelos                                        |
  +----------------------------------------------------------------------+
  | This source file is subject to the Apache License 2.0 that is        |
  | bundled with this package in the file LICENSE, and is available      |
  | through the World Wide Web at                                        |
  | <https://www.apache.org/licenses/LICENSE-2.0>.                       |
  |                                                                      |
  | SPDX-License-Identifier: Apache-2.0                                  |
  +----------------------------------------------------------------------+
  | Author: Adrián Morelos <https://github.com/adrian-tech-enthusiast>   |
  +----------------------------------------------------------------------+
*/

/**
 * @file reader_unit_tests.c
 * @brief The tests of the reader: what each text gives, and what each function does.
 */

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <allocator.h>
#include <filehelper.h>
#include <test.h>
#include "../include/ndjson.h"
#include "answers.h"
#include "reader_unit_tests.h"

/**
 * The room for a text of the tables.
 */
#define TEXT_SIZE 64

/**
 * The letters of the longest string that is read: more than twice the room for the first bytes
 * of a line, so that some lines fill their room to the last byte.
 */
#define MOST_LETTERS 600

/**
 * The bytes of the longest line that a pipe holds for unit_test_open_pipe(), with its LF.
 */
#define LONG_LINE_SIZE 4096

/**
 * The bytes that a stream reads at once while it gives this line.
 */
#define SMALL_BUFFER_SIZE 100

/**
 * The bytes of the text that is read in another language.
 */
#define LANGUAGE_TEXT_SIZE 2000

/**
 * The most bytes that a line of this text may take.
 */
#define LANGUAGE_LIMIT 1000

/**
 * Opens a stream that gives a text.
 *
 * @param const char *text
 *   The text.
 * @param size_t length
 *   How many bytes it has.
 *
 * @return FILE*
 *   The stream, which the caller closes; NULL when it can't be opened.
 */
typedef FILE* (*open_text_function)(const char *text, size_t length);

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
   * The values before the end or the refusal, as answers_add_value() writes them.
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
 * Read a text of the tables to its last answer.
 *
 * @param const char *subject
 *   Where the text is read from.
 * @param const struct text_case *test
 *   The text, and what it gives.
 * @param open_text_function open_text
 *   Opens the stream to read from.
 *
 * @return int
 *   The number of checks that failed: 0 or 1.
 */
static int check_text(const char *subject, const struct text_case *test, open_text_function open_text) {
  char bytes[TEXT_SIZE];
  size_t length = strlen(test->text);
  for (size_t i = 0; i < length; i++) {
    bytes[i] = (test->text[i] == '@') ? '\0' : test->text[i];
  }
  struct answers expected = {.last_status = (test->error[0] == '\0') ? NDJSON_END : NDJSON_FAILURE, .last_line = test->last_line};
  (void)snprintf(expected.values, sizeof(expected.values), "%s", test->expected); // The room is enough for each text of the tables.
  (void)snprintf(expected.reason, sizeof(expected.reason), "%s", test->error); // It is as large as the library's own.
  FILE *stream = open_text(bytes, length);
  struct ndjson_reader *reader = ndjson_reader_create(stream, test->max_line_size);
  struct answers actual;
  answers_read(reader, &actual);
  int wrong_count = answers_compare(&actual, &expected);
  wrong_count += answers_ask_again(reader, &actual);
  ndjson_reader_destroy(reader);
  wrong_count += (file_close(stream) != 0);
  return unit_test_report(subject, wrong_count == 0, test->name);
}

/**
 * Read each text of the tables.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_texts(void) {
  int failure_count = 0;
  for (size_t i = 0; i < sizeof(text_cases) / sizeof(text_cases[0]); i++) {
    failure_count += check_text("a file", &text_cases[i], unit_test_open_text);
    failure_count += check_text("a pipe", &text_cases[i], unit_test_open_pipe);
  }
  for (size_t i = 0; i < sizeof(limit_cases) / sizeof(limit_cases[0]); i++) {
    failure_count += check_text("a file, and a limit", &limit_cases[i], unit_test_open_text);
    failure_count += check_text("a pipe, and a limit", &limit_cases[i], unit_test_open_pipe);
  }
  return failure_count;
}

/**
 * Check the arguments that ndjson_reader_create() refuses.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_refused_readers(void) {
  errno = 0;
  struct ndjson_reader *reader = ndjson_reader_create(NULL, 1);
  int failure_count = unit_test_report("ndjson_reader_create()", reader == NULL && errno == EINVAL, "the stream is NULL");
  ndjson_reader_destroy(reader);
  errno = 0;
  reader = ndjson_reader_create(stdin, 0);
  failure_count += unit_test_report("ndjson_reader_create()", reader == NULL && errno == EINVAL, "the limit is 0");
  ndjson_reader_destroy(reader);
  return failure_count;
}

/**
 * Ask without a reader.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_missing_reader(void) {
  static const struct answers expected = {.last_status = NDJSON_FAILURE, .last_line = 0, .reason = "there is no reader"};
  struct answers actual;
  answers_read(NULL, &actual);
  int wrong_count = answers_compare(&actual, &expected);
  wrong_count += answers_ask_again(NULL, &actual);
  ndjson_reader_destroy(NULL);
  return unit_test_report("the functions of a reader", wrong_count == 0, "the reader is NULL");
}

/**
 * Read with nowhere to put the value. That is a refusal like any other, so it stays.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_missing_place(void) {
  static const struct answers expected = {.last_status = NDJSON_FAILURE, .last_line = 0, .reason = "there is nowhere to put the value"};
  FILE *stream = unit_test_open_text("1\n2\n", 4);
  struct ndjson_reader *reader = ndjson_reader_create(stream, SIZE_MAX);
  enum ndjson_status status = ndjson_read_record(reader, NULL);
  int failure_count = unit_test_report("ndjson_read_record()", status == NDJSON_FAILURE, "value_out is NULL");
  struct answers later;
  answers_read(reader, &later);
  int wrong_count = answers_compare(&later, &expected);
  ndjson_reader_destroy(reader);
  wrong_count += (file_close(stream) != 0);
  return failure_count + unit_test_report("ndjson_read_record()", wrong_count == 0, "a call after value_out was NULL");
}

/**
 * Check what a reader takes from its file: the lines that it was asked for, and nothing behind
 * them.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_position(void) {
  FILE *stream = unit_test_open_text("1\r\n[2]\n", 7);
  if (stream == NULL) {
    return unit_test_report("unit_test_open_text()", 0, "a temporary file can't be made");
  }
  struct ndjson_reader *reader = ndjson_reader_create(stream, SIZE_MAX);
  long first_position = ftell(stream);
  size_t first_line = ndjson_reader_line(reader);
  int failure_count = unit_test_report("ndjson_reader_create()", first_position == 0 && first_line == 0, "nothing is read yet");
  struct json *value = NULL;
  enum ndjson_status status = ndjson_read_record(reader, &value);
  long position = ftell(stream);
  json_destroy(value);
  ndjson_reader_destroy(reader);
  int close_status = file_close(stream);
  return failure_count + unit_test_report("ndjson_read_record()", status == NDJSON_RECORD && position == 3 && close_status == 0, "the file stands at the start of the next line");
}

/**
 * Check what is left when the reader is gone: its value and its file.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_ownership(void) {
  FILE *stream = unit_test_open_text("[1,2]\n3\n", 8);
  struct ndjson_reader *reader = ndjson_reader_create(stream, SIZE_MAX);
  struct json *value = NULL;
  (void)ndjson_read_record(reader, &value); // The text of the value says whether it was read.
  ndjson_reader_destroy(reader);
  char *text = json_encode(value);
  int is_value_there = text != NULL && strcmp(text, "[1,2]") == 0;
  int failure_count = unit_test_report("ndjson_reader_destroy()", is_value_there, "a value stays the caller's");
  allocator_free(text);
  json_destroy(value);
  int next_byte = (stream == NULL) ? EOF : fgetc(stream);
  int close_status = file_close(stream);
  return failure_count + unit_test_report("ndjson_reader_destroy()", next_byte == '3' && close_status == 0, "the file stays open");
}

/**
 * Write strings of every length from 0 on, one on each line, each with a CRLF.
 *
 * @param FILE *stream
 *   Where they go.
 */
static void write_strings(FILE *stream) {
  char letters[MOST_LETTERS + 1];
  memset(letters, 'a', MOST_LETTERS);
  letters[MOST_LETTERS] = '\0';
  for (int length = 0; length <= MOST_LETTERS; length++) {
    (void)fprintf(stream, "\"%.*s\"\r\n", length, letters); // The reader misses what isn't written.
  }
}

/**
 * Read the next value, and tell whether it is a string of a length.
 *
 * @param struct ndjson_reader *reader
 *   The reader.
 * @param size_t length
 *   The length.
 *
 * @return int
 *   1 when it is; otherwise 0.
 */
static int is_next_string(struct ndjson_reader *reader, size_t length) {
  struct json *value = NULL;
  enum ndjson_status status = ndjson_read_record(reader, &value);
  const char *string = json_node_to_text(value);
  int is_right = status == NDJSON_RECORD && string != NULL && strlen(string) == length;
  json_destroy(value);
  return is_right;
}

/**
 * Read lines of every length around the room that a line gets.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_lengths(void) {
  FILE *stream = unit_test_open_text("", 0);
  if (stream == NULL) {
    return unit_test_report("unit_test_open_text()", 0, "a temporary file can't be made");
  }
  write_strings(stream);
  int seek_status = fseek(stream, 0, SEEK_SET);
  struct ndjson_reader *reader = ndjson_reader_create(stream, SIZE_MAX);
  size_t right_count = 0;
  for (size_t length = 0; length <= MOST_LETTERS; length++) {
    right_count += is_next_string(reader, length) ? 1 : 0;
  }
  ndjson_reader_destroy(reader);
  int close_status = file_close(stream);
  int is_right = seek_status == 0 && right_count == MOST_LETTERS + 1 && close_status == 0;
  return unit_test_report("ndjson_read_record()", is_right, "lines of every length, without their CR");
}

/**
 * Read a line that is longer than the buffer of its stream, so that it comes in several reads. It
 * has as many bytes as its limit allows.
 *
 * @param const char *subject
 *   Where the line is read from.
 * @param open_text_function open_text
 *   Opens the stream to read from.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_long_line(const char *subject, open_text_function open_text) {
  char line[LONG_LINE_SIZE];
  memset(line, 'a', sizeof(line));
  line[0] = '"';
  line[LONG_LINE_SIZE - 2] = '"';
  line[LONG_LINE_SIZE - 1] = '\n';
  FILE *stream = open_text(line, sizeof(line));
  char buffer[SMALL_BUFFER_SIZE];
  int is_ready = stream != NULL && setvbuf(stream, buffer, _IOFBF, sizeof(buffer)) == 0;
  struct ndjson_reader *reader = ndjson_reader_create(stream, LONG_LINE_SIZE - 1);
  int is_right = is_next_string(reader, LONG_LINE_SIZE - 3);
  ndjson_reader_destroy(reader);
  int close_status = file_close(stream);
  return unit_test_report(subject, is_ready != 0 && is_right != 0 && close_status == 0, "a line that comes in several reads");
}

/**
 * Read in Spanish, which writes 2.5 as 2,5 and 1000 as 1.000. A file and a reason have neither.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_other_language(void) {
  static const char first_line[] = "[2.5,-0.125]\n";
  static const struct answers expected = {.values = "1:[2.5,-0.125]", .last_status = NDJSON_FAILURE, .last_line = 2, .reason = "line 2: it is longer than 1000 bytes"};
  char text[LANGUAGE_TEXT_SIZE];
  memset(text, '1', sizeof(text));
  memcpy(text, first_line, sizeof(first_line) - 1);
  int failure_count = unit_test_enter_language("es_ES.utf8", "0,5");
  FILE *stream = unit_test_open_text(text, sizeof(text));
  struct ndjson_reader *reader = ndjson_reader_create(stream, LANGUAGE_LIMIT);
  struct answers actual;
  answers_read(reader, &actual);
  int wrong_count = answers_compare(&actual, &expected);
  ndjson_reader_destroy(reader);
  wrong_count += (file_close(stream) != 0);
  unit_test_leave_language();
  return failure_count + unit_test_report("ndjson_read_record()", wrong_count == 0, "the numbers of a file and of a reason, in Spanish");
}

/** {@inheritdoc} */
int run_reader_unit_tests(void) {
  int failure_count = check_texts();
  failure_count += check_refused_readers();
  failure_count += check_missing_reader();
  failure_count += check_missing_place();
  failure_count += check_position();
  failure_count += check_ownership();
  failure_count += check_lengths();
  failure_count += check_long_line("a file", unit_test_open_text);
  failure_count += check_long_line("a pipe", unit_test_open_pipe);
  failure_count += check_other_language();
  return (failure_count == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
