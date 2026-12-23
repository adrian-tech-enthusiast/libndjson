/**
 * For fmemopen(): 200,000 files on a disk would take minutes.
 */
#define _POSIX_C_SOURCE 200809L

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <allocator.h>
#include "../src/reader.h"
#include "description.h"
#include "random_unit_tests.h"
#include "report.h"

/**
 * Where the random numbers start. Any number but 0 will do; a fixed one makes
 * every run the same.
 */
#define SEED 20261222

/**
 * The number of random values.
 */
#define VALUE_COUNT 5000

/**
 * How deep random arrays and objects may lie inside each other.
 */
#define MAX_DEPTH 4

/**
 * The most parts of a random array or object, and the most pieces of a random
 * string.
 */
#define MAX_PART_COUNT 3

/**
 * The room for a random value: more than the parts and the depth above make.
 */
#define VALUE_SIZE 4096

/**
 * The number of random texts.
 */
#define TEXT_COUNT 100000

/**
 * The most bytes in a random text.
 */
#define MAX_RANDOM_LENGTH 12

/**
 * The largest of the small blocks that a random text is read in.
 */
#define MAX_BLOCK_SIZE 5

/**
 * The fewest random texts that must be read to their end with a value, and that
 * must be refused: less would mean that they test only one side.
 */
#define MIN_TEXT_COUNT 5000

/**
 * A random value, as the text that a line holds.
 */
struct random_value {

  /**
   * The text.
   *
   * @var char text[VALUE_SIZE].
   */
  char text[VALUE_SIZE];

  /**
   * The number of bytes in it.
   *
   * @var size_t length.
   */
  size_t length;

  /**
   * 1 when a part didn't fit, and is missing; otherwise 0.
   *
   * @var int is_too_long.
   */
  int is_too_long;
};

/**
 * The random values that have no parts.
 */
static const char *const scalars[] = {"null", "true", "false", "0", "7", "-12", "2850", "2.5", "-0.125", "\"\"", "{}", "[]"};

/**
 * What the random strings are made of. The escapes are as libjson writes them.
 */
static const char *const pieces[] = {"a", "bc", " ", ",", ":", "[", "}", "1", "\xC3\xA9", "\xE2\x82\xAC", "\\n", "\\r", "\\t", "\\\"", "\\\\", "\\u0001"};

/**
 * The parts of the random texts. The ones that make values are there several
 * times, so that enough of the texts are read to their end.
 */
static const char text_bytes[] = {'1', '1', '1', '2', '2', '2', '[', '[', ']', ']', ',', '"', ' ', '\n', '\n', '\n', '\n', '\r', '\0', '{', '}', ':'};

/**
 * Give the next random number, with the xorshift method of George Marsaglia.
 *
 * @param uint32_t *state
 *   The last number, which this one replaces.
 * @param size_t count
 *   How many numbers to choose from.
 *
 * @return size_t
 *   A number from 0 to count - 1.
 */
static size_t choose(uint32_t *state, size_t count) {
  uint32_t number = *state;
  number ^= number << 13;
  number ^= number >> 17;
  number ^= number << 5;
  *state = number;
  return number % count;
}

/**
 * Add a text to a random value, or mark the value when there is no room for it.
 *
 * @param struct random_value *value
 *   The value.
 * @param const char *text
 *   The text.
 */
static void append(struct random_value *value, const char *text) {
  size_t length = strlen(text);
  if (length >= (sizeof(value->text) - value->length)) {
    value->is_too_long = 1;
    return;
  }
  memcpy(value->text + value->length, text, length + 1);
  value->length += length;
}

/**
 * Add a random string.
 *
 * @param struct random_value *value
 *   The value.
 * @param uint32_t *state
 *   The random numbers.
 */
static void append_string(struct random_value *value, uint32_t *state) {
  size_t piece_kinds = sizeof(pieces) / sizeof(pieces[0]);
  size_t piece_count = choose(state, MAX_PART_COUNT + 1);
  append(value, "\"");
  for (size_t i = 0; i < piece_count; i++) {
    size_t kind = choose(state, piece_kinds);
    append(value, pieces[kind]);
  }
  append(value, "\"");
}

/**
 * Add a random value of any type, as libjson writes it.
 *
 * @param struct random_value *value
 *   The value.
 * @param uint32_t *state
 *   The random numbers. The same state gives the same value.
 * @param int depth
 *   How deep the value lies, from 0.
 */
static void append_value(struct random_value *value, uint32_t *state, int depth) {
  size_t type = choose(state, 4);
  if ((type == 0) || (depth == MAX_DEPTH)) {
    size_t kind = choose(state, sizeof(scalars) / sizeof(scalars[0]));
    append(value, scalars[kind]);
    return;
  }
  if (type == 1) {
    append_string(value, state);
    return;
  }
  int is_object = (type == 2);
  size_t part_count = choose(state, MAX_PART_COUNT + 1);
  append(value, (is_object != 0) ? "{" : "[");
  for (size_t i = 0; i < part_count; i++) {
    if (i > 0) {
      append(value, ",");
    }
    if (is_object != 0) {
      char key[16];
      snprintf(key, sizeof(key), "\"key %zu\":", i);
      append(value, key);
    }
    append_value(value, state, depth + 1);
  }
  append(value, (is_object != 0) ? "}" : "]");
}

/**
 * Tell whether a value is the one of a text.
 *
 * @param struct json *value
 *   The value.
 * @param const char *expected
 *   The text.
 *
 * @return int
 *   1 when it is; otherwise 0.
 */
static int is_value(struct json *value, const char *expected) {
  char *text = json_encode(value);
  if (text == NULL) {
    return 0;
  }
  int is_same = (strcmp(text, expected) == 0);
  allocator_free(text);
  return is_same;
}

/**
 * Write the random values.
 *
 * @param FILE *stream
 *   Where they go.
 *
 * @return int
 *   0 on success; 1 when a value can't be made or written.
 */
static int write_values(FILE *stream) {
  uint32_t state = SEED;
  for (size_t i = 0; i < VALUE_COUNT; i++) {
    struct random_value expected = {.length = 0};
    append_value(&expected, &state, 0);
    if (expected.is_too_long == 1) {
      printf("A random value is larger than its room.\n");
      return 1;
    }
    struct json *value = json_decode(expected.text);
    if (value == NULL) {
      return 1;
    }
    int status = ndjson_write_record(stream, value);
    json_destroy(value);
    if (status != 0) {
      return 1;
    }
  }
  return 0;
}

/**
 * Read the random values back, and compare each one with its text.
 *
 * @param FILE *stream
 *   The file that holds them.
 *
 * @return size_t
 *   The number of values that came back as they were, each on its line; one less
 *   when the file doesn't end after the last one.
 */
static size_t count_values_back(FILE *stream) {
  uint32_t state = SEED;
  size_t count = 0;
  int is_same = 1;
  struct ndjson_reader *reader = ndjson_reader_create(stream, SIZE_MAX);
  while ((count < VALUE_COUNT) && (is_same != 0)) {
    struct random_value expected = {.length = 0};
    append_value(&expected, &state, 0);
    struct json *value = NULL;
    enum ndjson_status status = ndjson_read_record(reader, &value);
    size_t line = ndjson_reader_line(reader);
    is_same = (status == NDJSON_RECORD) && (line == count + 1) && (is_value(value, expected.text) != 0);
    json_destroy(value);
    count += (size_t)is_same;
  }
  struct json *value = NULL;
  enum ndjson_status last_status = ndjson_read_record(reader, &value);
  json_destroy(value);
  ndjson_reader_destroy(reader);
  return (last_status == NDJSON_END) ? count : count - 1;
}

/**
 * Compare the file of the random values with their texts, byte for byte.
 *
 * @param FILE *stream
 *   The file.
 *
 * @return int
 *   1 when it holds each text and an LF, and nothing else; otherwise 0.
 */
static int holds_texts(FILE *stream) {
  uint32_t state = SEED;
  rewind(stream);
  for (size_t i = 0; i < VALUE_COUNT; i++) {
    struct random_value expected = {.length = 0};
    append_value(&expected, &state, 0);
    append(&expected, "\n");
    char line[VALUE_SIZE];
    size_t length = fread(line, 1, expected.length, stream);
    if ((length != expected.length) || (memcmp(line, expected.text, length) != 0)) {
      return 0;
    }
  }
  return (fgetc(stream) == EOF);
}

/**
 * Write random values, and read them back.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_values(void) {
  const char *subject = "ndjson_write_record() and ndjson_read_record()";
  FILE *stream = tmpfile();
  if (stream == NULL) {
    return report_check(subject, 0, "a temporary file can't be made");
  }
  int status = write_values(stream);
  int failures = report_check(subject, (status == 0), "random values are written");
  int is_as_expected = holds_texts(stream);
  failures += report_check(subject, is_as_expected, "each line is the text of its value");
  rewind(stream);
  size_t count = count_values_back(stream);
  failures += report_check(subject, (count == VALUE_COUNT), "random values come back");
  fclose(stream);
  return failures;
}

/**
 * Read a text, and describe what it gives.
 *
 * @param char *text
 *   The text.
 * @param size_t length
 *   The length of the text.
 * @param size_t block_size
 *   The number of bytes to read at a time.
 * @param struct description *description
 *   Receives the values, and the reason of a refusal after them.
 *
 * @return enum ndjson_status
 *   The last answer; NDJSON_RECORD when the text can't be opened.
 */
static enum ndjson_status describe_text(char *text, size_t length, size_t block_size, struct description *description) {
  FILE *stream = fmemopen(text, length, "r");
  if (stream == NULL) {
    return NDJSON_RECORD;
  }
  struct ndjson_reader *reader = ndjson_reader_create_with_block(stream, SIZE_MAX, block_size);
  enum ndjson_status status = describe_all(reader, MAX_RANDOM_LENGTH, description);
  const char *error = ndjson_reader_error(reader);
  size_t room = sizeof(description->text) - description->length;
  snprintf(description->text + description->length, room, " %s", error);
  ndjson_reader_destroy(reader);
  fclose(stream);
  return status;
}

/**
 * Read random texts in small blocks and in one, and compare the answers.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_texts(void) {
  uint32_t state = SEED;
  size_t read_count = 0;
  size_t refused_count = 0;
  size_t difference_count = 0;
  for (size_t i = 0; i < TEXT_COUNT; i++) {
    char text[MAX_RANDOM_LENGTH];
    size_t length = choose(&state, MAX_RANDOM_LENGTH) + 1;
    for (size_t j = 0; j < length; j++) {
      text[j] = text_bytes[choose(&state, sizeof(text_bytes))];
    }
    size_t block_size = choose(&state, MAX_BLOCK_SIZE) + 1;
    struct description in_small_blocks;
    struct description in_one_block;
    enum ndjson_status small_status = describe_text(text, length, block_size, &in_small_blocks);
    enum ndjson_status one_status = describe_text(text, length, MAX_RANDOM_LENGTH, &in_one_block);
    read_count += (one_status == NDJSON_END);
    refused_count += (one_status == NDJSON_FAILURE);
    difference_count += (small_status != one_status) || (strcmp(in_small_blocks.text, in_one_block.text) != 0);
  }
  printf("Of %d random texts, %zu are read and %zu are refused.\n", TEXT_COUNT, read_count, refused_count);
  int failures = report_check("ndjson_read_record()", (difference_count == 0), "random texts, whatever the size of a block");
  int is_both_sided = (read_count >= MIN_TEXT_COUNT) && (refused_count >= MIN_TEXT_COUNT);
  failures += report_check("ndjson_read_record()", is_both_sided, "enough random texts of each kind");
  int is_each_answered = (read_count + refused_count == TEXT_COUNT);
  failures += report_check("ndjson_read_record()", is_each_answered, "each random text is read or refused");
  return failures;
}

/** {@inheritdoc} */
int run_random_unit_tests(void) {
  int failures = check_values();
  failures += check_texts();
  if (failures > 0) {
    printf("%d checks with random values and texts failed.\n", failures);
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
