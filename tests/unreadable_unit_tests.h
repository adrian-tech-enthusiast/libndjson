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
 * @file unreadable_unit_tests.h
 * @brief The tests of files that can't be read.
 */

#ifndef UNREADABLE_UNIT_TESTS_H
#define UNREADABLE_UNIT_TESTS_H

/**
 * Run the tests of files that can't be read, from their first line on or from a later one: the
 * refusal has the reason of the system.
 *
 * @return int
 *   EXIT_SUCCESS when all of them pass; otherwise EXIT_FAILURE.
 */
int run_unreadable_unit_tests(void);

#endif // UNREADABLE_UNIT_TESTS_H
