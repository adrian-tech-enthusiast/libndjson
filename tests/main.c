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
 * @file main.c
 * @brief Run every group of tests, each one in a folder of its own.
 */

#include <stddef.h>
#include <allocator_counter_groups.h>
#include <test.h>
#include "add_record_unit_tests.h"
#include "allocation_unit_tests.h"
#include "damage_unit_tests.h"
#include "error_unit_tests.h"
#include "random_unit_tests.h"
#include "read_all_unit_tests.h"
#include "unreadable_unit_tests.h"
#include "write_record_unit_tests.h"

/**
 * The groups, in the order in which they run. None may leave a block of memory, an open file or a
 * file in the folder.
 */
static const struct unit_test_group groups[] = {
  {"writing a value", run_write_record_unit_tests, "build"},
  {"adding a value to a file", run_add_record_unit_tests, "build"},
  {"reading a file", run_read_all_unit_tests, "build"},
  {"files that can't be read", run_unreadable_unit_tests, "build"},
  {"damaged copies of a text", run_damage_unit_tests, "build"},
  {"random values and texts", run_random_unit_tests, "build"},
  {"the errors and their sentences", run_error_unit_tests, NULL},
  {"missing memory", run_allocation_unit_tests, "build"},
};

/**
 * Run the tests.
 *
 * @return int
 *   EXIT_SUCCESS when every check passed; otherwise EXIT_FAILURE.
 */
int main(void) {
  return allocator_counter_run_groups(groups, sizeof(groups) / sizeof(groups[0]));
}
