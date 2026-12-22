#include <stdlib.h>
#include <string.h>
#include "../include/ndjson.h"

/**
 * Write a text that takes one line, and an LF after it.
 *
 * @param FILE *stream
 *   Where the line goes.
 * @param const char *text
 *   The text.
 *
 * @return int
 *   0 on success. 1 when the text holds a line break, with nothing written; 1
 *   when a write fails.
 */
static int write_line(FILE *stream, const char *text) {
  // A reader would take the two parts for two values.
  const char *line_break = strpbrk(text, "\r\n");
  if (line_break != NULL) {
    return 1;
  }
  if (fputs(text, stream) == EOF) {
    return 1;
  }
  if (fputc('\n', stream) == EOF) {
    return 1;
  }
  return 0;
}

/** {@inheritdoc} */
int ndjson_write_record(FILE *stream, struct json *value) {
  if ((stream == NULL) || (value == NULL)) {
    return 1;
  }
  // The whole value is encoded before the first byte is written.
  char *text = json_encode(value);
  if (text == NULL) {
    return 1;
  }
  int write_status = write_line(stream, text);
  free(text);
  return write_status;
}
