# Upgrading libndjson

What a program has to change for each new major version of libndjson, with the newest first.

## From version 1 to version 2

The values are those of libjson 5.
[Its UPGRADING.md](https://github.com/adrian-tech-enthusiast/libjson/blob/main/UPGRADING.md#from-version-4-to-version-5)
says what your program changes for them.
The functions of this library keep their names and their arguments, so the compiler finds nothing
here. But these calls answer otherwise:

| Call | Version 1 | Version 2 |
|---|---|---|
| `ndjson_write_record()` after a write on the stream that failed | put the value right behind the half line, and returned 0 | returns 1 and writes nothing, with `EIO` in `errno` |
| `ndjson_read_record()` on a stream on which a write has failed | gave the values | refuses the file |
| `ndjson_write_record()` without a stream, and `ndjson_reader_create()` that gives NULL | didn't set `errno` | set it to the reason |

- **After a write that failed,** close the stream, and open the file with `file_extend()` to go on.
  A program that repairs the end of the file itself calls `clearerr()` before it writes on.
- **A file that you add to with `fopen(path, "a")`** can end without a line break. `file_extend()`
  takes its place, as in the example of the README.

Three reasons have other words, for a program that compares them:

| Version 1 | Version 2 |
|---|---|
| `line 1: the file can't be read` | `line 1: the file can't be read: Is a directory`, with the reason of the system |
| `line 2: it holds a zero byte` | `line 2, column 6: JSON has no zero byte` |
| `line 2, column 1: a value is expected here`, for a byte-order mark behind the first line | `line 2, column 1: a byte order mark stands before the JSON text` |
