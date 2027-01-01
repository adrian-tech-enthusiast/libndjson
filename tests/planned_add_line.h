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
 * @file planned_add_line.h
 * @brief Let file_add_line() of libfile answer what a test wants, without touching a file.
 *
 * Some of its answers come from a drive that no test machine has. The test program is linked with
 * --wrap=file_add_line, so each call goes through __wrap_file_add_line() first.
 */

#ifndef PLANNED_ADD_LINE_H
#define PLANNED_ADD_LINE_H

#include <file_options.h>
#include <file_status_codes.h>

/**
 * Plan the answer of the next call. The ones behind it work as always.
 *
 * @param enum file_status status
 *   The status that it gives.
 * @param int system_error
 *   The number of the system that it gives.
 */
void plan_add_line(enum file_status status, int system_error);

/**
 * Give what the last call was told about the disk.
 *
 * @return enum file_sync
 *   Its third argument.
 */
enum file_sync last_sync(void);

#endif // PLANNED_ADD_LINE_H
