/**
 * @file ndjson.h
 * @brief Write NDJSON files, one JSON value on each line.
 */
#ifndef NDJSON_H
#define NDJSON_H

#include <stdio.h>
#include <json.h>

/**
 * Write one value on one line, and end the line with an LF.
 *
 * @param FILE *stream
 *   Where the line goes. The caller opens and closes it. When the disk is full,
 *   the error may show only in fclose().
 * @param struct json *value
 *   The value. It stays the caller's, and isn't changed.
 *
 * @return int
 *   0 on success. 1 when an argument is NULL, or the value can't be encoded on
 *   one line, with nothing written; 1 when a write fails.
 */
int ndjson_write_record(FILE *stream, struct json *value);

#endif // NDJSON_H
