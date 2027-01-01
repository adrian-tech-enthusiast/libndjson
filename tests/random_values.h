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
 * @file random_values.h
 * @brief Random JSON values, as the texts that libjson writes for them.
 */

#ifndef RANDOM_VALUES_H
#define RANDOM_VALUES_H

#include <stdbool.h>
#include <stddef.h>
#include <prng.h>

/**
 * The room for a random value: more than its parts and its depth can make.
 */
#define RANDOM_VALUE_SIZE 4096

/**
 * A random value.
 */
struct random_value {

  /**
   * Its text.
   *
   * @var char text[RANDOM_VALUE_SIZE].
   */
  char text[RANDOM_VALUE_SIZE];

  /**
   * How many bytes it has.
   *
   * @var size_t length.
   */
  size_t length;

  /**
   * True when a part didn't fit, and is missing.
   *
   * @var bool is_too_long.
   */
  bool is_too_long;
};

/**
 * Make a random value of any type.
 *
 * @param struct prng *prng
 *   The generator.
 * @param struct random_value *value
 *   Receives the value.
 */
void random_value_make(struct prng *prng, struct random_value *value);

#endif // RANDOM_VALUES_H
