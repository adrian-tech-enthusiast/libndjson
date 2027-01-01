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
 * @file add_record_unit_tests.c
 * @brief The tests of ndjson_add_record(): the lines, the refusals, a lock and a full disk.
 */

#include <errno.h>
#include <math.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <file_stream.h>
#include <json.h>
#include <test.h>
#include <test_files.h>
#include <test_surroundings.h>
#include "../include/ndjson.h"
#include "add_record_unit_tests.h"
#include "answers.h"
#include "planned_add_line.h"

/**
 * The function that these tests check.
 */
#define SUBJECT "ndjson_add_record()"

/**
 * The file that values are added to.
 */
#define FILE_NAME "added.ndjson"

/**
 * What the file holds before most calls: two values, and the second one has no line break. And what
 * it holds when the value 2850 was added.
 */
#define OPEN_TEXT "17\n285"
#define LONGER_TEXT "17\n285\n2850\n"

/**
 * A call, and what it gave.
 */
struct add_call {

  /**
   * The path of the file, or NULL.
   *
   * @var const char *path.
   */
  const char *path;

  /**
   * The value, or NULL.
   *
   * @var const struct json *value.
   */
  const struct json *value;

  /**
   * Whether to wait for the disk.
   *
   * @var enum file_sync sync.
   */
  enum file_sync sync;

  /**
   * How the call ended.
   *
   * @var enum ndjson_status status.
   */
  enum ndjson_status status;

  /**
   * The error that it filled.
   *
   * @var struct ndjson_error error.
   */
  struct ndjson_error error;
};

/**
 * Make a call, with an error that something else has filled before.
 *
 * @param void *context
 *   The call, a struct add_call *.
 */
static void add_value(void *context) {
  struct add_call *call = context;
  call->error = (struct ndjson_error){.status = NDJSON_WRONG_FORM, .line = 7, .column = 7, .system_error = 7, .reason = "what was there before"};
  call->status = ndjson_add_record(call->path, call->value, call->sync, &call->error);
}

/**
 * Compare the answer of a call with the right one, and print it when they differ.
 *
 * @param const struct add_call *call
 *   The call.
 * @param enum ndjson_status status
 *   The status that it has to give.
 * @param int system_error
 *   The number of the system that it has to give.
 * @param const char *reason
 *   The reason that it has to give.
 *
 * @return bool
 *   True when all of it is right.
 */
static bool has_answer(const struct add_call *call, enum ndjson_status status, int system_error, const char *reason) {
  const struct ndjson_error *error = &call->error;
  bool is_status_right = (call->status == status && error->status == status);
  bool is_place_right = error->line == 0 && error->column == 0 && error->system_error == system_error;
  bool is_right = is_status_right && is_place_right && strcmp(error->reason, reason) == 0;
  if (!is_right) {
    printf("  The status is %d, the number of the system %d and the reason \"%s\".\n", (int)call->status, error->system_error, error->reason);
  }
  return is_right;
}

/**
 * Write the text of a file, or make sure that there is none.
 *
 * @param const char *text
 *   The text, or NULL for no file.
 *
 * @return size_t
 *   0 on success; otherwise 1.
 */
static size_t prepare_file(const char *text) {
  if (text != NULL) {
    return unit_test_write_text(FILE_NAME, text);
  }
  (void)remove(FILE_NAME); // It may be there, or not.
  return (unit_test_find_file(FILE_NAME) == UNIT_TEST_NOT_FOUND) ? 0 : 1;
}

/**
 * Tell whether the file holds a text, and nothing else.
 *
 * @param const char *text
 *   The text, or NULL for no file.
 *
 * @return bool
 *   True when it does.
 */
static bool has_text(const char *text) {
  if (text == NULL) {
    return unit_test_find_file(FILE_NAME) == UNIT_TEST_NOT_FOUND;
  }
  size_t length = strlen(text);
  return unit_test_has_file_bytes(FILE_NAME, text, length);
}

/**
 * A file, and what it holds after a value was added.
 */
struct added_case {

  /**
   * What the case shows.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * What the file holds before, or NULL for no file.
   *
   * @var const char *earlier_text.
   */
  const char *earlier_text;

  /**
   * The value as a JSON text.
   *
   * @var const char *json.
   */
  const char *json;

  /**
   * What the file holds afterwards.
   *
   * @var const char *expected.
   */
  const char *expected;
};

/**
 * Add a value to a file in each way of enum file_sync.
 *
 * @param const struct added_case *test
 *   The file and the value.
 *
 * @return size_t
 *   The number of failures.
 */
static size_t check_added_value(const struct added_case *test) {
  static const enum file_sync syncs[] = {FILE_NOT_SYNCED, FILE_SYNCED};
  struct json *value = json_decode(test->json, NULL);
  size_t wrong_count = 0;
  for (size_t i = 0; i < 2; i++) {
    wrong_count += prepare_file(test->earlier_text);
    struct add_call call = {.path = FILE_NAME, .value = value, .sync = syncs[i]};
    add_value(&call);
    bool is_sync_kept = (last_sync() == syncs[i]);
    bool is_right = has_answer(&call, NDJSON_OK, 0, "") && has_text(test->expected);
    wrong_count += (is_right && is_sync_kept) ? 0 : 1;
  }
  json_destroy(&value);
  return unit_test_report(SUBJECT, test->name, wrong_count == 0);
}

/**
 * Add values to files of each kind.
 *
 * @return size_t
 *   The number of failures.
 */
static size_t check_added_values(void) {
  static const struct added_case tests[] = {
    {"a file that isn't there", NULL, "{\"id\": 7}", "{\"id\":7}\n"},
    {"an empty file", "", "[1, 2.5]", "[1,2.5]\n"},
    {"a file whose last line ends with an LF", "17\n", "2850", "17\n2850\n"},
    {"a file whose last line has no line break", OPEN_TEXT, "2850", LONGER_TEXT},
    {"a string with line breaks stays one line", "17\n", "\"two\\r\\nlines\"", "17\n\"two\\r\\nlines\"\n"},
  };
  size_t failures = 0;
  for (size_t i = 0; i < sizeof(tests) / sizeof(tests[0]); i++) {
    failures += check_added_value(&tests[i]);
  }
  return failures;
}

/**
 * Add two values to a file that isn't there, without an error to fill, and read them.
 *
 * @return size_t
 *   The number of failures.
 */
static size_t check_reading(void) {
  static const struct answers expected = {.values = "1:{\"id\":7} 2:[1]", .status = NDJSON_OK, .last_line = 2};
  struct json *first = json_decode("{\"id\": 7}", NULL);
  struct json *second = json_decode("[1]", NULL);
  size_t wrong_count = prepare_file(NULL);
  wrong_count += (ndjson_add_record(FILE_NAME, first, FILE_NOT_SYNCED, NULL) != NDJSON_OK) ? 1 : 0;
  wrong_count += (ndjson_add_record(FILE_NAME, second, FILE_NOT_SYNCED, NULL) != NDJSON_OK) ? 1 : 0;
  json_destroy(&first);
  json_destroy(&second);
  FILE *stream = NULL;
  wrong_count += (file_open(FILE_NAME, &stream, NULL) != FILE_OK) ? 1 : 0;
  struct answers actual;
  answers_read(stream, NDJSON_NO_LIMIT, NDJSON_LAST_LINE_BREAK_NEEDED, &actual);
  wrong_count += answers_compare(&actual, &expected);
  wrong_count += (file_close(stream, NULL) != FILE_OK) ? 1 : 0;
  return unit_test_report(SUBJECT, "two values in a new file, and both are read", wrong_count == 0);
}

/**
 * Make a call that has to be refused before the file is touched: with an error and without one, and
 * with an earlier file and without one.
 *
 * @param struct add_call *call
 *   The call. It gets the answer.
 * @param enum ndjson_status status
 *   The status that it has to give.
 * @param const char *reason
 *   The reason that it has to give.
 *
 * @return size_t
 *   The number of failures: 0 or 1.
 */
static size_t check_refused_call(struct add_call *call, enum ndjson_status status, const char *reason) {
  size_t setup_status = prepare_file(OPEN_TEXT);
  add_value(call);
  bool is_right = has_answer(call, status, 0, reason) && has_text(OPEN_TEXT);
  setup_status += prepare_file(NULL);
  enum ndjson_status quiet_status = ndjson_add_record(call->path, call->value, call->sync, NULL);
  bool is_quiet_right = quiet_status == status && has_text(NULL);
  return unit_test_report(SUBJECT, reason, setup_status == 0 && is_right && is_quiet_right);
}

/**
 * Leave out what the call needs, give something wrong, or a value that JSON can't hold.
 *
 * @return size_t
 *   The number of failures.
 */
static size_t check_refused_calls(void) {
  struct json *value = json_number(2850);
  struct add_call call = {.path = NULL, .value = value, .sync = FILE_SYNCED};
  size_t failures = check_refused_call(&call, NDJSON_BAD_ARGUMENT, "the path is NULL");
  call = (struct add_call){.path = FILE_NAME, .value = NULL, .sync = FILE_SYNCED};
  failures += check_refused_call(&call, NDJSON_BAD_ARGUMENT, "the value is NULL");
  call = (struct add_call){.path = FILE_NAME, .value = value, .sync = (enum file_sync)0};
  failures += check_refused_call(&call, NDJSON_BAD_ARGUMENT, "the value for the disk is no enum file_sync");
  json_destroy(&value);
  value = json_number(NAN);
  call = (struct add_call){.path = FILE_NAME, .value = value, .sync = FILE_SYNCED};
  failures += check_refused_call(&call, NDJSON_NOT_FINITE, "a number isn't finite");
  json_destroy(&value);
  return failures;
}

/**
 * Add a value while another stream has the lock, and after it.
 *
 * @return size_t
 *   The number of failures.
 */
static size_t check_lock(void) {
  size_t setup_status = prepare_file(OPEN_TEXT);
  FILE *stream = NULL;
  setup_status += (file_update_locked(FILE_NAME, &stream, NULL) != FILE_OK) ? 1 : 0;
  struct json *value = json_number(2850);
  struct add_call call = {.path = FILE_NAME, .value = value, .sync = FILE_NOT_SYNCED};
  add_value(&call);
  bool is_refused = has_answer(&call, NDJSON_IN_USE, 0, "another program or thread is adding to the file");
  bool is_unchanged = has_text(OPEN_TEXT);
  size_t failures = unit_test_report(SUBJECT, "another stream has the lock", setup_status == 0 && is_refused && is_unchanged);
  enum file_status close_status = file_close(stream, NULL);
  add_value(&call);
  json_destroy(&value);
  bool is_added = has_answer(&call, NDJSON_OK, 0, "") && has_text(LONGER_TEXT);
  return failures + unit_test_report(SUBJECT, "a second call when the lock is free", close_status == FILE_OK && is_added);
}

/**
 * Tell whether a call ended with a number of the system, and with its reason.
 *
 * @param const struct add_call *call
 *   The call.
 * @param enum ndjson_status status
 *   The status that it has to give.
 * @param int system_error
 *   The number that it has to give.
 * @param const char *beginning
 *   What stands in front of the reason of the system.
 *
 * @return bool
 *   True when all of it is right.
 */
static bool has_system_answer(const struct add_call *call, enum ndjson_status status, int system_error, const char *beginning) {
  char reason[NDJSON_REASON_SIZE];
  const char *system_reason = strerror(system_error);
  (void)snprintf(reason, sizeof(reason), "%s: %s", beginning, system_reason); // It fits.
  return has_answer(call, status, system_error, reason);
}

/**
 * Add a value at a path that leads to no file, and on a full disk.
 *
 * @return size_t
 *   The number of failures.
 */
static size_t check_refused_files(void) {
  struct json *value = json_number(2850);
  struct add_call call = {.path = "missing/added.ndjson", .value = value, .sync = FILE_SYNCED};
  add_value(&call);
  bool is_right = has_system_answer(&call, NDJSON_WRITE_FAILED, ENOENT, "the file can't be written");
  size_t failures = unit_test_report(SUBJECT, "a folder that isn't there", is_right);
  call.path = ".";
  add_value(&call);
  is_right = has_system_answer(&call, NDJSON_WRITE_FAILED, EISDIR, "the file can't be written");
  failures += unit_test_report(SUBJECT, "a path that leads to a folder", is_right);
  call.path = FILE_NAME;
  size_t setup_status = prepare_file(OPEN_TEXT);
  size_t earlier_size = strlen(OPEN_TEXT);
  setup_status += unit_test_with_file_limit(earlier_size + 3, add_value, &call);
  is_right = has_system_answer(&call, NDJSON_WRITE_FAILED, EFBIG, "the file can't be written") && has_text(OPEN_TEXT);
  json_destroy(&value);
  return failures + unit_test_report(SUBJECT, "a full disk in the middle of the line leaves the earlier file", setup_status == 0 && is_right);
}

/**
 * An answer of libfile, and what ndjson_add_record() makes of it.
 */
struct file_answer {

  /**
   * What the case shows.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * The status of libfile.
   *
   * @var enum file_status file_status.
   */
  enum file_status file_status;

  /**
   * The number of the system.
   *
   * @var int system_error.
   */
  int system_error;

  /**
   * The status that ndjson_add_record() has to give.
   *
   * @var enum ndjson_status status.
   */
  enum ndjson_status status;

  /**
   * What has to stand in front of the reason of the system.
   *
   * @var const char *beginning.
   */
  const char *beginning;
};

/**
 * Let libfile give the answers that need a special drive.
 *
 * @return size_t
 *   The number of failures.
 */
static size_t check_file_answers(void) {
  static const struct file_answer tests[] = {
    {"a drive without locks", FILE_NO_LOCKS, ENOLCK, NDJSON_WRITE_FAILED, "the file can't be written"},
    {"a pipe or a device", FILE_WRONG_KIND, EINVAL, NDJSON_WRITE_FAILED, "the file can't be written"},
    {"the name of a new file isn't on the disk", FILE_NAME_NOT_SYNCED, EIO, NDJSON_NAME_NOT_SYNCED, "the line is in the file, and the name of the file may not be on the disk"},
  };
  struct json *value = json_number(2850);
  size_t failures = 0;
  for (size_t i = 0; i < sizeof(tests) / sizeof(tests[0]); i++) {
    struct add_call call = {.path = FILE_NAME, .value = value, .sync = FILE_SYNCED};
    plan_add_line(tests[i].file_status, tests[i].system_error);
    add_value(&call);
    bool is_right = has_system_answer(&call, tests[i].status, tests[i].system_error, tests[i].beginning);
    failures += unit_test_report(SUBJECT, tests[i].name, is_right);
  }
  json_destroy(&value);
  return failures;
}

/** {@inheritdoc} */
size_t run_add_record_unit_tests(void) {
  size_t failures = check_added_values();
  failures += check_reading();
  failures += check_refused_calls();
  failures += check_lock();
  failures += check_refused_files();
  failures += check_file_answers();
  return failures + prepare_file(NULL);
}
