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
 * @file error_unit_tests.h
 * @brief The function that runs the tests of the errors and their sentences.
 */

#ifndef ERROR_UNIT_TESTS_H
#define ERROR_UNIT_TESTS_H

#include <stddef.h>

/**
 * Test ndjson_status_text(), ndjson_error_text() and ndjson_refuse_record().
 *
 * @return size_t
 *   The number of failed checks.
 */
size_t run_error_unit_tests(void);

#endif // ERROR_UNIT_TESTS_H
