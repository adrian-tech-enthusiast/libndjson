# Upgrading libndjson

What a program has to change for each new major version of libndjson, with the newest first.

## From version 2 to version 3

Each function says now with the type of its answer how it ended, and a refusal has its parts in a
`struct ndjson_error`. The compiler finds each of these places:

| Version 2 | Version 3 |
|---|---|
| `ndjson_reader_create()`, a loop over `ndjson_read_record()`, `json_destroy()` for each value, `ndjson_reader_destroy()` | `ndjson_read_all(stream, limit, NDJSON_LAST_LINE_BREAK_NOT_NEEDED, visit, context, &error)`. The body of the loop becomes the function `visit`, and the library frees each value after it |
| `ndjson_reader_line(reader)` | the parameter `line` of this function, and `error.line` after a refusal |
| `ndjson_reader_error(reader)`, a sentence | `error.reason` without its place, or `ndjson_error_text(&error, text)` for the same sentence as before |
| `NDJSON_RECORD`, `NDJSON_END`, `NDJSON_FAILURE` | `NDJSON_OK` at the end of the file, and a status for each kind of refusal |
| `ndjson_write_record(file, value) != 0`, with `errno` | `ndjson_write_record(file, value, &error) != NDJSON_OK`, with `error.system_error` |
| `file_extend()`, `ndjson_write_record()` and `file_close()` for one value | the same three, or `ndjson_add_record(path, value, FILE_NOT_SYNCED, &error)`, which also takes the lock of the file |

`NDJSON_LAST_LINE_BREAK_NOT_NEEDED` takes each file that version 2 took. When the writer of your
files ends each line, pass `NDJSON_LAST_LINE_BREAK_NEEDED`: a file whose last line was cut off is
refused then with `NDJSON_OPEN_LINE`. `NDJSON_NO_LIMIT` is a name for `SIZE_MAX`.

A loop that leaves early gives back anything but `NDJSON_OK` from its function. The call then ends
with `NDJSON_CALLBACK_FAILED`, and the file stands at the start of the next line.

The values are those of libjson 6, and `ndjson.h` includes only its header `json_tree.h`. So a
program that finds or decodes values includes `json.h` itself.
[Its UPGRADING.md](https://github.com/adrian-tech-enthusiast/libjson/blob/main/UPGRADING.md) says
what changes there, and
[the one of libfile](https://github.com/adrian-tech-enthusiast/libfile/blob/main/UPGRADING.md) what
changes for `file_extend()`.

The compiler finds nothing here:

- **A number is written as short as it can be:** `0.1`, where version 2 wrote `0.10000000000000001`.
  It is libjson 6 that does it, and both read back as the same `double`.
- **One reason of libjson has other words:** "a name in double quotes is expected here", where it
  said "a key".
- **A stream that was set to wide characters** is refused with `NDJSON_BAD_ARGUMENT`. In version 2
  it read like an empty file.
- **`errno`** is no part of an answer any more.

## From version 1 to version 2

The values are those of libjson 5. [Its
UPGRADING.md](https://github.com/adrian-tech-enthusiast/libjson/blob/main/UPGRADING.md#from-version-4-to-version-5)
says what your program changes for them. The functions of this library keep their names and their
arguments, so the compiler finds nothing here. But these calls answer otherwise:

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
