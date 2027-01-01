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
 * @file random_values.c
 * @brief Random JSON values, as the texts that libjson writes for them.
 */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "random_values.h"

/**
 * How deep random arrays and objects may lie inside each other.
 */
#define MOST_LEVELS 4

/**
 * The most parts of a random array or object, and the most pieces of a random string.
 */
#define MOST_PARTS 3

/**
 * The room for a key: with a number of 20 digits, it takes 27 bytes and a zero byte.
 */
#define KEY_SIZE 28

/**
 * The random values that have no parts.
 */
static const char *const partless_values[] = {"null", "true", "false", "0", "7", "-12", "2850", "2.5", "-0.125", "\"\"", "{}", "[]"};

/**
 * What the random strings are made of. The escapes are as libjson writes them.
 */
static const char *const pieces[] = {"a", "bc", " ", ",", ":", "[", "}", "1", "\xC3\xA9", "\xE2\x82\xAC", "\\n", "\\r", "\\t", "\\\"", "\\\\", "\\u0001"};

/**
 * An array or an object that isn't complete yet.
 */
struct open_container {

  /**
   * True for an object, whose parts have keys; false for an array.
   *
   * @var bool is_object.
   */
  bool is_object;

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
 * Add a text to a random value, or mark the value when there is no room for it.
 *
 * @param struct random_value *value
 *   The value.
 * @param const char *text
 *   The text.
 */
static void append(struct random_value *value, const char *text) {
  size_t length = strlen(text);
  if (length >= sizeof(value->text) - value->length) {
    value->is_too_long = true;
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
 * @param struct prng *prng
 *   The generator.
 */
static void append_string(struct random_value *value, struct prng *prng) {
  uint64_t piece_count = prng_next_below(prng, MOST_PARTS + 1);
  append(value, "\"");
  for (uint64_t i = 0; i < piece_count; i++) {
    uint64_t kind = prng_next_below(prng, sizeof(pieces) / sizeof(pieces[0]));
    append(value, pieces[kind]);
  }
  append(value, "\"");
}

/**
 * Add a random value without parts or a random string, or open an array or an object.
 *
 * @param struct random_value *value
 *   The value.
 * @param struct prng *prng
 *   The generator.
 * @param struct open_container *containers
 *   The open containers, the innermost one last. There is room for MOST_LEVELS.
 * @param size_t open_count
 *   How many are open.
 *
 * @return size_t
 *   How many are open now.
 */
static size_t append_next(struct random_value *value, struct prng *prng, struct open_container *containers, size_t open_count) {
  uint64_t type = prng_next_below(prng, 4);
  if (type == 0 || open_count == MOST_LEVELS) {
    uint64_t kind = prng_next_below(prng, sizeof(partless_values) / sizeof(partless_values[0]));
    append(value, partless_values[kind]);
    return open_count;
  }
  if (type == 1) {
    append_string(value, prng);
    return open_count;
  }
  bool is_object = (type == 2);
  size_t part_count = (size_t)prng_next_below(prng, MOST_PARTS + 1);
  append(value, is_object ? "{" : "[");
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
  if (container->is_object) {
    char key[KEY_SIZE];
    (void)snprintf(key, sizeof(key), "\"key %zu\":", container->written_count); // The room is enough for each number.
    append(value, key);
  }
}

/** {@inheritdoc} */
void random_value_make(struct prng *prng, struct random_value *value) {
  value->text[0] = '\0';
  value->length = 0;
  value->is_too_long = false;
  struct open_container containers[MOST_LEVELS];
  size_t open_count = append_next(value, prng, containers, 0);
  while (open_count > 0) {
    struct open_container *innermost = &containers[open_count - 1];
    if (innermost->written_count == innermost->part_count) {
      append(value, innermost->is_object ? "}" : "]");
      open_count--;
    } else {
      append_part_start(value, innermost);
      innermost->written_count++;
      open_count = append_next(value, prng, containers, open_count);
    }
  }
}
