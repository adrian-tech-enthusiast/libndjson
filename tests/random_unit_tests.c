/**
 * @file random_unit_tests.c
 * @brief Tests the writer and the reader with random values and random texts.
 */

/**
 * For fmemopen(): 200,000 files on a disk would take minutes.
 */
#define _POSIX_C_SOURCE 200809L

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <allocator.h>
#include <test.h>
#include "../include/ndjson.h"
#include "description.h"
#include "random_unit_tests.h"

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
 * The most bytes that a line of a random text may have, when it has a limit.
 */
#define MAX_RANDOM_LIMIT 6

/**
 * The room for what a random text gives.
 */
#define MAX_ANSWER_LENGTH 256

/**
 * The byte-order mark, which some of the random texts start with.
 */
#define BYTE_ORDER_MARK "\xEF\xBB\xBF"

/**
 * The number of its bytes.
 */
#define BYTE_ORDER_MARK_LENGTH 3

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
 * An array or an object of a random value that isn't complete yet.
 */
struct open_container {

  /**
   * 1 for an object, whose parts have keys; 0 for an array.
   *
   * @var int is_object.
   */
  int is_object;

  /**
   * How many parts it gets.
   *
   * @var size_t part_count.
   */
  size_t part_count;

  /**
   * How many of them it has.
   *
   * @var size_t written_count.
   */
  size_t written_count;
};

/**
 * Add a random scalar or a random string, or open an array or an object.
 *
 * @param struct random_value *value
 *   The value.
 * @param uint32_t *state
 *   The state of the generator.
 * @param struct open_container *containers
 *   The open containers, the innermost one last. There is room for MAX_DEPTH.
 * @param size_t open_count
 *   How many are open.
 *
 * @return size_t
 *   How many are open now.
 */
static size_t append_next(struct random_value *value, uint32_t *state, struct open_container *containers, size_t open_count) {
  size_t type = choose(state, 4);
  if (type == 0 || open_count == MAX_DEPTH) {
    size_t kind = choose(state, sizeof(scalars) / sizeof(scalars[0]));
    append(value, scalars[kind]);
    return open_count;
  }
  if (type == 1) {
    append_string(value, state);
    return open_count;
  }
  int is_object = (type == 2);
  size_t part_count = choose(state, MAX_PART_COUNT + 1);
  append(value, (is_object != 0) ? "{" : "[");
  containers[open_count] = (struct open_container){.is_object = is_object, .part_count = part_count};
  return open_count + 1;
}

/**
 * Write what stands in front of the next part of a container: a comma, and a key.
 *
 * @param struct random_value *value
 *   The value.
 * @param const struct open_container *container
 *   The container.
 */
static void append_part_start(struct random_value *value, const struct open_container *container) {
  if (container->written_count > 0) {
    append(value, ",");
  }
  if (container->is_object != 0) {
    // Room for the largest number, which has 20 digits.
    char key[28];
    snprintf(key, sizeof(key), "\"key %zu\":", container->written_count);
    append(value, key);
  }
}

/**
 * Add a random value of any type, as libjson writes it.
 *
 * @param struct random_value *value
 *   The value.
 * @param uint32_t *state
 *   The state of the generator.
 */
static void append_value(struct random_value *value, uint32_t *state) {
  struct open_container containers[MAX_DEPTH];
  size_t open_count = append_next(value, state, containers, 0);
  while (open_count > 0) {
    struct open_container *innermost = &containers[open_count - 1];
    if (innermost->written_count == innermost->part_count) {
      append(value, (innermost->is_object != 0) ? "}" : "]");
      open_count--;
    } else {
      append_part_start(value, innermost);
      innermost->written_count++;
      open_count = append_next(value, state, containers, open_count);
    }
  }
}

/**
 * The first values that SEED gives, in this order. A change to the generator changes
 * one of them, also when every value stays valid.
 */
static const char *const first_values[] = {
  "{\"key 0\":[],\"key 1\":{},\"key 2\":{\"key 0\":[0,[2850,-12]]}}",
  "[2850,{\"key 0\":\"\\r\\n\\\\\"}]",
  "[]",
  "\"[bc\"",
  "[]"
};

/**
 * Check the first values that SEED gives, one by one.
 *
 * @return int
 *   The number of checks that failed.
 */
static int check_first_values(void) {
  uint32_t state = SEED;
  size_t difference_count = 0;
  for (size_t i = 0; i < sizeof(first_values) / sizeof(first_values[0]); i++) {
    struct random_value value = {.length = 0};
    append_value(&value, &state);
    int is_same = value.is_too_long == 0 && strcmp(value.text, first_values[i]) == 0;
    difference_count += (size_t)(is_same == 0);
  }
  return unit_test_report("append_value()", (difference_count == 0), "the first values from the seed, in order");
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
    append_value(&expected, &state);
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
  while (count < VALUE_COUNT && is_same != 0) {
    struct random_value expected = {.length = 0};
    append_value(&expected, &state);
    struct json *value = NULL;
    enum ndjson_status status = ndjson_read_record(reader, &value);
    size_t line = ndjson_reader_line(reader);
    is_same = status == NDJSON_RECORD && line == count + 1 && is_value(value, expected.text);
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
  if (fseek(stream, 0, SEEK_SET) != 0) {
    return 0;
  }
  for (size_t i = 0; i < VALUE_COUNT; i++) {
    struct random_value expected = {.length = 0};
    append_value(&expected, &state);
    append(&expected, "\n");
    char line[VALUE_SIZE];
    size_t length = fread(line, 1, expected.length, stream);
    if (length != expected.length || memcmp(line, expected.text, length) != 0) {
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
    return unit_test_report(subject, 0, "a temporary file can't be made");
  }
  int status = write_values(stream);
  int failures = unit_test_report(subject, (status == 0), "random values are written");
  int is_as_expected = holds_texts(stream);
  failures += unit_test_report(subject, is_as_expected, "each line is the text of its value");
  int seek_status = fseek(stream, 0, SEEK_SET);
  size_t count = count_values_back(stream);
  failures += unit_test_report(subject, seek_status == 0 && count == VALUE_COUNT, "random values come back");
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
 * @param size_t max_line_size
 *   The most bytes a line may take.
 * @param struct description *description
 *   Receives the values, and the line and the reason of the last answer after them.
 *
 * @return enum ndjson_status
 *   The last answer; NDJSON_RECORD when the text can't be opened.
 */
static enum ndjson_status describe_text(char *text, size_t length, size_t max_line_size, struct description *description) {
  FILE *stream = fmemopen(text, length, "r");
  if (stream == NULL) {
    return NDJSON_RECORD;
  }
  struct ndjson_reader *reader = ndjson_reader_create(stream, max_line_size);
  enum ndjson_status status = describe_all(reader, MAX_RANDOM_LENGTH, description);
  size_t line = ndjson_reader_line(reader);
  const char *error = ndjson_reader_error(reader);
  size_t room = sizeof(description->text) - description->length;
  snprintf(description->text + description->length, room, " %zu %s", line, error);
  ndjson_reader_destroy(reader);
  fclose(stream);
  return status;
}

/**
 * Say what a line of a text gives, by the rules of the format.
 *
 * @param const char *line
 *   The line, without its line break and with a zero byte after it.
 * @param size_t length
 *   The number of its bytes.
 * @param size_t line_number
 *   Its number, from 1.
 * @param size_t max_line_size
 *   The most bytes a line may take.
 * @param char *answer
 *   Receives the text of its value, or the reason of the refusal;
 *   MAX_ANSWER_LENGTH bytes fit.
 *
 * @return int
 *   1 when it holds a value; 0 when it is refused.
 */
static int expect_line(const char *line, size_t length, size_t line_number, size_t max_line_size, char *answer) {
  if (length > max_line_size) {
    snprintf(answer, MAX_ANSWER_LENGTH, "line %zu: it is longer than %zu bytes", line_number, max_line_size);
    return 0;
  }
  if (length == 0) {
    snprintf(answer, MAX_ANSWER_LENGTH, "line %zu: it is empty", line_number);
    return 0;
  }
  size_t text_length = strlen(line);
  if (text_length != length) {
    snprintf(answer, MAX_ANSWER_LENGTH, "line %zu, column %zu: JSON has no zero byte", line_number, text_length + 1);
    return 0;
  }
  struct json_error error;
  struct json *value = json_decode_with_error(line, &error);
  if (value == NULL) {
    snprintf(answer, MAX_ANSWER_LENGTH, "line %zu, column %zu: %s", line_number, error.column, error.reason);
    return 0;
  }
  char *text = json_encode(value);
  snprintf(answer, MAX_ANSWER_LENGTH, "%s", text);
  allocator_free(text);
  json_destroy(value);
  return 1;
}

/**
 * Say what a whole text gives: cut it into its lines in memory, which is another
 * way than the reader's.
 *
 * @param const char *text
 *   The text.
 * @param size_t length
 *   The length of the text.
 * @param size_t max_line_size
 *   The most bytes a line may take.
 * @param char *description
 *   Receives the same as describe_text() gives; MAX_ANSWER_LENGTH bytes fit.
 */
static void expect_text(const char *text, size_t length, size_t max_line_size, char *description) {
  size_t start = (length >= BYTE_ORDER_MARK_LENGTH && memcmp(text, BYTE_ORDER_MARK, BYTE_ORDER_MARK_LENGTH) == 0) ? BYTE_ORDER_MARK_LENGTH : 0;
  size_t line_count = 0;
  size_t used = 0;
  int is_value = 1;
  char answer[MAX_ANSWER_LENGTH] = "";
  description[0] = '\0';
  while (start < length && is_value != 0) {
    char line[MAX_RANDOM_LENGTH + 1] = "";
    const char *line_feed = memchr(text + start, '\n', length - start);
    size_t line_length = (line_feed == NULL) ? (length - start) : (size_t)(line_feed - (text + start));
    memcpy(line, text + start, line_length);
    start += line_length + 1;
    if (line_length > 0 && line[line_length - 1] == '\r') {
      line_length--;
      line[line_length] = '\0';
    }
    line_count++;
    is_value = expect_line(line, line_length, line_count, max_line_size, answer);
    if (is_value != 0) {
      const char *separator = (line_count > 1) ? " " : "";
      used += (size_t)snprintf(description + used, MAX_ANSWER_LENGTH - used, "%s%zu:%s", separator, line_count, answer);
    }
  }
  const char *reason = (is_value != 0) ? "" : answer;
  snprintf(description + used, MAX_ANSWER_LENGTH - used, " %zu %s", line_count, reason);
}

/**
 * Make a random text. One in eight starts with a byte-order mark.
 *
 * @param uint32_t *state
 *   The random numbers.
 * @param char *text
 *   Receives the text; MAX_RANDOM_LENGTH bytes fit.
 *
 * @return size_t
 *   The length of the text, at least 1.
 */
static size_t make_text(uint32_t *state, char *text) {
  size_t length = choose(state, MAX_RANDOM_LENGTH) + 1;
  for (size_t i = 0; i < length; i++) {
    text[i] = text_bytes[choose(state, sizeof(text_bytes))];
  }
  size_t kind = choose(state, 8);
  if (kind == 0 && length >= BYTE_ORDER_MARK_LENGTH) {
    memcpy(text, BYTE_ORDER_MARK, BYTE_ORDER_MARK_LENGTH);
  }
  return length;
}

/**
 * Read random texts, half of them with a limit, and compare the answers with the
 * rules.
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
    size_t length = make_text(&state, text);
    size_t limit = choose(&state, 2 * MAX_RANDOM_LIMIT) + 1;
    size_t max_line_size = (limit > MAX_RANDOM_LIMIT) ? SIZE_MAX : limit;
    struct description description;
    char expected[MAX_ANSWER_LENGTH];
    enum ndjson_status status = describe_text(text, length, max_line_size, &description);
    expect_text(text, length, max_line_size, expected);
    read_count += (status == NDJSON_END);
    refused_count += (status == NDJSON_FAILURE);
    if (strcmp(description.text, expected) != 0) {
      difference_count++;
      printf("Text %zu gives \"%s\", and not \"%s\".\n", i, description.text, expected);
    }
  }
  printf("Of %d random texts, %zu are read and %zu are refused.\n", TEXT_COUNT, read_count, refused_count);
  int failures = unit_test_report("ndjson_read_record()", (difference_count == 0), "random texts, as the rules say");
  int is_both_sided = read_count >= MIN_TEXT_COUNT && refused_count >= MIN_TEXT_COUNT;
  failures += unit_test_report("ndjson_read_record()", is_both_sided, "enough random texts of each kind");
  int is_each_answered = (read_count + refused_count == TEXT_COUNT);
  failures += unit_test_report("ndjson_read_record()", is_each_answered, "each random text is read or refused");
  return failures;
}

/** {@inheritdoc} */
int run_random_unit_tests(void) {
  int failures = check_first_values();
  failures += check_values();
  failures += check_texts();
  if (failures > 0) {
    printf("%d checks with random values and texts failed.\n", failures);
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
