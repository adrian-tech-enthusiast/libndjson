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
 * @brief The test program: it runs each group of tests in a folder of its own.
 */

#include <stdlib.h>
#include <allocator_counter.h>
#include <test.h>
#include "allocation_unit_tests.h"
#include "damage_unit_tests.h"
#include "random_unit_tests.h"
#include "reader_unit_tests.h"
#include "unreadable_unit_tests.h"
#include "write_record_unit_tests.h"

/**
 * Run every group. None may leave a block of memory, an open file or a file in the folder.
 *
 * @return int
 *   EXIT_SUCCESS when every check passed; otherwise EXIT_FAILURE.
 */
int main(void) {
  struct allocator_counter *counter = allocator_counter_of_program();
  if (allocator_counter_install(counter) != 0) {
    (void)unit_test_report("the counter", 0, "stands before malloc()"); // The program ends with a failure anyway.
    return EXIT_FAILURE;
  }
  if (unit_test_enter_folder("build") != 0) {
    return EXIT_FAILURE;
  }
  static const struct unit_test_group groups[] = {
    {"writing a value", run_write_record_unit_tests},
    {"the reader", run_reader_unit_tests},
    {"files that can't be read", run_unreadable_unit_tests},
    {"damaged copies of a text", run_damage_unit_tests},
    {"random values and texts", run_random_unit_tests},
    {"missing memory", run_allocation_unit_tests},
  };
  int status = unit_test_run_groups(groups, sizeof(groups) / sizeof(groups[0]), allocator_counter_blocks_of_context, counter);
  int folder_status = unit_test_leave_folder();
  return (folder_status == 0) ? status : EXIT_FAILURE;
}
