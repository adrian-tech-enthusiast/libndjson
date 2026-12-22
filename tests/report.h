#ifndef REPORT_H
#define REPORT_H

/**
 * Print the result of one check.
 *
 * @param const char *subject
 *   The function that was checked, such as "ndjson_write_record()".
 * @param int has_passed
 *   1 when the check passed; otherwise 0.
 * @param const char *name
 *   What was checked.
 *
 * @return int
 *   0 when the check passed; otherwise 1.
 */
int report_check(const char *subject, int has_passed, const char *name);

#endif // REPORT_H
