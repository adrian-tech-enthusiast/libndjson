# libndjson

| **Language** | **Coverage** |
|---|---|
| ![C11](.github/language.svg) | [![coverage](.github/coverage.svg)](https://github.com/adrian-tech-enthusiast/libndjson/actions/workflows/unit-tests.yml) |

A C library that reads and writes NDJSON files: one JSON value on each line, so that a program can
add to a file without reading all of it, and read it back one value at a time. It follows
[NDJSON 1.0.0](https://github.com/ndjson/ndjson-spec), and each value is JSON as
[RFC 8259](https://www.rfc-editor.org/rfc/rfc8259) defines it.

## Features

- **One value at a time:** `ndjson_read_record()` gives the value on the next line, which can be as
  long as your limit. Lines end with an LF or a CRLF, the last one also with nothing, and a UTF-8
  byte-order mark at the start is dropped.
- **Nothing skipped in silence:** an empty line, a line that isn't one JSON value, a zero byte or a
  line over your limit ends the reading with a reason that names the line. A line that isn't JSON
  also names the byte where it goes wrong, and a file that can't be read has the system's reason.
- **Large files:** only one line is in memory at a time, whatever the size of the file.
- **One value, one line:** `ndjson_write_record()` writes a JSON value without spaces and ends its
  line with an LF. A line break in a string is written as `\n` or `\r`.
- **No value glued to another one:** a value that can't be written is refused before its first byte.
  After a write that failed, the stream takes no value any more, and `errno` says why.
- **Built on libjson:** the values are its `struct json`.
- **Your memory:** it comes from liballocator, so your program can replace `malloc()` in one place.

## Standards and papers

| Source | What the library takes from it | Where |
|---|---|---|
| [NDJSON 1.0.0](https://github.com/ndjson/ndjson-spec) (2014), sections 3.1 and 3.2 | one JSON text on each line, ended with an LF; a CRLF is read too | `ndjson_write_record()`, `ndjson_read_record()` |
| [RFC 8259, The JavaScript Object Notation (JSON) Data Interchange Format](https://www.rfc-editor.org/rfc/rfc8259) (IETF, 2017, STD 90) | what one JSON text is; libjson reads and writes it. A reader may ignore a byte-order mark (section 8.1), and this one does at the start of a file | `ndjson_read_record()` |

- **An empty line is refused,** with its number. Section 3.2 of NDJSON lets a reader skip it, and
  says that this should be a setting. Here it is none.
- **Nobody checks that a text is UTF-8,** which section 3.1 of NDJSON and section 8.1 of the RFC ask
  for. The bytes of a string are read and written as they are.
- **The reader takes more than the writer gives:** a last line without a line break, and a CR
  wherever JSON allows a space.

## Requirements

You need a C compiler, such as `gcc` or `clang`. These libraries come first:

| Library | Version | What it does here |
|---|---|---|
| [liballocator](https://github.com/adrian-tech-enthusiast/liballocator#installation) | [3.2.1](https://github.com/adrian-tech-enthusiast/liballocator/releases/tag/v3.2.1) or later | gives the memory, and lets your program replace where it comes from |
| [libjson](https://github.com/adrian-tech-enthusiast/libjson#installation) | [5.0.3](https://github.com/adrian-tech-enthusiast/libjson/releases/tag/v5.0.3) or later | builds the values, reads them from a text and writes them as one |
| [libfile](https://github.com/adrian-tech-enthusiast/libfile#installation) | [3.4.1](https://github.com/adrian-tech-enthusiast/libfile/releases/tag/v3.4.1) or later | reads the lines, and opens a file to add to it |
| [libstr](https://github.com/adrian-tech-enthusiast/libstr#installation) | [5.6.1](https://github.com/adrian-tech-enthusiast/libstr/releases/tag/v5.6.1) or later | finds the byte-order mark at the start of a file; libjson and libfile need it too |

The build also needs this one, which is only a header. `.github/build.sh` fetches it. A program
that uses libndjson doesn't need it:

| Library | Version | What it does here |
|---|---|---|
| [libnum](https://github.com/adrian-tech-enthusiast/libnum#installation) | [1.5.0](https://github.com/adrian-tech-enthusiast/libnum/releases/tag/v1.5.0) or later | the libraries above need it |

## Installation

The newest version is on the
[releases page](https://github.com/adrian-tech-enthusiast/libndjson/releases). After the four
libraries above, these commands install version 2.0.3:

1. Download the library and its header:

   ```bash
   VERSION=v2.0.3
   sudo curl -fL https://github.com/adrian-tech-enthusiast/libndjson/releases/download/$VERSION/libndjson.so -o /usr/local/lib/libndjson.so
   sudo curl -fL https://raw.githubusercontent.com/adrian-tech-enthusiast/libndjson/$VERSION/include/ndjson.h -o /usr/local/include/ndjson.h
   ```

2. Tell the system where it is. The second command prints the path when it is found:

   ```bash
   sudo ldconfig
   ldconfig -p | grep libndjson.so
   ```

To put the library into your program instead, link `libndjson.a` from the same release, and the
other four after it, in this order:

```bash
gcc -o my_program my_program.c libndjson.a libjson.a libfile.a libstr.a liballocator.a
```

To build the library yourself, clone the repository, run `.github/build.sh`, and then
`sudo .github/build.sh install`, which writes to `/usr/local`, or to the folder in `PREFIX`.

## Usage

### Example: read a file

```c
#include <stdio.h>
#include <stdlib.h>
#include <allocator.h>
#include <ndjson.h>

int main(void) {
  // A line may take 65,536 bytes.
  struct ndjson_reader *reader = ndjson_reader_create(stdin, 65536);
  if (reader == NULL) {
    fprintf(stderr, "Error: there is no memory left.\n");
    return EXIT_FAILURE;
  }
  struct json *value = NULL;
  enum ndjson_status status = ndjson_read_record(reader, &value);
  while (status == NDJSON_RECORD) {
    size_t line_number = ndjson_reader_line(reader);
    char *text = json_encode(value);
    printf("Line %zu: %s\n", line_number, (text == NULL) ? "?" : text);
    allocator_free(text);

    // Each value is the caller's.
    json_destroy(value);
    status = ndjson_read_record(reader, &value);
  }
  if (status == NDJSON_FAILURE) {
    const char *reason = ndjson_reader_error(reader);
    fprintf(stderr, "Error: %s.\n", reason);
  }
  ndjson_reader_destroy(reader);
  return (status == NDJSON_END) ? EXIT_SUCCESS : EXIT_FAILURE;
}
```

Give it this file with `./my_program < cities.ndjson`:

```text
{"name": "Quito", "height": 2850}
{"name": "Lima", "height": 154}

{"name": "Cusco", "height": 3399}
```

It prints the values before the mistake, and then the reason:

```text
Line 1: {"name":"Quito","height":2850}
Line 2: {"name":"Lima","height":154}
Error: line 3: it is empty.
```

- **What a value must hold** is your program's rule: its type and its keys. `ndjson_reader_line()`
  gives the line for a message about it.
- **The limit** counts the bytes of a line, without its line break and without a byte-order mark.
  Pass `SIZE_MAX` for no limit.
- **Files from strangers:** the limit keeps a line without an end from taking all the memory. A
  value with more than 512 levels is refused, whatever the limit.
- **A file whose writer was stopped:** a last line without a line break counts as a whole one. The
  reader refuses a part of a value, but a part of a number is a number too: 285 of 2850. Only a line
  break at the end of the file says that the last line is whole, so look at its last byte when a
  lost digit matters.
- **A file that still grows:** the end is final for a reader. To read the lines that came later,
  call `clearerr()` on the stream, and create a new reader. It counts its lines from 1.

### Example: add a value to a file

```c
#include <stdio.h>
#include <stdlib.h>
#include <filehelper.h>
#include <ndjson.h>

// Make the value {"name":"Quito","height":2850}. It is NULL when there is no memory left.
static struct json* make_city(void) {
  struct json *city = json_object();
  struct json *name = json_string("Quito");
  struct json *height = json_number(2850);
  int failure_count = json_object_add(city, "name", name);
  failure_count += json_object_add(city, "height", height);
  if (failure_count > 0) {
    json_destroy(city);
    return NULL;
  }
  return city;
}

int main(void) {
  struct json *city = make_city();
  if (city == NULL) {
    fprintf(stderr, "Error: there is no memory left.\n");
    return EXIT_FAILURE;
  }

  // A last line without a line break gets one first, so that the value isn't glued to it.
  FILE *file = file_extend("cities.ndjson");
  int is_added = file != NULL && ndjson_write_record(file, city) == 0;
  if (is_added == 0) {
    perror("cities.ndjson");
  }

  // The value is the caller's.
  json_destroy(city);

  // On a full disk, the error may show only here.
  if (file_close(file) != 0 && is_added != 0) {
    perror("cities.ndjson");
    is_added = 0;
  }
  return (is_added != 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
```

It adds this line, and makes the file when there is none:

```text
{"name":"Quito","height":2850}
```

- **After a write that failed,** the stream takes no value any more. The file can end with a part of
  the line, with the whole value and no LF, or even before values of earlier calls, because the
  stream has a buffer. Close it, and open the file with `file_extend()` again: what is there stays
  on a line of its own. The reader refuses a part of a value, but a part of a number is a number
  too.
- **Large numbers:** libjson keeps a number as a `double`. Whole numbers up to 2^53
  (9007199254740992) are exact, and a larger one can become its neighbor. So write an id above that
  as a string.
- **One program at a time adds to a file.** The lines of two would be mixed, because a stream writes
  its buffer in pieces, and not line by line. The header of libfile says at `file_extend()` how a
  lock keeps the second program away.
- **Your streams:** the library doesn't open or close files. `ndjson_write_record()` takes every
  stream of bytes, such as `stdout`.

### Compiling

Save an example as `my_program.c`, and link it with the library:

```bash
gcc -o my_program my_program.c -lndjson -ljson -lfile -lallocator
```

## API

Each function is described in [`include/ndjson.h`](include/ndjson.h):

| Function | What it does |
|---|---|
| `ndjson_reader_create()`, `ndjson_reader_destroy()` | make a reader over an open file, and free it |
| `ndjson_read_record()` | gives the value on the next line |
| `ndjson_reader_line()` | tells which line the last value came from |
| `ndjson_reader_error()` | says why the file was refused, and on which line |
| `ndjson_write_record()` | writes one value, and ends its line |

## How it is built

Each file of `src/` is one part, and each one calls only those above it:

| File | What it does |
|---|---|
| `reader_line.c` | takes off what a line has besides its text: the byte-order mark and the line break |
| `reader_refusal.c` | keeps why a line is refused, in words and with its number |
| `reader.c` | reads one value after the other |
| `write_record.c` | writes a value on a line of its own |

So `ndjson_read_record()` in `reader.c` takes the next line of the file from libfile.
`reader_line.c` takes the byte-order mark and the line break off, and what is left goes to libjson,
which gives the value. When the line can't be read, is too long, is empty, has a zero byte or is no
JSON, `reader_refusal.c` writes why, and the reading ends. `ndjson_write_record()` lets libjson
write the whole text first, and then writes it as one line.

## From version 1 to version 2

The values are those of libjson 5. The section "From version 4 to version 5" of [its
README](https://github.com/adrian-tech-enthusiast/libjson) says what your program changes for them.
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
  takes its place, as in the example above.

Three reasons have other words, for a program that compares them:

| Version 1 | Version 2 |
|---|---|
| `line 1: the file can't be read` | `line 1: the file can't be read: Is a directory`, with the reason of the system |
| `line 2: it holds a zero byte` | `line 2, column 6: JSON has no zero byte` |
| `line 2, column 1: a value is expected here`, for a byte-order mark behind the first line | `line 2, column 1: a byte order mark stands before the JSON text` |

## Contributing

Bug reports and pull requests are welcome.

1. Fork the repository, and create a branch for your change.
2. Make the change with a test for it, and run `.github/build.sh`, which builds the library and runs
   the tests.
3. Open a pull request that says what you changed and why.

## License

This library is licensed under the GNU General Public License v3.0. See [LICENSE](LICENSE).

## Contact

Mr. Adrián Morelos, <adrian.tech.enthusiast@gmail.com>
