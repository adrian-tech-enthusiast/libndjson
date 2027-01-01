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
 * @file allocation_unit_tests.c
 * @brief The tests in which memory is missing.
 */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <allocator.h>
#include <allocator_counter.h>
#include <allocator_counter_failures.h>
#include <file_contents.h>
#include <file_stream.h>
#include <json.h>
#include <test.h>
#include <test_files.h>
#include "../include/ndjson.h"
#include "allocation_unit_tests.h"

/**
 * The letters of the long string: more than the room for the first line, so that the room grows
 * while the string is read.
 */
#define LETTER_COUNT 300

/**
 * The room for a line with the long string: its letters, two quotes, an LF and a zero byte.
 */
#define LINE_SIZE (LETTER_COUNT + 4)

/**
 * The file that a string is added to.
 */
#define FILE_NAME "string.ndjson"

/**
 * More requests for memory than any job here makes.
 */
#define MOST_ROUNDS 100

/**
 * A job that asks for memory.
 */
struct memory_job {

  /**
   * The function that asks for it.
   *
   * @var const char *subject.
   */
  const char *subject;

  /**
   * Does the job, and frees everything. ALLOCATOR_JOB_FAILED says that memory was missing, and
   * that the library told it as its header says.
   *
   * @var allocator_job_function run.
   */
  allocator_job_function run;

  /**
   * Does only what libjson does in the job; NULL when that is nothing.
   *
   * @var allocator_job_function run_json.
   */
  allocator_job_function run_json;

  /**
   * Does only what libfile does in the job; NULL when that is nothing.
   *
   * @var allocator_job_function run_file.
   */
  allocator_job_function run_file;
};

/**
 * Write the line with the long string.
 *
 * @param char *line
 *   Receives the line; LINE_SIZE bytes fit.
 */
static void write_long_line(char *line) {
  memset(line, 'a', LINE_SIZE);
  line[0] = '"';
  line[LETTER_COUNT + 1] = '"';
  line[LETTER_COUNT + 2] = '\n';
  line[LETTER_COUNT + 3] = '\0';
}

/**
 * Compare the long string, for ndjson_read_all().
 *
 * @param const struct json *value
 *   The value.
 * @param size_t line
 *   Not used.
 * @param struct ndjson_error *error
 *   Receives the reason when it is another value.
 * @param void *context
 *   The number of values, a size_t.
 *
 * @return enum ndjson_status
 *   NDJSON_OK when it is the long string.
 */
static enum ndjson_status compare_long_string(const struct json *value, size_t line, struct ndjson_error *error, void *context) {
  (void)line;
  size_t *value_count = context;
  (*value_count)++;
  const char *string = json_node_to_text(value);
  bool is_right = string != NULL && strlen(string) == LETTER_COUNT;
  return is_right ? NDJSON_OK : ndjson_refuse_record(error, "it is another value");
}

/**
 * Write the long string to a file, and read it.
 *
 * @param void *context
 *   Not used.
 *
 * @return enum allocator_job_result
 *   How the job ended.
 */
static enum allocator_job_result read_long_line(void *context) {
  (void)context;
  char line[LINE_SIZE];
  write_long_line(line);
  FILE *stream = unit_test_open_bytes(line, LINE_SIZE - 1);
  struct ndjson_error error;
  size_t value_count = 0;
  enum ndjson_status status = ndjson_read_all(stream, NDJSON_NO_LIMIT, NDJSON_LAST_LINE_BREAK_NEEDED, compare_long_string, &value_count, &error);
  enum file_status close_status = file_close(stream, NULL);
  if (close_status != FILE_OK || error.status != status) {
    return ALLOCATOR_JOB_WRONG;
  }
  if (status == NDJSON_OK) {
    return (value_count == 1) ? ALLOCATOR_JOB_DONE : ALLOCATOR_JOB_WRONG;
  }

  // The first reason is this library's, and the second is libjson's. libfile needs memory also to
  // find the end of the file, so it can be missing behind the value too.
  bool is_reason_right = strcmp(error.reason, "there is no memory left for the line") == 0 || strcmp(error.reason, "the memory is missing") == 0;
  bool is_place_right = error.line == value_count + 1 && error.column == 0 && error.system_error == 0;
  bool is_refused = status == NDJSON_NO_MEMORY && is_reason_right && is_place_right;
  return is_refused ? ALLOCATOR_JOB_FAILED : ALLOCATOR_JOB_WRONG;
}

/**
 * Read the file with the long string to its end, with libfile alone.
 *
 * @param size_t max_length
 *   The most bytes that a line may have.
 *
 * @return enum file_line_status
 *   What libfile finds last: FILE_END, or why there is no line.
 */
static enum file_line_status read_lines_alone(size_t max_length) {
  char line[LINE_SIZE];
  write_long_line(line);
  FILE *stream = unit_test_open_bytes(line, LINE_SIZE - 1);
  char *bytes = NULL;
  size_t length = 0;
  enum file_line_status status = file_read_line(stream, max_length, &bytes, &length, NULL);
  while (status == FILE_LINE) {
    allocator_free(bytes);
    status = file_read_line(stream, max_length, &bytes, &length, NULL);
  }
  enum file_status close_status = file_close(stream, NULL);
  return (close_status == FILE_OK) ? status : FILE_LINE_FAILED;
}

/**
 * Read the whole line with libfile, and look for the next one, as ndjson_read_all() does it.
 *
 * @param void *context
 *   Not used.
 *
 * @return enum allocator_job_result
 *   How the job ended.
 */
static enum allocator_job_result read_whole_file(void *context) {
  (void)context;
  enum file_line_status status = read_lines_alone(SIZE_MAX);
  return (status == FILE_END) ? ALLOCATOR_JOB_DONE : ALLOCATOR_JOB_FAILED;
}

/**
 * Decode the long string, as ndjson_read_all() does it.
 *
 * @param void *context
 *   Not used.
 *
 * @return enum allocator_job_result
 *   How the job ended.
 */
static enum allocator_job_result decode_long_line(void *context) {
  (void)context;
  char line[LINE_SIZE];
  write_long_line(line);

  // The library leaves the LF out.
  line[LETTER_COUNT + 2] = '\0';
  struct json *value = json_decode(line, NULL);
  bool is_decoded = (value != NULL);
  json_destroy(&value);
  return is_decoded ? ALLOCATOR_JOB_DONE : ALLOCATOR_JOB_FAILED;
}

/**
 * Write a string to an empty file. When it can't be written, the file has to stay empty.
 *
 * @param void *context
 *   Not used.
 *
 * @return enum allocator_job_result
 *   How the job ended.
 */
static enum allocator_job_result write_string(void *context) {
  (void)context;
  static const char line[] = "\"Quito\"\n";
  struct json *value = json_string("Quito");
  if (value == NULL) {
    return ALLOCATOR_JOB_FAILED;
  }
  FILE *stream = unit_test_open_text("");
  struct ndjson_error error;
  enum ndjson_status status = ndjson_write_record(stream, value, &error);
  bool is_said = error.status == status && error.line == 0 && error.system_error == 0;
  bool is_refused = status == NDJSON_NO_MEMORY && unit_test_has_stream_bytes(stream, "", 0);
  bool is_written = status == NDJSON_OK && unit_test_has_stream_bytes(stream, line, sizeof(line) - 1);
  json_destroy(&value);
  enum file_status close_status = file_close(stream, NULL);
  if (close_status != FILE_OK || !is_said || is_refused == is_written) {
    return ALLOCATOR_JOB_WRONG;
  }
  return is_written ? ALLOCATOR_JOB_DONE : ALLOCATOR_JOB_FAILED;
}

/**
 * Make and encode the string that write_string() writes.
 *
 * @param void *context
 *   Not used.
 *
 * @return enum allocator_job_result
 *   How the job ended.
 */
static enum allocator_job_result encode_string(void *context) {
  (void)context;
  struct json *value = json_string("Quito");
  char *text = json_encode(value, NULL);
  bool is_encoded = (text != NULL);
  allocator_free(text);
  json_destroy(&value);
  return is_encoded ? ALLOCATOR_JOB_DONE : ALLOCATOR_JOB_FAILED;
}

/**
 * Add a string to a file. When it can't be added, the file has to stay as it was.
 *
 * @param void *context
 *   Not used.
 *
 * @return enum allocator_job_result
 *   How the job ended.
 */
static enum allocator_job_result add_string(void *context) {
  (void)context;
  static const char line[] = "\"Quito\"\n";
  struct json *value = json_string("Quito");
  if (value == NULL) {
    return ALLOCATOR_JOB_FAILED;
  }
  size_t setup_status = unit_test_write_text(FILE_NAME, "");
  struct ndjson_error error;
  enum ndjson_status status = ndjson_add_record(FILE_NAME, value, FILE_NOT_SYNCED, &error);
  json_destroy(&value);
  bool is_said = error.status == status && error.line == 0 && error.system_error == 0;
  bool is_refused = status == NDJSON_NO_MEMORY && unit_test_has_file_bytes(FILE_NAME, "", 0);
  bool is_written = status == NDJSON_OK && unit_test_has_file_bytes(FILE_NAME, line, sizeof(line) - 1);
  setup_status += (remove(FILE_NAME) != 0) ? 1 : 0;
  if (setup_status != 0 || !is_said || is_refused == is_written) {
    return ALLOCATOR_JOB_WRONG;
  }
  return is_written ? ALLOCATOR_JOB_DONE : ALLOCATOR_JOB_FAILED;
}

/**
 * Add the line of add_string() with libfile alone.
 *
 * @param void *context
 *   Not used.
 *
 * @return enum allocator_job_result
 *   How the job ended.
 */
static enum allocator_job_result add_line_alone(void *context) {
  (void)context;
  enum file_status status = file_add_line(FILE_NAME, "\"Quito\"", FILE_NOT_SYNCED, NULL);
  int remove_status = remove(FILE_NAME);
  return (status == FILE_OK && remove_status == 0) ? ALLOCATOR_JOB_DONE : ALLOCATOR_JOB_FAILED;
}

/**
 * Count how often a job asks for memory when there is enough.
 *
 * @param allocator_job_function run
 *   The job, or NULL.
 *
 * @return size_t
 *   How often; SIZE_MAX when it fails all the same.
 */
static size_t count_requests(allocator_job_function run) {
  if (run == NULL) {
    return 0;
  }
  const struct allocator_counter *counter = allocator_counter_of_program();
  size_t earlier_count = allocator_counter_calls(counter);
  enum allocator_job_result result = run(NULL);
  size_t later_count = allocator_counter_calls(counter);
  return (result == ALLOCATOR_JOB_DONE) ? later_count - earlier_count : SIZE_MAX;
}

/**
 * Do a job with too little memory in both ways.
 *
 * @param const struct memory_job *job
 *   The job.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_job(const struct memory_job *job) {
  size_t file_count = count_requests(job->run_file);
  size_t json_count = count_requests(job->run_json);
  printf("Requests for memory by %s: none of its own, %zu of libfile, %zu of libjson.\n", job->subject, file_count, json_count);
  struct allocator_counter *counter = allocator_counter_of_program();
  const struct allocator_counter_job counted_job = {.run = job->run, .request_count = file_count + json_count, .most_rounds = MOST_ROUNDS};
  struct allocator_counter_result result = allocator_counter_fail_both_ways(counter, &counted_job);
  return unit_test_report(job->subject, result.text, result.is_right);
}

/**
 * Check that a line far over the limit isn't kept: it takes the memory that libfile needs to refuse
 * it, and not that of the whole line.
 *
 * @return size_t
 *   The number of checks that failed.
 */
static size_t check_refused_line(void) {
  char line[LINE_SIZE];
  write_long_line(line);
  FILE *stream = unit_test_open_bytes(line, LINE_SIZE - 1);
  const struct allocator_counter *counter = allocator_counter_of_program();
  size_t first_count = allocator_counter_calls(counter);
  enum file_line_status line_status = read_lines_alone(LETTER_COUNT / 10);
  size_t earlier_count = allocator_counter_calls(counter);
  size_t line_count = earlier_count - first_count;
  size_t value_count = 0;
  enum ndjson_status status = ndjson_read_all(stream, LETTER_COUNT / 10, NDJSON_LAST_LINE_BREAK_NEEDED, compare_long_string, &value_count, NULL);
  size_t request_count = allocator_counter_calls(counter) - earlier_count;
  enum file_status close_status = file_close(stream, NULL);
  bool is_refused = line_status == FILE_LINE_TOO_LONG && status == NDJSON_TOO_LARGE && close_status == FILE_OK;
  return unit_test_report("ndjson_read_all()", "a line over the limit isn't kept", is_refused && value_count == 0 && request_count == line_count);
}

/** {@inheritdoc} */
size_t run_allocation_unit_tests(void) {
  // This library asks for no memory itself. The lines and the values are those of libfile and
  // libjson.
  static const struct memory_job jobs[] = {
    {.subject = "ndjson_read_all() with a long line", .run = read_long_line, .run_json = decode_long_line, .run_file = read_whole_file},
    {.subject = "ndjson_write_record()", .run = write_string, .run_json = encode_string, .run_file = NULL},
    {.subject = "ndjson_add_record()", .run = add_string, .run_json = encode_string, .run_file = add_line_alone},
  };
  size_t failure_count = 0;
  for (size_t i = 0; i < sizeof(jobs) / sizeof(jobs[0]); i++) {
    failure_count += check_job(&jobs[i]);
  }
  failure_count += check_refused_line();
  return failure_count;
}
