#include <stdio.h>
#include "report.h"

/** {@inheritdoc} */
int report_check(const char *subject, int has_passed, const char *name) {
  if (has_passed == 0) {
    printf("[Failed] %s: %s.\n", subject, name);
    return 1;
  }
  printf("[Passed] %s: %s.\n", subject, name);
  return 0;
}
