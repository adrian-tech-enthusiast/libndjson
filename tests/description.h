/**
 * @file description.h
 * @brief Describes the values that a reader gives, in a form that a test can compare.
 */
#ifndef DESCRIPTION_H
#define DESCRIPTION_H

#include "../include/ndjson.h"

/**
 * The room for the description of a text's values: more than any test needs.
 */
#define MAX_DESCRIPTION_LENGTH 256

/**
 * Values in a form that a test can compare: 1:{"id":7} 2:[1] is an object on
 * line 1 and an array on line 2.
 */
struct description {

  /**
   * The text, which ends in a zero byte.
   *
   * @var char text[MAX_DESCRIPTION_LENGTH].
   */
  char text[MAX_DESCRIPTION_LENGTH];

  /**
   * The number of bytes used.
   *
   * @var size_t length.
   */
  size_t length;
};

/**
 * Read all the values of a reader, and describe them.
 *
 * @param struct ndjson_reader *reader
 *   The reader.
 * @param size_t max_count
 *   The most values to read, so that a reader that never ends doesn't hold the
 *   test.
 * @param struct description *description
 *   Receives the values. A value that comes with the end or a refusal is marked
 *   with a !.
 *
 * @return enum ndjson_status
 *   The last answer; NDJSON_RECORD when there were more values than the most.
 */
enum ndjson_status describe_all(struct ndjson_reader *reader, size_t max_count, struct description *description);

#endif // DESCRIPTION_H
