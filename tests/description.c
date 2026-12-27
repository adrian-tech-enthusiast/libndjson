/**
 * @file description.c
 * @brief Describes the values that a reader gives.
 */

#include <stdio.h>
#include <string.h>
#include <allocator.h>
#include "description.h"

/**
 * Add a text to a description. What doesn't fit is left out, and the comparison
 * then fails.
 *
 * @param struct description *description
 *   The description.
 * @param const char *text
 *   The text, or NULL for nothing.
 */
static void append(struct description *description, const char *text) {
  if (text == NULL) {
    return;
  }
  size_t length = strlen(text);
  size_t room = sizeof(description->text) - description->length - 1;
  size_t copied_length = (length < room) ? length : room;
  memcpy(description->text + description->length, text, copied_length);
  description->length += copied_length;
  description->text[description->length] = '\0';
}

/** {@inheritdoc} */
enum ndjson_status describe_all(struct ndjson_reader *reader, size_t max_count, struct description *description) {
  description->text[0] = '\0';
  description->length = 0;
  struct json *value = NULL;
  enum ndjson_status status = ndjson_read_record(reader, &value);
  for (size_t i = 0; i < max_count && status == NDJSON_RECORD; i++) {
    char line[32];
    const char *separator = (i > 0) ? " " : "";
    size_t line_number = ndjson_reader_line(reader);
    snprintf(line, sizeof(line), "%s%zu:", separator, line_number);
    append(description, line);
    char *text = json_encode(value);
    append(description, text);
    allocator_free(text);
    json_destroy(value);
    status = ndjson_read_record(reader, &value);
  }
  if (value != NULL) {
    append(description, "!");
    json_destroy(value);
  }
  return status;
}
