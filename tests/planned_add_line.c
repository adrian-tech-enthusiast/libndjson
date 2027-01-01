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
 * @file planned_add_line.c
 * @brief Let file_add_line() of libfile answer what a test wants, without touching a file.
 */

#include <stddef.h>
#include <file_options.h>
#include <file_status_codes.h>
#include "planned_add_line.h"

/**
 * The status that the next call gives. FILE_OK for a call that works as always.
 */
static enum file_status planned_status = FILE_OK;

/**
 * The number of the system that the next call gives.
 */
static int planned_error;

/**
 * What the last call was told about the disk.
 */
static enum file_sync used_sync = FILE_NOT_SYNCED;

/** {@inheritdoc} */
void plan_add_line(enum file_status status, int system_error) {
  planned_status = status;
  planned_error = system_error;
}

/** {@inheritdoc} */
enum file_sync last_sync(void) {
  return used_sync;
}

/**
 * Call the real file_add_line().
 *
 * @param const char *path
 *   The path of the file.
 * @param const char *line
 *   The line.
 * @param enum file_sync sync
 *   Whether to wait for the disk.
 * @param int *system_error_out
 *   Receives the number of the system. It may be NULL.
 *
 * @return enum file_status
 *   What it gives.
 */
enum file_status __real_file_add_line(const char *path, const char *line, enum file_sync sync, int *system_error_out);

/**
 * Add a line to a file, or answer as planned.
 *
 * @param const char *path
 *   The path of the file.
 * @param const char *line
 *   The line.
 * @param enum file_sync sync
 *   Whether to wait for the disk.
 * @param int *system_error_out
 *   Receives the number of the system. It may be NULL.
 *
 * @return enum file_status
 *   What the real one gives, or the planned status.
 */
enum file_status __wrap_file_add_line(const char *path, const char *line, enum file_sync sync, int *system_error_out);

/** {@inheritdoc} */
enum file_status __wrap_file_add_line(const char *path, const char *line, enum file_sync sync, int *system_error_out) {
  used_sync = sync;
  if (planned_status == FILE_OK) {
    return __real_file_add_line(path, line, sync, system_error_out);
  }
  enum file_status status = planned_status;
  planned_status = FILE_OK;
  if (system_error_out != NULL) {
    *system_error_out = planned_error;
  }
  return status;
}
