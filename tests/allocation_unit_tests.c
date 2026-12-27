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
 * The room for what is said about one job.
 */
#define NAME_SIZE 128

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
   * How often the job asks for memory, without libjson.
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
  fclose(stream);
  return result;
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
 * Do a job again and again, and let one of its requests and all later ones fail.
 *
 * @param const struct memory_job *job
 *   The job.
 * @param size_t request_count
 *   How often it asks for memory.
 *
 * @return int
 *   The number of checks that failed: 0 or 1.
 */
static int check_no_memory_from(const struct memory_job *job, size_t request_count) {
  struct allocator_counter *counter = allocator_counter_of_program();
  size_t earlier_block_count = allocator_counter_blocks(counter);
  int wrong_count = 0;
  for (size_t request = 1; request <= request_count; request++) {
    allocator_counter_fail_from(counter, request);
    enum allocator_job_result result = job->run(NULL);
    allocator_counter_fail_none(counter);
    size_t block_count = allocator_counter_blocks(counter);
    wrong_count += (result != ALLOCATOR_JOB_FAILED || block_count != earlier_block_count) ? 1 : 0;
  }
  char name[NAME_SIZE];
  (void)snprintf(name, sizeof(name), "each of the %zu requests fails with all after it (%d wrong)", request_count, wrong_count);  // The room is enough for each number.
  return unit_test_report(job->subject, wrong_count == 0, name);
}

/**
 * Do a job with enough memory, and with too little in both ways.
 *
 * @param const struct memory_job *job
 *   The job.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_job(const struct memory_job *job) {
  size_t json_count = count_requests(job->run_json);
  size_t request_count = count_requests(job->run);
  char name[NAME_SIZE];
  (void)snprintf(name, sizeof(name), "asks for memory %zu times itself, and libjson %zu times", job->own_request_count, json_count);  // The room is enough for each number, here and below.
  int is_count_right = request_count == job->own_request_count + json_count;
  int failure_count = unit_test_report(job->subject, is_count_right, name);
  if (is_count_right == 0) {
    return failure_count;
  }
  struct allocator_counter *counter = allocator_counter_of_program();
  struct allocator_counter_report report = allocator_counter_fail_each(counter, job->run, NULL, request_count + 1);
  (void)snprintf(name, sizeof(name), "each of the %zu requests fails alone (%zu wrong, the first is %zu)", request_count, report.wrong_count, report.first_wrong);
  failure_count += unit_test_report(job->subject, report.wrong_count == 0 && report.failed_count == request_count, name);
  return failure_count + check_no_memory_from(job, request_count);
}

/**
 * Check that a line far over the limit isn't kept: the reader and the line ask for memory once,
 * and the line never grows.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_refused_line(void) {
  char line[LINE_SIZE];
  write_long_line(line);
  FILE *stream = unit_test_open_text(line, LINE_SIZE - 1);
  const struct allocator_counter *counter = allocator_counter_of_program();
  size_t earlier_count = allocator_counter_calls(counter);
  struct ndjson_reader *reader = ndjson_reader_create(stream, LETTER_COUNT / 10);
  struct json *value = NULL;
  enum ndjson_status status = ndjson_read_record(reader, &value);
  size_t request_count = allocator_counter_calls(counter) - earlier_count;
  json_destroy(value);
  ndjson_reader_destroy(reader);
  int close_status = file_close(stream);
  int is_right = status == NDJSON_FAILURE && request_count == 2 && close_status == 0;
  return unit_test_report("ndjson_read_record()", is_right, "a line over the limit isn't kept");
}

/** {@inheritdoc} */
int run_allocation_unit_tests(void) {
  // A reader takes one block. The long line takes one too, which grows twice.
  static const struct memory_job jobs[] = {
    {.subject = "ndjson_reader_create()", .run = create_reader, .run_json = NULL, .own_request_count = 1},
    {.subject = "ndjson_read_record() with a long line", .run = read_long_line, .run_json = decode_long_line, .own_request_count = 4},
    {.subject = "ndjson_write_record()", .run = write_string, .run_json = encode_string, .own_request_count = 0},
  };
  int failure_count = 0;
  for (size_t i = 0; i < sizeof(jobs) / sizeof(jobs[0]); i++) {
    failure_count += check_job(&jobs[i]);
  }
  failure_count += check_refused_line();
  return (failure_count == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
