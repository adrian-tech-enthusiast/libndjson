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
 * @file add_record_unit_tests.h
 * @brief The tests of ndjson_add_record().
 */

#ifndef ADD_RECORD_UNIT_TESTS_H
#define ADD_RECORD_UNIT_TESTS_H

#include <stddef.h>

/**
 * Run the tests of ndjson_add_record().
 *
 * @return size_t
 *   The number of failures.
 */
size_t run_add_record_unit_tests(void);

#endif // ADD_RECORD_UNIT_TESTS_H
