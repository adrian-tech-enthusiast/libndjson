/**
 * @file allocation_unit_tests.c
 * @brief Lets each allocation of the library fail once, and all from each one on.
 */

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <allocator.h>
#include <test.h>
#include "../include/ndjson.h"
#include "allocation_unit_tests.h"

/**
 * The letters of the long string: more than the room for the first line, so that
 * the room grows while the string is read.
 */
#define LONG_STRING_LENGTH 300

/**
 * The room for a line with the long string: its letters, two quotes, an LF and a
 * zero byte.
 */
#define LONG_LINE_SIZE (LONG_STRING_LENGTH + 4)

/**
 * The room for what is said about one job.
 */
#define MAX_NAME_LENGTH 128

/**
 * How a job can end.
 */
enum job_result {

  /**
   * It gave what it should.
   */
  JOB_DONE,

  /**
   * Memory was missing, and the library reported it as its header says.
   */
  JOB_REFUSED,

  /**
   * Anything else.
   */
  JOB_WRONG
};

/**
 * One job that allocates.
 */
struct allocating_job {

  /**
   * The function that allocates.
   *
   * @var const char *subject.
   */
  const char *subject;

  /**
   * What the job is.
   *
   * @var const char *name.
   */
  const char *name;

  /**
   * Does the job, and frees everything.
   *
   * @var enum job_result (*run)(void).
   */
  enum job_result (*run)(void);

  /**
   * Does only what libjson does in the job, and frees everything. NULL when the job
   * doesn't need libjson.
   *
   * @var void (*run_json)(void).
   */
  void (*run_json)(void);

  /**
   * How often the job asks for memory, without libjson.
   *
   * @var size_t own_call_count.
   */
  size_t own_call_count;
};

/**
 * Write the line with the long string.
 *
 * @param char *line
 *   Receives the line. It has room for LONG_LINE_SIZE bytes.
 */
static void write_long_line(char *line) {
  memset(line, 'a', LONG_LINE_SIZE);
  line[0] = '"';
  line[LONG_STRING_LENGTH + 1] = '"';
  line[LONG_STRING_LENGTH + 2] = '\n';
  line[LONG_STRING_LENGTH + 3] = '\0';
}

/**
 * Create a reader, and destroy it.
 *
 * @return enum job_result
 *   How the job ended.
 */
static enum job_result create_reader(void) {
  errno = 0;
  struct ndjson_reader *reader = ndjson_reader_create(stdin, 1);
  if (reader == NULL) {
    return (errno == ENOMEM) ? JOB_REFUSED : JOB_WRONG;
  }
  ndjson_reader_destroy(reader);
  return JOB_DONE;
}

/**
 * Tell whether a reader says that there is no memory, and says it again.
 *
 * @param struct ndjson_reader *reader
 *   The reader, after its first answer.
 *
 * @return int
 *   1 when it does; otherwise 0.
 */
static int is_memory_missing(struct ndjson_reader *reader) {
  struct json *value = NULL;
  enum ndjson_status status = ndjson_read_record(reader, &value);
  if (status != NDJSON_FAILURE || value != NULL) {
    json_destroy(value);
    return 0;
  }
  const char *error = ndjson_reader_error(reader);
  // The first is this library's reason, and the second is libjson's.
  return strcmp(error, "line 1: there is no memory left for the line") == 0 || strcmp(error, "line 1: the memory is missing") == 0;
}

/**
 * Read the long string from an open file.
 *
 * @param FILE *stream
 *   The file, at its start.
 *
 * @return enum job_result
 *   How the job ended.
 */
static enum job_result read_long_string(FILE *stream) {
  struct ndjson_reader *reader = ndjson_reader_create(stream, SIZE_MAX);
  if (reader == NULL) {
    return JOB_REFUSED;
  }
  enum job_result result = JOB_WRONG;
  struct json *value = NULL;
  enum ndjson_status status = ndjson_read_record(reader, &value);
  if (status == NDJSON_RECORD) {
    const char *string = json_node_to_text(value);
    size_t length = (string != NULL) ? strlen(string) : 0;
    result = (length == LONG_STRING_LENGTH) ? JOB_DONE : JOB_WRONG;
  } else if (status == NDJSON_FAILURE) {
    result = is_memory_missing(reader) ? JOB_REFUSED : JOB_WRONG;
  } else {
    printf("  The file ends before its first line.\n");
  }
  json_destroy(value);
  ndjson_reader_destroy(reader);
  return result;
}

/**
 * Write the long string to a file, and read it.
 *
 * @return enum job_result
 *   How the job ended.
 */
static enum job_result read_long_file(void) {
  char line[LONG_LINE_SIZE];
  write_long_line(line);
  FILE *stream = unit_test_open_text(line, LONG_LINE_SIZE - 1);
  if (stream == NULL) {
    return JOB_WRONG;
  }
  enum job_result result = read_long_string(stream);
  fclose(stream);
  return result;
}

/**
 * Decode the long string.
 */
static void decode_long_string(void) {
  char line[LONG_LINE_SIZE];
  write_long_line(line);
  // The reader leaves the LF out.
  line[LONG_STRING_LENGTH + 2] = '\0';
  struct json *value = json_decode(line);
  json_destroy(value);
}

/**
 * Write a string to an empty file. When it can't be written, the file must stay
 * empty.
 *
 * @return enum job_result
 *   How the job ended.
 */
static enum job_result write_string(void) {
  FILE *stream = unit_test_open_text("", 0);
  if (stream == NULL) {
    return JOB_WRONG;
  }
  struct json *value = json_string("Quito");
  errno = 0;
  int status = ndjson_write_record(stream, value);
  // Without the memory for the value itself, there is nothing to write.
  int expected_error = (value != NULL) ? ENOMEM : EINVAL;
  int is_refused = status == 1 && errno == expected_error && ftell(stream) == 0;
  static const char line[] = "\"Quito\"\n";
  int is_written = status == 0 && unit_test_stream_holds(stream, line, sizeof(line) - 1);
  json_destroy(value);
  fclose(stream);
  if (is_written != 0) {
    return JOB_DONE;
  }
  return (is_refused != 0) ? JOB_REFUSED : JOB_WRONG;
}

/**
 * Make and encode the string that write_string() writes.
 */
static void encode_string(void) {
  struct json *value = json_string("Quito");
  char *encoded_text = json_encode(value);
  allocator_free(encoded_text);
  json_destroy(value);
}

/**
 * Do one job with enough memory, and then with each of its allocations failing.
 *
 * @param const struct allocating_job *job
 *   The job.
 * @param struct allocator_counter *counter
 *   The counter that is set as the allocator. It has no block now.
 *
 * @return int
 *   The number of checks that failed: 0 or 1.
 */
static int check_job(const struct allocating_job *job, struct allocator_counter *counter) {
  size_t earlier_call_count = allocator_counter_calls(counter);
  if (job->run_json != NULL) {
    job->run_json();
  }
  size_t json_call_count = allocator_counter_calls(counter) - earlier_call_count;
  enum job_result result = job->run();
  size_t call_count = allocator_counter_calls(counter) - earlier_call_count - json_call_count;
  int is_as_expected = result == JOB_DONE && call_count == job->own_call_count + json_call_count;
  for (size_t i = 1; i <= call_count; i++) {
    allocator_counter_fail_once(counter, i);
    enum job_result result_of_one = job->run();
    allocator_counter_fail_from(counter, i);
    enum job_result result_of_all = job->run();
    allocator_counter_fail_none(counter);
    size_t block_count = allocator_counter_blocks(counter);
    if (result_of_one != JOB_REFUSED || result_of_all != JOB_REFUSED || block_count != 0) {
      printf("  Allocation %zu fails: results %d and %d, and %zu blocks are left.\n", i, (int)result_of_one, (int)result_of_all, block_count);
      is_as_expected = 0;
    }
  }
  char name[MAX_NAME_LENGTH];
  snprintf(name, sizeof(name), "%s, %zu allocations with %zu of libjson, and each one failed in turn", job->name, call_count, json_call_count);
  return unit_test_report(job->subject, is_as_expected, name);
}

/**
 * Check that a line far over the limit isn't kept.
 *
 * @param struct allocator_counter *counter
 *   The counter that is set as the allocator.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_long_line(struct allocator_counter *counter) {
  char line[LONG_LINE_SIZE];
  write_long_line(line);
  FILE *stream = unit_test_open_text(line, LONG_LINE_SIZE - 1);
  if (stream == NULL) {
    return unit_test_report("ndjson_read_record()", 0, "a temporary file can't be made");
  }
  size_t earlier_call_count = allocator_counter_calls(counter);
  struct ndjson_reader *reader = ndjson_reader_create(stream, LONG_STRING_LENGTH / 10);
  struct json *value = NULL;
  enum ndjson_status status = ndjson_read_record(reader, &value);
  size_t call_count = allocator_counter_calls(counter) - earlier_call_count;
  json_destroy(value);
  ndjson_reader_destroy(reader);
  fclose(stream);
  // One for the reader and one for the line, which never grows.
  return unit_test_report("ndjson_read_record()", status == NDJSON_FAILURE && call_count == 2, "a line over the limit isn't kept");
}

/** {@inheritdoc} */
int run_allocation_unit_tests(struct allocator_counter *counter) {
  // A reader takes one block. The long line takes one too, which grows twice.
  const struct allocating_job jobs[] = {
    {"ndjson_reader_create()", "a reader", create_reader, NULL, 1},
    {"ndjson_read_record()", "a long line", read_long_file, decode_long_string, 4},
    {"ndjson_write_record()", "a string", write_string, encode_string, 0}
  };
  int failures = 0;
  for (size_t i = 0; i < sizeof(jobs) / sizeof(jobs[0]); i++) {
    failures += check_job(&jobs[i], counter);
  }
  failures += check_long_line(counter);
  if (failures > 0) {
    printf("%d checks without memory failed.\n", failures);
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
