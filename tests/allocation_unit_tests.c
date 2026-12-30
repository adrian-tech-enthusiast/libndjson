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

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <allocator.h>
#include <allocator_counter.h>
#include <filehelper.h>
#include <test.h>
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

  /**
   * How often the job asks for memory, without the other libraries.
   *
   * @var size_t own_request_count.
   */
  size_t own_request_count;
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
 * Create a reader, and destroy it.
 *
 * @param void *context
 *   Not used.
 *
 * @return enum allocator_job_result
 *   How the job ended.
 */
static enum allocator_job_result create_reader(void *context) {
  (void)context;
  errno = 0;
  struct ndjson_reader *reader = ndjson_reader_create(stdin, 1);
  if (reader == NULL) {
    return (errno == ENOMEM) ? ALLOCATOR_JOB_FAILED : ALLOCATOR_JOB_WRONG;
  }
  ndjson_reader_destroy(reader);
  return ALLOCATOR_JOB_DONE;
}

/**
 * Read the long string.
 *
 * @param struct ndjson_reader *reader
 *   The reader, at the start of the file.
 *
 * @return enum allocator_job_result
 *   How the job ended.
 */
static enum allocator_job_result read_long_string(struct ndjson_reader *reader) {
  struct json *value = NULL;
  enum ndjson_status status = ndjson_read_record(reader, &value);
  if (status == NDJSON_RECORD) {
    const char *string = json_node_to_text(value);
    int is_right = string != NULL && strlen(string) == LETTER_COUNT;
    json_destroy(value);
    return (is_right != 0) ? ALLOCATOR_JOB_DONE : ALLOCATOR_JOB_WRONG;
  }

  // A later call says the same. The first reason is this library's, and the second is libjson's.
  enum ndjson_status later_status = ndjson_read_record(reader, &value);
  const char *reason = ndjson_reader_error(reader);
  int is_reason_right = strcmp(reason, "line 1: there is no memory left for the line") == 0 || strcmp(reason, "line 1: the memory is missing") == 0;
  int is_refused = status == NDJSON_FAILURE && later_status == NDJSON_FAILURE && value == NULL;
  return (is_refused != 0 && is_reason_right != 0) ? ALLOCATOR_JOB_FAILED : ALLOCATOR_JOB_WRONG;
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
  FILE *stream = unit_test_open_text(line, LINE_SIZE - 1);
  if (stream == NULL) {
    return ALLOCATOR_JOB_WRONG;
  }
  struct ndjson_reader *reader = ndjson_reader_create(stream, SIZE_MAX);
  enum allocator_job_result result = (reader == NULL) ? ALLOCATOR_JOB_FAILED : read_long_string(reader);
  ndjson_reader_destroy(reader);
  int close_status = file_close(stream);
  return (close_status == 0) ? result : ALLOCATOR_JOB_WRONG;
}

/**
 * Read the line with the long string with libfile alone.
 *
 * @param size_t max_length
 *   The most bytes that it may have.
 *
 * @return enum file_line_status
 *   What libfile finds.
 */
static enum file_line_status read_line_alone(size_t max_length) {
  char line[LINE_SIZE];
  write_long_line(line);
  FILE *stream = unit_test_open_text(line, LINE_SIZE - 1);
  char *bytes = NULL;
  size_t length = 0;
  enum file_line_status status = file_read_line(stream, max_length, &bytes, &length);
  allocator_free(bytes);
  int close_status = file_close(stream);
  return (close_status == 0) ? status : FILE_FAILURE;
}

/**
 * Read the whole line with libfile, as the reader does it.
 *
 * @param void *context
 *   Not used.
 *
 * @return enum allocator_job_result
 *   How the job ended.
 */
static enum allocator_job_result read_whole_line(void *context) {
  (void)context;
  enum file_line_status status = read_line_alone(SIZE_MAX);
  return (status == FILE_LINE) ? ALLOCATOR_JOB_DONE : ALLOCATOR_JOB_FAILED;
}

/**
 * Decode the long string, as the reader does it.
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

  // The reader leaves the LF out.
  line[LETTER_COUNT + 2] = '\0';
  struct json *value = json_decode(line);
  json_destroy(value);
  return (value != NULL) ? ALLOCATOR_JOB_DONE : ALLOCATOR_JOB_FAILED;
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
  FILE *stream = unit_test_open_text("", 0);
  errno = 0;
  int status = ndjson_write_record(stream, value);
  int is_refused = status == 1 && errno == ENOMEM && unit_test_stream_holds(stream, "", 0);
  int is_written = status == 0 && unit_test_stream_holds(stream, line, sizeof(line) - 1);
  json_destroy(value);
  int close_status = file_close(stream);
  if (close_status != 0 || is_refused == is_written) {
    return ALLOCATOR_JOB_WRONG;
  }
  return (is_written != 0) ? ALLOCATOR_JOB_DONE : ALLOCATOR_JOB_FAILED;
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
  char *text = json_encode(value);
  allocator_free(text);
  json_destroy(value);
  return (text != NULL) ? ALLOCATOR_JOB_DONE : ALLOCATOR_JOB_FAILED;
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
 * @return int
 *   The number of checks that failed.
 */
static int check_job(const struct memory_job *job) {
  size_t file_count = count_requests(job->run_file);
  size_t json_count = count_requests(job->run_json);
  printf("Requests for memory by %s: %zu of its own, %zu of libfile, %zu of libjson.\n", job->subject, job->own_request_count, file_count, json_count);
  struct allocator_counter *counter = allocator_counter_of_program();
  const struct allocator_counter_job counted_job = {.run = job->run, .request_count = job->own_request_count + file_count + json_count};
  char text[ALLOCATOR_COUNTER_TEXT_SIZE];
  int is_right = allocator_counter_fail_both_ways(counter, &counted_job, text, sizeof(text));
  return unit_test_report(job->subject, is_right, text);
}

/**
 * Check that a line far over the limit isn't kept: besides the reader itself, it takes the memory
 * that libfile needs to refuse it, and not that of the whole line.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_refused_line(void) {
  char line[LINE_SIZE];
  write_long_line(line);
  FILE *stream = unit_test_open_text(line, LINE_SIZE - 1);
  const struct allocator_counter *counter = allocator_counter_of_program();
  size_t first_count = allocator_counter_calls(counter);
  enum file_line_status line_status = read_line_alone(LETTER_COUNT / 10);
  size_t earlier_count = allocator_counter_calls(counter);
  size_t line_count = earlier_count - first_count;
  struct ndjson_reader *reader = ndjson_reader_create(stream, LETTER_COUNT / 10);
  struct json *value = NULL;
  enum ndjson_status status = ndjson_read_record(reader, &value);
  size_t request_count = allocator_counter_calls(counter) - earlier_count;
  json_destroy(value);
  ndjson_reader_destroy(reader);
  int close_status = file_close(stream);
  int is_refused = line_status == FILE_FAILURE && status == NDJSON_FAILURE && close_status == 0;
  return unit_test_report("ndjson_read_record()", is_refused != 0 && request_count == 1 + line_count, "a line over the limit isn't kept");
}

/** {@inheritdoc} */
int run_allocation_unit_tests(void) {
  // A reader takes one block. The lines and the values are those of libfile and libjson.
  static const struct memory_job jobs[] = {
    {.subject = "ndjson_reader_create()", .run = create_reader, .run_json = NULL, .run_file = NULL, .own_request_count = 1},
    {.subject = "ndjson_read_record() with a long line", .run = read_long_line, .run_json = decode_long_line, .run_file = read_whole_line, .own_request_count = 1},
    {.subject = "ndjson_write_record()", .run = write_string, .run_json = encode_string, .run_file = NULL, .own_request_count = 0},
  };
  int failure_count = 0;
  for (size_t i = 0; i < sizeof(jobs) / sizeof(jobs[0]); i++) {
    failure_count += check_job(&jobs[i]);
  }
  failure_count += check_refused_line();
  return (failure_count == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
