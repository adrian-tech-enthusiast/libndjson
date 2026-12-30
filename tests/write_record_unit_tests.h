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
 * @file write_record_unit_tests.h
 * @brief Tests ndjson_write_record().
 */

#ifndef WRITE_RECORD_UNIT_TESTS_H
#define WRITE_RECORD_UNIT_TESTS_H

/**
 * Run the unit tests of ndjson_write_record(): the bytes of each kind of value,
 * each refusal, and a write that fails at each byte.
 *
 * @return int
 *   EXIT_SUCCESS when all of them pass; otherwise EXIT_FAILURE.
 */
int run_write_record_unit_tests(void);

#endif // WRITE_RECORD_UNIT_TESTS_H
