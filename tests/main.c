#include <stdio.h>
#include <stdlib.h>
#include <allocator.h>
#include <allocator_counter.h>
#include "allocation_unit_tests.h"
#include "line_reader_unit_tests.h"
#include "random_unit_tests.h"
#include "reader_unit_tests.h"
#include "write_record_unit_tests.h"

/**
 * Run every unit test, and check after each group that no block is left.
 *
 * @return int
 *   EXIT_SUCCESS when all of them pass; otherwise EXIT_FAILURE.
 */
int main(void) {
  // The counter stands before malloc(), and has to stay as long as the program
  // uses memory.
  static struct allocator_counter counter;
  if (allocator_counter_start(&counter, NULL) != 0) {
    printf("[Failed] The counter could not be started.\n");
    return EXIT_FAILURE;
  }
  const struct allocator counting_allocator = allocator_counter_functions(&counter);
  if (allocator_set(&counting_allocator) != 0) {
    printf("[Failed] The counter could not be set as the allocator.\n");
    return EXIT_FAILURE;
  }

  int (*groups[])(void) = {
    run_write_record_unit_tests,
    run_reader_unit_tests,
    run_random_unit_tests
  };
  for (size_t i = 0; i < sizeof(groups) / sizeof(groups[0]); i++) {
    int status = groups[i]();
    size_t block_count = allocator_counter_blocks(&counter);
    if (block_count != 0) {
      printf("[Failed] After test group %zu, %zu blocks are left.\n", i + 1, block_count);
    }
    if ((status != EXIT_SUCCESS) || (block_count != 0)) {
      return EXIT_FAILURE;
    }
  }

  // These two make allocations fail.
  if (run_line_reader_unit_tests(&counter) != EXIT_SUCCESS) {
    return EXIT_FAILURE;
  }
  return run_allocation_unit_tests(&counter);
}
