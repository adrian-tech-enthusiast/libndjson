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
 * @file read_all_unit_tests.c
 * @brief The tests of ndjson_read_all(): what each text gives, and what the function of the caller
 *   gets and may do.
 */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include <file_stream.h>
#include <json.h>
#include <test.h>
#include <test_files.h>
#include <test_surroundings.h>
#include "../include/ndjson.h"
#include "answers.h"
#include "read_all_unit_tests.h"

/**
 * The function that these tests check.
 */
#define SUBJECT "ndjson_read_all()"

/**
 * The room for a text of the tables.
 */
#define TEXT_SIZE 64

/**
 * The room for the name of a check.
 */
#define NAME_SIZE 48

/**
 * The letters of the longest string that is read: more than twice the room for the first bytes
 * of a line, so that some lines fill their room to the last byte.
 */
#define MOST_LETTERS 600

/**
 * The bytes of the longest line that a pipe holds for unit_test_open_pipe_bytes(), with its LF.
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
 * The bytes of an array with a level too many, with its LF.
 */
#define DEEP_LINE_SIZE (2 * (JSON_MAX_DEPTH + 1) + 1)

/**
 * A function for the values, and what ndjson_read_all() gives with it for three lines.
 */
struct visit_case {

  /**
   * What the function does.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * The function. Its context is a size_t, in which it counts its calls.
   *
   * @var ndjson_visit_function visit.
   */
  ndjson_visit_function visit;

  /**
   * How many values it gets.
   *
   * @var size_t call_count.
   */
  size_t call_count;

  /**
   * The sentence of the refusal; empty when it takes all three.
   *
   * @var const char *text.
   */
  const char *text;
};

/**
 * The strings that a file has to give, one on each line.
 */
struct string_lengths {

  /**
   * The length of the next one. Each is one longer than the one before.
   *
   * @var size_t next_length.
   */
  size_t next_length;

  /**
   * How many had the right length.
   *
   * @var size_t right_count.
   */
  size_t right_count;
};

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
 * An NDJSON text, and what ndjson_read_all() gives for it.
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
   * The line that is refused, or the line of the last value when none is.
   *
   * @var size_t last_line.
   */
  size_t last_line;

  /**
   * The sentence of the refusal; empty when the text is read to its end.
   *
   * @var const char *error.
   */
  const char *error;
};

/**
 * The texts, which hold every rule of the format.
 */
static const struct text_case text_cases[] = {
  {NDJSON_NO_LIMIT, "LF", "{\"id\": 7}\n[1, 2]\n", "1:{\"id\":7} 2:[1,2]", 2, ""},
  {NDJSON_NO_LIMIT, "CRLF", "{\"id\": 7}\r\n[1, 2]\r\n", "1:{\"id\":7} 2:[1,2]", 2, ""},
  {NDJSON_NO_LIMIT, "LF and CRLF in one file", "1\r\n2\n3\r\n", "1:1 2:2 3:3", 3, ""},
  {NDJSON_NO_LIMIT, "no line break at the end", "1\n[2]", "1:1 2:[2]", 2, ""},
  {NDJSON_NO_LIMIT, "a CR as the last byte", "1\n2\r", "1:1 2:2", 2, ""},
  {NDJSON_NO_LIMIT, "an empty file", "", "", 0, ""},
  {NDJSON_NO_LIMIT, "each type that has no parts", "\"a b\"\n-2.5\ntrue\nfalse\nnull\n", "1:\"a b\" 2:-2.5 3:true 4:false 5:null", 5, ""},
  {NDJSON_NO_LIMIT, "empty values", "{}\n[]\n\"\"\n", "1:{} 2:[] 3:\"\"", 3, ""},
  {NDJSON_NO_LIMIT, "values inside one another", "{\"a\":[{\"b\":[]},null]}\n", "1:{\"a\":[{\"b\":[]},null]}", 1, ""},
  {NDJSON_NO_LIMIT, "spaces and tabs around a value", " \t[ 1 , 2 ] \t\r\n", "1:[1,2]", 1, ""},
  {NDJSON_NO_LIMIT, "letters above 127", "\"caf\xC3\xA9 \xE2\x82\xAC\"\n", "1:\"caf\xC3\xA9 \xE2\x82\xAC\"", 1, ""},
  {NDJSON_NO_LIMIT, "a byte-order mark alone", "\xEF\xBB\xBF", "", 0, ""},
  {NDJSON_NO_LIMIT, "a byte-order mark before a value", "\xEF\xBB\xBF" "1\n2\n", "1:1 2:2", 2, ""},

  {NDJSON_NO_LIMIT, "an empty line alone", "\n", "", 1, "line 1: it is empty"},
  {NDJSON_NO_LIMIT, "a CR after a byte-order mark", "\xEF\xBB\xBF\r", "", 1, "line 1: it is empty"},
  {NDJSON_NO_LIMIT, "a byte-order mark on the second line", "1\n\xEF\xBB\xBF" "2\n", "1:1", 2, "line 2, column 1: a byte order mark stands before the JSON text"},
  {NDJSON_NO_LIMIT, "two byte-order marks", "\xEF\xBB\xBF\xEF\xBB\xBF" "1\n", "", 1, "line 1, column 1: a byte order mark stands before the JSON text"},
  {NDJSON_NO_LIMIT, "a part of a byte-order mark", "\xEF\xBB", "", 1, "line 1, column 1: a value is expected here"},
  {NDJSON_NO_LIMIT, "a part of a byte-order mark before a value", "\xEF\xBB" "1\n", "", 1, "line 1, column 1: a value is expected here"},
  {NDJSON_NO_LIMIT, "an empty line that ends with a CRLF", "1\r\n\r\n2\r\n", "1:1", 2, "line 2: it is empty"},
  {NDJSON_NO_LIMIT, "an empty line between two values", "1\n\n2\n", "1:1", 2, "line 2: it is empty"},
  {NDJSON_NO_LIMIT, "an empty line at the end", "1\n2\n\n", "1:1 2:2", 3, "line 3: it is empty"},
  {NDJSON_NO_LIMIT, "a CR alone on the last line", "1\n\r", "1:1", 2, "line 2: it is empty"},
  {NDJSON_NO_LIMIT, "a line of one CR", "1\n\r\r\n", "1:1", 2, "line 2, column 2: a value is expected here"},
  {NDJSON_NO_LIMIT, "an empty line after a byte-order mark", "\xEF\xBB\xBF\n1\n", "", 1, "line 1: it is empty"},
  {NDJSON_NO_LIMIT, "a zero byte before a value", "1\n@2\n", "1:1", 2, "line 2, column 1: JSON has no zero byte"},
  {NDJSON_NO_LIMIT, "a zero byte after a value", "1\n2@\n3\n", "1:1", 2, "line 2, column 2: JSON has no zero byte"},
  {NDJSON_NO_LIMIT, "a zero byte in a string", "\"a@b\"\n", "", 1, "line 1, column 3: JSON has no zero byte"},
  {NDJSON_NO_LIMIT, "a zero byte after a byte-order mark", "\xEF\xBB\xBF" "[1,@2]\n", "", 1, "line 1, column 4: JSON has no zero byte"},
  {NDJSON_NO_LIMIT, "two zero bytes behind something that isn't JSON", "yes@@\n", "", 1, "line 1, column 4: JSON has no zero byte"},
  {NDJSON_NO_LIMIT, "a zero byte alone, and no line break", "@", "", 1, "line 1, column 1: JSON has no zero byte"},
  {NDJSON_NO_LIMIT, "a line of spaces", "1\n  \n", "1:1", 2, "line 2, column 3: a value is expected here"},
  {NDJSON_NO_LIMIT, "two values on one line", "1\n2 3\n4\n", "1:1", 2, "line 2, column 3: nothing may follow the value"},
  {NDJSON_NO_LIMIT, "two objects without a space", "{}{}\n", "", 1, "line 1, column 3: nothing may follow the value"},
  {NDJSON_NO_LIMIT, "a value on two lines", "[1,\n2]\n", "", 1, "line 1, column 4: a value is expected here"},
  {NDJSON_NO_LIMIT, "a last line that was cut short", "[1]\n[2,", "1:[1]", 2, "line 2, column 4: a value is expected here"},
  {NDJSON_NO_LIMIT, "a missing comma behind a byte-order mark", "\xEF\xBB\xBF" "[1 2]\n", "", 1, "line 1, column 4: a comma or ] is expected here"},
  {NDJSON_NO_LIMIT, "a string that never closes", "1\n\"ab\n", "1:1", 2, "line 2, column 1: this string never closes"},
  {NDJSON_NO_LIMIT, "a word that isn't JSON", "true\nyes\n", "1:true", 2, "line 2, column 1: a value is expected here"},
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
 * Texts whose last line has to have its line break, or that have no line at all.
 */
static const struct text_case needed_cases[] = {
  {NDJSON_NO_LIMIT, "each line has its LF", "1\n2850\n", "1:1 2:2850", 2, ""},
  {NDJSON_NO_LIMIT, "each line has its CRLF", "1\r\n2850\r\n", "1:1 2:2850", 2, ""},
  {NDJSON_NO_LIMIT, "an empty file has no open line", "", "", 0, ""},
  {NDJSON_NO_LIMIT, "a byte-order mark alone is no open line", "\xEF\xBB\xBF", "", 0, ""},
  {NDJSON_NO_LIMIT, "a number that was cut off", "1\n285", "1:1", 2, "line 2: the file ends without a line break, so it can be cut off"},
  {NDJSON_NO_LIMIT, "the only line is open", "2850", "", 1, "line 1: the file ends without a line break, so it can be cut off"},
  {NDJSON_NO_LIMIT, "the only line is open, after a byte-order mark", "\xEF\xBB\xBF" "2850", "", 1, "line 1: the file ends without a line break, so it can be cut off"},
  {NDJSON_NO_LIMIT, "a CRLF that was cut in the middle", "1\r\n2850\r", "1:1", 2, "line 2: the file ends without a line break, so it can be cut off"},
  {NDJSON_NO_LIMIT, "an object that was cut off is an open line first", "1\n{\"id\":28", "1:1", 2, "line 2: the file ends without a line break, so it can be cut off"},
  {NDJSON_NO_LIMIT, "a zero byte on an open line", "1\n@", "1:1", 2, "line 2: the file ends without a line break, so it can be cut off"},
  {NDJSON_NO_LIMIT, "a CR alone is an open line", "1\n\r", "1:1", 2, "line 2: the file ends without a line break, so it can be cut off"},
  {4, "an open line of exactly the limit", "1\n2850", "1:1", 2, "line 2: the file ends without a line break, so it can be cut off"},
};

/**
 * Two mistakes that are found before the open line behind them, or on it.
 */
static const struct text_case long_open_case = {3, "an open line over the limit is too long first", "1\n2850", "1:1", 2, "line 2: it is longer than 3 bytes"};
static const struct text_case earlier_case = {NDJSON_NO_LIMIT, "an empty line before an open one", "1\n\n285", "1:1", 2, "line 2: it is empty"};

/**
 * A line in the right form, with a number that no double holds.
 */
static const struct text_case large_number_case = {NDJSON_NO_LIMIT, "a number above the largest double", "1\n[1e999]\n", "1:1", 2, "line 2, column 2: the number is too large for a double"};

/**
 * Read a text of the tables.
 *
 * @param const char *subject
 *   Where the text is read from.
 * @param const struct text_case *test
 *   The text, and what it gives.
 * @param enum ndjson_status refusal
 *   The status when the text is refused.
 * @param enum ndjson_last_line_break rule
 *   Whether the last line needs a line break too.
 * @param open_text_function open_text
 *   Opens the stream to read from.
 *
 * @return size_t
 *   The number of checks that failed: 0 or 1.
 */
static size_t check_text(const char *subject, const struct text_case *test, enum ndjson_status refusal, enum ndjson_last_line_break rule, open_text_function open_text) {
  char bytes[TEXT_SIZE];
  size_t length = strlen(test->text);
  for (size_t i = 0; i < length; i++) {
    bytes[i] = (test->text[i] == '@') ? '\0' : test->text[i];
  }
  struct answers expected = {.status = (test->error[0] == '\0') ? NDJSON_OK : refusal, .last_line = test->last_line};
  (void)snprintf(expected.values, sizeof(expected.values), "%s", test->expected); // The room is enough for each text of the tables.
  (void)snprintf(expected.text, sizeof(expected.text), "%s", test->error); // It is as large as the library's own.
  FILE *stream = open_text(bytes, length);
  struct answers actual;
  answers_read(stream, test->max_line_size, rule, &actual);
  size_t wrong_count = answers_compare(&actual, &expected);
  wrong_count += (file_close(stream, NULL) != FILE_OK) ? 1 : 0;
  return unit_test_report(subject, test->name, wrong_count == 0);
}

/**
 * Read each text of the tables.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_texts(void) {
  size_t failure_count = 0;
  for (size_t i = 0; i < sizeof(text_cases) / sizeof(text_cases[0]); i++) {
    failure_count += check_text("a file", &text_cases[i], NDJSON_WRONG_FORM, NDJSON_LAST_LINE_BREAK_NOT_NEEDED, unit_test_open_bytes);
    failure_count += check_text("a pipe", &text_cases[i], NDJSON_WRONG_FORM, NDJSON_LAST_LINE_BREAK_NOT_NEEDED, unit_test_open_pipe_bytes);
  }
  for (size_t i = 0; i < sizeof(limit_cases) / sizeof(limit_cases[0]); i++) {
    failure_count += check_text("a file, and a limit", &limit_cases[i], NDJSON_TOO_LARGE, NDJSON_LAST_LINE_BREAK_NOT_NEEDED, unit_test_open_bytes);
    failure_count += check_text("a pipe, and a limit", &limit_cases[i], NDJSON_TOO_LARGE, NDJSON_LAST_LINE_BREAK_NOT_NEEDED, unit_test_open_pipe_bytes);
  }
  return failure_count + check_text("a file", &large_number_case, NDJSON_TOO_LARGE, NDJSON_LAST_LINE_BREAK_NEEDED, unit_test_open_bytes);
}

/**
 * Read each text whose last line needs its line break.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_needed_breaks(void) {
  size_t failure_count = 0;
  for (size_t i = 0; i < sizeof(needed_cases) / sizeof(needed_cases[0]); i++) {
    failure_count += check_text("a file", &needed_cases[i], NDJSON_OPEN_LINE, NDJSON_LAST_LINE_BREAK_NEEDED, unit_test_open_bytes);
    failure_count += check_text("a pipe", &needed_cases[i], NDJSON_OPEN_LINE, NDJSON_LAST_LINE_BREAK_NEEDED, unit_test_open_pipe_bytes);
  }
  failure_count += check_text("a file", &long_open_case, NDJSON_TOO_LARGE, NDJSON_LAST_LINE_BREAK_NEEDED, unit_test_open_bytes);
  return failure_count + check_text("a file", &earlier_case, NDJSON_WRONG_FORM, NDJSON_LAST_LINE_BREAK_NEEDED, unit_test_open_bytes);
}

/**
 * Read an array with a level too many. It is no mistake in the form.
 *
 * @return size_t
 *   The number of checks that failed: 0 or 1.
 */
static size_t check_deep_value(void) {
  char line[DEEP_LINE_SIZE];
  memset(line, '[', JSON_MAX_DEPTH + 1);
  memset(line + JSON_MAX_DEPTH + 1, ']', JSON_MAX_DEPTH + 1);
  line[DEEP_LINE_SIZE - 1] = '\n';
  FILE *stream = unit_test_open_bytes(line, sizeof(line));
  struct answers actual;
  answers_read(stream, NDJSON_NO_LIMIT, NDJSON_LAST_LINE_BREAK_NEEDED, &actual);
  static const struct answers expected = {.status = NDJSON_TOO_LARGE, .last_line = 1, .text = "line 1, column 513: arrays and objects lie too deep inside each other"};
  size_t wrong_count = answers_compare(&actual, &expected);
  wrong_count += (file_close(stream, NULL) != FILE_OK) ? 1 : 0;
  return unit_test_report("a file", "a value with a level too many", wrong_count == 0);
}

/**
 * Count a value, and take it.
 *
 * @param const struct json *value
 *   The value.
 * @param size_t line
 *   Its line.
 * @param struct ndjson_error *error
 *   The error, which stays as it is.
 * @param void *context
 *   The count, a size_t.
 *
 * @return enum ndjson_status
 *   NDJSON_OK.
 */
static enum ndjson_status take_value(const struct json *value, size_t line, struct ndjson_error *error, void *context) {
  (void)value;
  (void)line;
  (void)error;
  size_t *call_count = context;
  (*call_count)++;
  return NDJSON_OK;
}

/**
 * Count a value, write a reason, and take the value all the same. The next value gets an error
 * without this reason.
 *
 * @param const struct json *value
 *   The value.
 * @param size_t line
 *   Its line.
 * @param struct ndjson_error *error
 *   Receives a reason.
 * @param void *context
 *   The count, a size_t.
 *
 * @return enum ndjson_status
 *   NDJSON_OK, or a refusal when the error holds an earlier reason.
 */
static enum ndjson_status take_value_with_a_reason(const struct json *value, size_t line, struct ndjson_error *error, void *context) {
  bool is_empty = (error->reason[0] == '\0');
  (void)snprintf(error->reason, sizeof(error->reason), "nobody reads this"); // It fits.
  return is_empty ? take_value(value, line, error, context) : NDJSON_CALLBACK_FAILED;
}

/**
 * Count a value, and refuse the second one with a sentence.
 *
 * @param const struct json *value
 *   The value.
 * @param size_t line
 *   Its line.
 * @param struct ndjson_error *error
 *   Receives the reason.
 * @param void *context
 *   The count, a size_t.
 *
 * @return enum ndjson_status
 *   NDJSON_OK for line 1, otherwise NDJSON_CALLBACK_FAILED.
 */
static enum ndjson_status refuse_second_value(const struct json *value, size_t line, struct ndjson_error *error, void *context) {
  enum ndjson_status status = take_value(value, line, error, context);
  return (line == 1) ? status : ndjson_refuse_record(error, "the second value is refused");
}

/**
 * Count a value, and refuse it without a reason.
 *
 * @param const struct json *value
 *   The value.
 * @param size_t line
 *   Its line.
 * @param struct ndjson_error *error
 *   The error, which stays as it is.
 * @param void *context
 *   The count, a size_t.
 *
 * @return enum ndjson_status
 *   NDJSON_BAD_ARGUMENT: 1, as a function that isn't written for this library could give it.
 */
static enum ndjson_status refuse_quietly(const struct json *value, size_t line, struct ndjson_error *error, void *context) {
  enum ndjson_status status = take_value(value, line, error, context);
  return (status == NDJSON_OK) ? NDJSON_BAD_ARGUMENT : status;
}

/**
 * Count a value, refuse it, and write into every field of the error.
 *
 * @param const struct json *value
 *   The value.
 * @param size_t line
 *   Its line.
 * @param struct ndjson_error *error
 *   Receives a reason, and a wrong place.
 * @param void *context
 *   The count, a size_t.
 *
 * @return enum ndjson_status
 *   NDJSON_CALLBACK_FAILED.
 */
static enum ndjson_status refuse_with_a_wrong_place(const struct json *value, size_t line, struct ndjson_error *error, void *context) {
  enum ndjson_status status = take_value(value, line, error, context);
  *error = (struct ndjson_error){.status = status, .line = 9, .column = 9, .system_error = 9, .reason = "the place is wrong"};
  return NDJSON_CALLBACK_FAILED;
}

/**
 * A reason that shows a text of a file with a line break, an escape sequence that clears the
 * screen, and a control character of two bytes: U+0085, which some terminals take as a line break.
 */
#define REASON_WITH_CONTROLS "the city 'a\nb\x1B[2Jc\xC2\x85" "d\xC3\xA9' is unknown"

/**
 * Count a value, and refuse it with a text of the file in the sentence.
 *
 * @param const struct json *value
 *   The value.
 * @param size_t line
 *   Its line.
 * @param struct ndjson_error *error
 *   Receives the reason.
 * @param void *context
 *   The count, a size_t.
 *
 * @return enum ndjson_status
 *   NDJSON_CALLBACK_FAILED.
 */
static enum ndjson_status refuse_with_controls(const struct json *value, size_t line, struct ndjson_error *error, void *context) {
  enum ndjson_status status = take_value(value, line, error, context);
  return (status == NDJSON_OK) ? ndjson_refuse_record(error, REASON_WITH_CONTROLS) : status;
}

/**
 * Count a value, and refuse it with the same sentence, written into the error by hand.
 *
 * @param const struct json *value
 *   The value.
 * @param size_t line
 *   Its line.
 * @param struct ndjson_error *error
 *   Receives the reason.
 * @param void *context
 *   The count, a size_t.
 *
 * @return enum ndjson_status
 *   NDJSON_CALLBACK_FAILED.
 */
static enum ndjson_status write_controls_by_hand(const struct json *value, size_t line, struct ndjson_error *error, void *context) {
  enum ndjson_status status = take_value(value, line, error, context);
  (void)snprintf(error->reason, sizeof(error->reason), "%s", REASON_WITH_CONTROLS); // It fits.
  return (status == NDJSON_OK) ? NDJSON_CALLBACK_FAILED : status;
}

/**
 * The functions for the values.
 */
static const struct visit_case visit_cases[] = {
  {"each value is taken", take_value, 3, ""},
  {"a reason for a value that is taken goes", take_value_with_a_reason, 3, ""},
  {"the second value is refused", refuse_second_value, 2, "line 2: the second value is refused"},
  {"a refusal without a reason", refuse_quietly, 1, "line 1: the function of the caller refused the value"},
  {"a refusal with a wrong place", refuse_with_a_wrong_place, 1, "line 1: the place is wrong"},
  {"a reason with control characters", refuse_with_controls, 1, "line 1: the city 'a b [2Jc d\xC3\xA9' is unknown"},
  {"control characters in a reason by hand", write_controls_by_hand, 1, "line 1: the city 'a b [2Jc d\xC3\xA9' is unknown"},
};

/**
 * Read three lines with each function for the values.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_visits(void) {
  size_t failure_count = 0;
  for (size_t i = 0; i < sizeof(visit_cases) / sizeof(visit_cases[0]); i++) {
    const struct visit_case *test = &visit_cases[i];
    FILE *stream = unit_test_open_text("1\n[2]\n3\n");
    size_t call_count = 0;
    struct ndjson_error error;
    enum ndjson_status status = ndjson_read_all(stream, NDJSON_NO_LIMIT, NDJSON_LAST_LINE_BREAK_NEEDED, test->visit, &call_count, &error);
    enum ndjson_status expected_status = (test->text[0] == '\0') ? NDJSON_OK : NDJSON_CALLBACK_FAILED;
    bool is_status_right = status == expected_status && error.status == expected_status && error.system_error == 0;
    char text[NDJSON_ERROR_TEXT_SIZE];
    ndjson_error_text(&error, text);
    bool is_text_right = (strcmp(text, test->text) == 0);
    enum file_status close_status = file_close(stream, NULL);
    failure_count += unit_test_report(SUBJECT, test->name, is_status_right && is_text_right && close_status == FILE_OK);
    failure_count += unit_test_size(test->name, call_count, test->call_count);
  }
  return failure_count;
}

/**
 * Refuse a value with what the context says: a reason of any length, written with snprintf().
 *
 * @param const struct json *value
 *   Not used.
 * @param size_t line
 *   Not used.
 * @param struct ndjson_error *error
 *   Receives the reason.
 * @param void *context
 *   The reason, a text.
 *
 * @return enum ndjson_status
 *   NDJSON_CALLBACK_FAILED.
 */
static enum ndjson_status refuse_with_context(const struct json *value, size_t line, struct ndjson_error *error, void *context) {
  (void)value;
  (void)line;
  const char *reason = context;
  (void)snprintf(error->reason, sizeof(error->reason), "%s", reason); // The library ends a reason that is cut.
  return NDJSON_CALLBACK_FAILED;
}

/**
 * Refuse a value with a reason that has no zero byte at its end.
 *
 * @param const struct json *value
 *   Not used.
 * @param size_t line
 *   Not used.
 * @param struct ndjson_error *error
 *   Receives the reason, with the letter x in all its room.
 * @param void *context
 *   It has to be NULL here; the value is taken when it isn't.
 *
 * @return enum ndjson_status
 *   NDJSON_CALLBACK_FAILED.
 */
static enum ndjson_status fill_whole_reason(const struct json *value, size_t line, struct ndjson_error *error, void *context) {
  (void)value;
  (void)line;
  memset(error->reason, 'x', sizeof(error->reason));
  return (context == NULL) ? NDJSON_CALLBACK_FAILED : NDJSON_OK;
}

/**
 * Check the reasons that fill their room.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_long_reasons(void) {
  FILE *stream = unit_test_open_text("1\n2\n3\n");
  struct ndjson_error error;

  // No zero byte may follow the reason by chance: a sanitizer sees then who reads on behind it.
  memset(&error, 0xFF, sizeof(error));
  char expected[NDJSON_REASON_SIZE + 2];
  memset(expected, 'x', sizeof(expected));
  expected[NDJSON_REASON_SIZE - 1] = '\0';
  enum ndjson_status status = ndjson_read_all(stream, NDJSON_NO_LIMIT, NDJSON_LAST_LINE_BREAK_NEEDED, fill_whole_reason, NULL, &error);
  bool is_right = status == NDJSON_CALLBACK_FAILED && strcmp(error.reason, expected) == 0;
  size_t failure_count = unit_test_report(SUBJECT, "a reason without a zero byte gets one at its end", is_right);

  // snprintf() cuts this one between the two bytes of its last letter.
  memcpy(expected + NDJSON_REASON_SIZE - 2, "\xC3\xA9", 3);
  status = ndjson_read_all(stream, NDJSON_NO_LIMIT, NDJSON_LAST_LINE_BREAK_NEEDED, refuse_with_context, expected, &error);
  expected[NDJSON_REASON_SIZE - 2] = '\0';
  is_right = status == NDJSON_CALLBACK_FAILED && strcmp(error.reason, expected) == 0;
  failure_count += unit_test_report(SUBJECT, "a reason that was cut ends behind a whole letter", is_right);

  // The function gets an error also when the caller of the library has none.
  status = ndjson_read_all(stream, NDJSON_NO_LIMIT, NDJSON_LAST_LINE_BREAK_NEEDED, fill_whole_reason, NULL, NULL);
  enum file_status close_status = file_close(stream, NULL);
  return failure_count + unit_test_report(SUBJECT, "without an error, the function for the values gets one all the same", status == NDJSON_CALLBACK_FAILED && close_status == FILE_OK);
}

/**
 * Check a call that is wrong: it has a reason, reads nothing and gives no value.
 *
 * @param FILE *stream
 *   The stream, at the start of a file with a value; or NULL.
 * @param size_t max_line_size
 *   The limit.
 * @param enum ndjson_last_line_break last_line_break
 *   Whether the last line needs a line break too, or a value that says neither.
 * @param ndjson_visit_function visit
 *   The function for the values, or NULL.
 * @param const char *reason
 *   The reason that is right.
 *
 * @return size_t
 *   The number of checks that failed: 0 or 1.
 */
static size_t check_wrong_call(FILE *stream, size_t max_line_size, enum ndjson_last_line_break last_line_break, ndjson_visit_function visit, const char *reason) {
  size_t call_count = 0;
  struct ndjson_error error;
  enum ndjson_status status = ndjson_read_all(stream, max_line_size, last_line_break, visit, &call_count, &error);
  enum ndjson_status status_alone = ndjson_read_all(stream, max_line_size, last_line_break, visit, &call_count, NULL);
  bool is_status_right = status == NDJSON_BAD_ARGUMENT && error.status == status && status_alone == status;
  bool is_reason_right = strcmp(error.reason, reason) == 0 && error.line == 0 && error.column == 0;
  return unit_test_report(SUBJECT, reason, is_status_right && is_reason_right && call_count == 0);
}

/**
 * Check the calls that don't say whether the last line needs its line break.
 *
 * @param FILE *stream
 *   The stream, at the start of a file with a value.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_unknown_rules(FILE *stream) {
  // 0 is what nobody has set, 3 the number behind the last one, and -1 is below them all.
  static const int numbers[] = {0, 3, -1};
  size_t failure_count = 0;
  for (size_t i = 0; i < sizeof(numbers) / sizeof(numbers[0]); i++) {
    size_t call_count = 0;
    struct ndjson_error error;
    enum ndjson_status status = ndjson_read_all(stream, 1, (enum ndjson_last_line_break)numbers[i], take_value, &call_count, &error);
    char name[NAME_SIZE];
    (void)snprintf(name, sizeof(name), "the reason for the rule %d", numbers[i]); // It fits.
    failure_count += unit_test_text(name, error.reason, "the rule for the last line break is unknown");
    (void)snprintf(name, sizeof(name), "the rule %d is refused", numbers[i]); // It fits.
    failure_count += unit_test_report(SUBJECT, name, status == NDJSON_BAD_ARGUMENT && call_count == 0);
  }
  return failure_count;
}

/**
 * Check the calls that are wrong.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_wrong_calls(void) {
  size_t failure_count = check_wrong_call(NULL, 1, NDJSON_LAST_LINE_BREAK_NEEDED, take_value, "the stream is NULL");
  FILE *stream = unit_test_open_text("1\n");
  if (stream == NULL) {
    return unit_test_report("unit_test_open_text()", "a temporary file can't be made", false);
  }
  failure_count += check_wrong_call(stream, 0, NDJSON_LAST_LINE_BREAK_NEEDED, take_value, "the limit is 0");
  failure_count += check_wrong_call(stream, 1, NDJSON_LAST_LINE_BREAK_NEEDED, NULL, "the function for the values is NULL");
  failure_count += check_unknown_rules(stream);
  long position = ftell(stream);
  fclose(stream);
  failure_count += unit_test_report(SUBJECT, "a wrong call reads nothing", position == 0);

  // Nobody has used this stream yet, so it can still be set.
  stream = unit_test_open_pipe("1\n");
  if (stream == NULL) {
    return unit_test_report("unit_test_open_pipe()", "a pipe can't be made", false);
  }
  int orientation = fwide(stream, 1);
  failure_count += unit_test_report("fwide()", "sets a stream to wide characters", orientation > 0);
  failure_count += check_wrong_call(stream, 1, NDJSON_LAST_LINE_BREAK_NEEDED, take_value, "the stream was set to wide characters");
  fclose(stream);
  return failure_count;
}

/**
 * Check where the file stands after the function for the values has refused one, and that the file
 * stays open.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_position(void) {
  FILE *stream = unit_test_open_text("1\r\n[2]\n3\n");
  if (stream == NULL) {
    return unit_test_report("unit_test_open_text()", "a temporary file can't be made", false);
  }
  size_t call_count = 0;
  enum ndjson_status status = ndjson_read_all(stream, NDJSON_NO_LIMIT, NDJSON_LAST_LINE_BREAK_NEEDED, refuse_quietly, &call_count, NULL);
  long position = ftell(stream);
  size_t failure_count = unit_test_report(SUBJECT, "the file stands at the start of the next line", status == NDJSON_CALLBACK_FAILED && position == 3);

  // So the program can go on, and the lines are counted from there.
  struct answers actual;
  answers_read(stream, NDJSON_NO_LIMIT, NDJSON_LAST_LINE_BREAK_NEEDED, &actual);
  static const struct answers expected = {.values = "1:[2] 2:3", .status = NDJSON_OK, .last_line = 2};
  size_t wrong_count = answers_compare(&actual, &expected);
  failure_count += unit_test_report(SUBJECT, "a second call reads the lines that are left", wrong_count == 0);
  int next_byte = fgetc(stream);
  bool is_at_end = next_byte == EOF && feof(stream) != 0;
  enum file_status close_status = file_close(stream, NULL);
  return failure_count + unit_test_report(SUBJECT, "the file stays open", is_at_end && close_status == FILE_OK);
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
    (void)fprintf(stream, "\"%.*s\"\r\n", length, letters); // The reading misses what isn't written.
  }
}

/**
 * Compare a string with the length that comes next, for ndjson_read_all().
 *
 * @param const struct json *value
 *   The value.
 * @param size_t line
 *   Not used.
 * @param struct ndjson_error *error
 *   Not used.
 * @param void *context
 *   The struct string_lengths.
 *
 * @return enum ndjson_status
 *   NDJSON_OK.
 */
static enum ndjson_status compare_length(const struct json *value, size_t line, struct ndjson_error *error, void *context) {
  (void)line;
  (void)error;
  struct string_lengths *lengths = context;
  const char *string = json_node_to_text(value);
  bool is_right = string != NULL && strlen(string) == lengths->next_length;
  lengths->right_count += is_right ? 1 : 0;
  lengths->next_length++;
  return NDJSON_OK;
}

/**
 * Read lines of every length around the room that a line gets.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_lengths(void) {
  FILE *stream = unit_test_open_text("");
  if (stream == NULL) {
    return unit_test_report("unit_test_open_text()", "a temporary file can't be made", false);
  }
  write_strings(stream);
  int seek_status = fseek(stream, 0, SEEK_SET);
  struct string_lengths lengths = {.next_length = 0, .right_count = 0};
  enum ndjson_status status = ndjson_read_all(stream, NDJSON_NO_LIMIT, NDJSON_LAST_LINE_BREAK_NEEDED, compare_length, &lengths, NULL);
  enum file_status close_status = file_close(stream, NULL);
  bool is_whole = lengths.next_length == MOST_LETTERS + 1 && lengths.right_count == MOST_LETTERS + 1;
  bool is_read = seek_status == 0 && status == NDJSON_OK && close_status == FILE_OK;
  return unit_test_report(SUBJECT, "lines of every length, without their CR", is_read && is_whole);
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
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_long_line(const char *subject, open_text_function open_text) {
  char line[LONG_LINE_SIZE];
  memset(line, 'a', sizeof(line));
  line[0] = '"';
  line[LONG_LINE_SIZE - 2] = '"';
  line[LONG_LINE_SIZE - 1] = '\n';
  FILE *stream = open_text(line, sizeof(line));
  char buffer[SMALL_BUFFER_SIZE];
  bool is_ready = stream != NULL && setvbuf(stream, buffer, _IOFBF, sizeof(buffer)) == 0;
  struct string_lengths lengths = {.next_length = LONG_LINE_SIZE - 3, .right_count = 0};
  enum ndjson_status status = ndjson_read_all(stream, LONG_LINE_SIZE - 1, NDJSON_LAST_LINE_BREAK_NEEDED, compare_length, &lengths, NULL);
  enum file_status close_status = file_close(stream, NULL);
  bool is_read = is_ready && status == NDJSON_OK && close_status == FILE_OK;
  return unit_test_report(subject, "a line that comes in several reads", is_read && lengths.right_count == 1);
}

/**
 * Read in Spanish, which writes 2.5 as 2,5 and 1000 as 1.000. A file and a reason have neither.
 *
 * @param void *context
 *   Not used.
 *
 * @return size_t
 *   The number of checks that failed: 0 or 1.
 */
static size_t check_numbers_in_language(void *context) {
  (void)context;
  static const char first_line[] = "[2.5,-0.125]\n";
  static const struct answers expected = {.values = "1:[2.5,-0.125]", .status = NDJSON_TOO_LARGE, .last_line = 2, .text = "line 2: it is longer than 1000 bytes"};
  char text[LANGUAGE_TEXT_SIZE];
  memset(text, '1', sizeof(text));
  memcpy(text, first_line, sizeof(first_line) - 1);
  FILE *stream = unit_test_open_bytes(text, sizeof(text));
  struct answers actual;
  answers_read(stream, LANGUAGE_LIMIT, NDJSON_LAST_LINE_BREAK_NOT_NEEDED, &actual);
  size_t wrong_count = answers_compare(&actual, &expected);
  wrong_count += (file_close(stream, NULL) != FILE_OK) ? 1 : 0;
  return unit_test_report(SUBJECT, "the numbers of a file and of a reason, in Spanish", wrong_count == 0);
}

/** {@inheritdoc} */
size_t run_read_all_unit_tests(void) {
  size_t failure_count = check_texts();
  failure_count += check_needed_breaks();
  failure_count += check_deep_value();
  failure_count += check_visits();
  failure_count += check_long_reasons();
  failure_count += check_wrong_calls();
  failure_count += check_position();
  failure_count += check_lengths();
  failure_count += check_long_line("a file", unit_test_open_bytes);
  failure_count += check_long_line("a pipe", unit_test_open_pipe_bytes);
  failure_count += unit_test_in_language("es_ES.utf8", "0,5", check_numbers_in_language, NULL);
  return failure_count;
}
