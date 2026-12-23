#include <stdlib.h>
#include "line_reader_unit_tests.h"
#include "random_unit_tests.h"
#include "reader_unit_tests.h"
#include "write_record_unit_tests.h"

/**
 * Run every unit test.
 *
 * @return int
 *   EXIT_SUCCESS when all of them pass; otherwise EXIT_FAILURE.
 */
int main(void) {
  if (run_write_record_unit_tests() == EXIT_FAILURE) {
    return EXIT_FAILURE;
  }
  if (run_line_reader_unit_tests() == EXIT_FAILURE) {
    return EXIT_FAILURE;
  }
  if (run_reader_unit_tests() == EXIT_FAILURE) {
    return EXIT_FAILURE;
  }
  if (run_random_unit_tests() == EXIT_FAILURE) {
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
