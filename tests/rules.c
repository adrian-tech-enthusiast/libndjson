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
 * @file rules.c
 * @brief What the rules of the format say about a text.
 */

#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <json.h>
#include "rules.h"

/**
 * A line of a text.
 */
struct line {

  /**
   * Its bytes without the line break, and a zero byte behind them.
   *
   * @var char bytes[MOST_LINE_LENGTH + 1].
   */
  char bytes[MOST_LINE_LENGTH + 1];

  /**
   * How many there are.
   *
   * @var size_t length.
   */
  size_t length;

  /**
   * Its number, from 1.
   *
   * @var size_t number.
   */
  size_t number;

  /**
   * True when the text ends in front of its LF.
   *
   * @var bool is_open.
   */
  bool is_open;
};

/**
 * Take the next line of a text. It ends with an LF, with a CRLF, or with the text; a CR at the
 * very end belongs to the line break, too.
 *
 * @param const struct ndjson_text *text
 *   The text.
 * @param size_t start
 *   Where the line begins.
 * @param struct line *line
 *   The line before it, which this one replaces.
 *
 * @return size_t
 *   Where the line after it begins.
 */
static size_t take_line(const struct ndjson_text *text, size_t start, struct line *line) {
  const char *first = text->bytes + start;
  size_t rest = text->length - start;
  const char *line_feed = memchr(first, '\n', rest);
  size_t full_length = (line_feed == NULL) ? rest : (size_t)(line_feed - first);
  bool has_carriage_return = full_length > 0 && first[full_length - 1] == '\r';
  line->length = has_carriage_return ? full_length - 1 : full_length;
  line->number++;
  line->is_open = (line_feed == NULL);
  memcpy(line->bytes, first, line->length);
  line->bytes[line->length] = '\0';
  return start + full_length + 1;
}

/**
 * Write why the format refuses a line, whatever JSON says about it.
 *
 * @param const struct line *line
 *   The line.
 * @param const struct ndjson_text *text
 *   The text, for what it asks of a line.
 * @param char *text_out
 *   Receives the sentence, NDJSON_ERROR_TEXT_SIZE bytes fit. It stays as it is when there is none.
 *
 * @return enum ndjson_status
 *   The kind of the refusal; NDJSON_OK when there is none.
 */
static enum ndjson_status refuse_line(const struct line *line, const struct ndjson_text *text, char *text_out) {
  if (line->length > text->max_line_size) {
    (void)snprintf(text_out, NDJSON_ERROR_TEXT_SIZE, "line %zu: it is longer than %zu bytes", line->number, text->max_line_size); // Every sentence fits, here and below.
    return NDJSON_TOO_LARGE;
  }
  if (line->is_open && text->last_line_break == NDJSON_LAST_LINE_BREAK_NEEDED) {
    (void)snprintf(text_out, NDJSON_ERROR_TEXT_SIZE, "line %zu: the file ends without a line break, so it can be cut off", line->number);
    return NDJSON_OPEN_LINE;
  }
  if (line->length == 0) {
    (void)snprintf(text_out, NDJSON_ERROR_TEXT_SIZE, "line %zu: it is empty", line->number);
    return NDJSON_WRONG_FORM;
  }
  size_t zero_place = strlen(line->bytes);
  if (zero_place != line->length) {
    (void)snprintf(text_out, NDJSON_ERROR_TEXT_SIZE, "line %zu, column %zu: JSON has no zero byte", line->number, zero_place + 1);
    return NDJSON_WRONG_FORM;
  }
  return NDJSON_OK;
}

/**
 * Answer for a line: add its value to the answers, or write the reason why it is refused.
 *
 * @param const struct line *line
 *   The line.
 * @param const struct ndjson_text *text
 *   The text, for what it asks of a line.
 * @param struct answers *answers
 *   Receives the value or the reason.
 */
static void answer_line(const struct line *line, const struct ndjson_text *text, struct answers *answers) {
  answers->status = refuse_line(line, text, answers->text);
  if (answers->status != NDJSON_OK) {
    return;
  }
  struct json_error error;
  struct json *value = json_decode(line->bytes, &error);
  if (value == NULL) {
    answers->status = (error.status == JSON_TOO_LARGE) ? NDJSON_TOO_LARGE : NDJSON_WRONG_FORM;
    (void)snprintf(answers->text, sizeof(answers->text), "line %zu, column %zu: %s", line->number, error.column, error.reason); // It fits.
    return;
  }
  answers_add_value(answers, line->number, value);
  json_destroy(&value);
}

/** {@inheritdoc} */
void rules_apply(const struct ndjson_text *text, struct answers *answers) {
  *answers = (struct answers){.values = ""};
  bool has_mark = text->length >= BYTE_ORDER_MARK_LENGTH && memcmp(text->bytes, BYTE_ORDER_MARK, BYTE_ORDER_MARK_LENGTH) == 0;
  size_t start = has_mark ? BYTE_ORDER_MARK_LENGTH : 0;
  struct line line = {.number = 0, .is_open = false};
  while (start < text->length && answers->status == NDJSON_OK) {
    start = take_line(text, start, &line);
    answer_line(&line, text, answers);
  }
  answers->last_line = line.number;
}
