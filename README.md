# libndjson

| **Language** | **Coverage** |
|---|---|
| ![C11](.github/language.svg) | [![coverage](.github/coverage.svg)](https://github.com/adrian-tech-enthusiast/libndjson/actions/workflows/unit-tests.yml) |

A C library that reads and writes NDJSON files: one JSON value on each line, so that a program can
add to a file without reading all of it, and read it back one value at a time. It follows
[NDJSON 1.0.0](https://github.com/ndjson/ndjson-spec), and each value is JSON as
[RFC 8259](https://www.rfc-editor.org/rfc/rfc8259) defines it.

## Features

- **One call for a file:** `ndjson_read_all()` gives the value of each line to a function of yours,
  and frees it afterwards. Lines end with an LF or a CRLF, the last one also with nothing, and a
  UTF-8 byte-order mark at the start is dropped.
- **A last line that was cut off:** each call says whether the last line needs its line break. If it
  does, a file without it is refused, and no 285 is taken for 2850.
- **Nothing skipped in silence:** an empty line, a line that isn't one JSON value, a zero byte or a
  line over your limit ends the reading. So does a value that your function refuses.
- **Errors with their parts:** `struct ndjson_error` has the kind of the refusal, the line, the
  column, the number of the system and the reason. `ndjson_error_text()` makes one sentence of them.
- **Large files:** only one line is in memory at a time, whatever the size of the file.
- **One value, one line:** `ndjson_write_record()` writes a JSON value without spaces and ends its
  line with an LF. A line break in a string is written as `\n` or `\r`.
- **No value glued to another one:** a value that can't be written is refused before its first byte.
  After a write that failed, the stream takes no value any more.
- **Built on libjson:** the values are its `struct json`.
- **Your memory:** it comes from liballocator, so your program can replace `malloc()` in one place.

## Standards and papers

| Source | What the library takes from it | Where |
|---|---|---|
| [NDJSON 1.0.0](https://github.com/ndjson/ndjson-spec) (2014), sections 3.1 and 3.2 | one JSON text on each line, ended with an LF; a CRLF is read too | `ndjson_write_record()`, `ndjson_read_all()` |
| [RFC 8259, The JavaScript Object Notation (JSON) Data Interchange Format](https://www.rfc-editor.org/rfc/rfc8259) (IETF, 2017, STD 90) | what one JSON text is; libjson reads and writes it. A reader may ignore a byte-order mark (section 8.1), and this one does at the start of a file | `ndjson_read_all()` |

- **An empty line is refused,** with its number. Section 3.2 of NDJSON lets a reader skip it, and
  says that this should be a setting. Here it is none.
- **Nobody checks that a text is UTF-8,** which section 3.1 of NDJSON and section 8.1 of the RFC ask
  for. The bytes of a string are read and written as they are.
- **Reading takes more than writing gives:** a last line without a line break, and a CR
  wherever JSON allows a space.

## Requirements

You need a C compiler, such as `gcc` or `clang`. These libraries come first:

| Library | Version | What it does here |
|---|---|---|
| [liballocator](https://github.com/adrian-tech-enthusiast/liballocator#installation) | [4.1.0](https://github.com/adrian-tech-enthusiast/liballocator/releases/tag/v4.1.0) or later | gives the memory, and lets your program replace where it comes from |
| [libjson](https://github.com/adrian-tech-enthusiast/libjson#installation) | [6.0.0](https://github.com/adrian-tech-enthusiast/libjson/releases/tag/v6.0.0) or later | builds the values, reads them from a text and writes them as one |
| [libfile](https://github.com/adrian-tech-enthusiast/libfile#installation) | [4.0.0](https://github.com/adrian-tech-enthusiast/libfile/releases/tag/v4.0.0) or later | reads the lines, and opens a file to add to it |
| [libstr](https://github.com/adrian-tech-enthusiast/libstr#installation) | [6.1.1](https://github.com/adrian-tech-enthusiast/libstr/releases/tag/v6.1.1) or later | copies and cuts the texts of an error; libjson and libfile need it too |

The build also needs these two, which are only headers. `.github/build.sh` fetches them. A program
that uses libndjson doesn't need them:

| Library | Version | What it does here |
|---|---|---|
| [libnum](https://github.com/adrian-tech-enthusiast/libnum#installation) | [2.1.0](https://github.com/adrian-tech-enthusiast/libnum/releases/tag/v2.1.0) or later | the libraries above need it |
| [libutf8](https://github.com/adrian-tech-enthusiast/libutf8#installation) | [1.0.1](https://github.com/adrian-tech-enthusiast/libutf8/releases/tag/v1.0.1) or later | finds the byte-order mark at the start of a file |

Only the tests need [libtest](https://github.com/adrian-tech-enthusiast/libtest) and
[libprng](https://github.com/adrian-tech-enthusiast/libprng), and `.github/build.sh` fetches them.

## Installation

The newest version is on the
[releases page](https://github.com/adrian-tech-enthusiast/libndjson/releases). After the four
libraries above, these commands install version 2.1.0:

1. Download the library and its headers:

   ```bash
   VERSION=v2.1.0
   sudo curl -fL https://github.com/adrian-tech-enthusiast/libndjson/releases/download/$VERSION/libndjson.so.2 -o /usr/local/lib/libndjson.so.2
   sudo ln -sf libndjson.so.2 /usr/local/lib/libndjson.so
   for header in ndjson ndjson_status_codes; do
     sudo curl -fL https://raw.githubusercontent.com/adrian-tech-enthusiast/libndjson/$VERSION/include/$header.h -o /usr/local/include/$header.h
   done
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
#include <json.h>
#include <ndjson.h>

// Print one city, or refuse a value that is none.
static enum ndjson_status print_city(const struct json *value, size_t line, struct ndjson_error *error, void *context) {
  const struct json *name_node = json_find(value, "name");
  const char *name = json_node_to_text(name_node);
  if (name == NULL) {
    return ndjson_refuse_record(error, "the name of the city is missing");
  }
  printf("Line %zu: %s\n", line, name);
  size_t *city_count = context;
  (*city_count)++;
  return NDJSON_OK;
}

int main(void) {
  // A line may take 65,536 bytes, and the last one needs its line break too.
  size_t city_count = 0;
  struct ndjson_error error;
  enum ndjson_status status = ndjson_read_all(stdin, 65536, NDJSON_LAST_LINE_BREAK_NEEDED, print_city, &city_count, &error);
  printf("%zu cities.\n", city_count);
  if (status != NDJSON_OK) {
    char text[NDJSON_ERROR_TEXT_SIZE];
    ndjson_error_text(&error, text);
    fprintf(stderr, "Error: %s.\n", text);
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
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
Line 1: Quito
Line 2: Lima
2 cities.
Error: line 3: it is empty.
```

- **What a value must hold** is your program's rule: its type and its keys. Your function writes its
  reason with `ndjson_refuse_record()`, or with `snprintf()` into `error->reason`. The library puts
  the line in front.
- **The value is the library's.** It is freed after your function, so copy what you want to keep.
- **The limit** counts the bytes of a line, without its line break and without a byte-order mark.
  Pass `NDJSON_NO_LIMIT` for none; 0 is refused.
- **Files from strangers:** the limit keeps a line without an end from taking all the memory. A
  value with more than 512 levels is refused, whatever the limit.
- **A file whose writer was stopped:** a part of a number is a number too, 285 of 2850. Only a line
  break at the end of the file says that the last line is whole. So with
  `NDJSON_LAST_LINE_BREAK_NEEDED`, a file without it ends with `NDJSON_OPEN_LINE` and the reason
  `line 7: the file ends without a line break, so it can be cut off`. Your function gets the lines
  before it. Pass `NDJSON_LAST_LINE_BREAK_NOT_NEEDED` for files from programs that leave it out, as
  NDJSON allows it.
- **A file that still grows:** to read the lines that came later, call `clearerr()` on the stream,
  and `ndjson_read_all()` again. It counts its lines from 1. It goes on where the last call ended,
  so after `NDJSON_OPEN_LINE`, read the file from its start again.

### Example: add a value to a file

```c
#include <stdio.h>
#include <stdlib.h>
#include <file.h>
#include <json.h>
#include <ndjson.h>

// Write one line at the end of an open file, and close it.
static enum ndjson_status write_city(FILE *file, struct ndjson_error *error) {
  // When the memory is missing, the object remembers it, and the write refuses it.
  struct json *city = json_object();
  json_add_text(city, "name", "Quito");
  json_add_int(city, "height", 2850);
  enum ndjson_status status = ndjson_write_record(file, city, error);
  json_destroy(&city);
  return status;
}

int main(void) {
  // A last line without a line break gets one first, so that the value isn't glued to it.
  FILE *file = NULL;
  int system_error = 0;
  char text[NDJSON_ERROR_TEXT_SIZE];
  enum file_status file_status = file_extend("cities.ndjson", &file, &system_error);
  if (file_status != FILE_OK) {
    file_error_text(file_status, system_error, "cities.ndjson", text, sizeof(text));
    fprintf(stderr, "Error: %s.\n", text);
    return EXIT_FAILURE;
  }
  struct ndjson_error error;
  enum ndjson_status status = write_city(file, &error);

  // On a full disk, the error may show only here.
  file_status = file_close(file, &system_error);
  if (status != NDJSON_OK) {
    ndjson_error_text(&error, text);
    fprintf(stderr, "Error: %s.\n", text);
    return EXIT_FAILURE;
  }
  if (file_status != FILE_OK) {
    file_error_text(file_status, system_error, "cities.ndjson", text, sizeof(text));
    fprintf(stderr, "Error: %s.\n", text);
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
```

It adds this line, and makes the file when there is none:

```text
{"name":"Quito","height":2850}
```

- **After a write that failed,** the stream takes no value any more. The file can end with a part of
  the line, with the whole value and no LF, or even before values of earlier calls, because the
  stream has a buffer. Close it, and open the file with `file_extend()` again: what is there stays
  on a line of its own. `ndjson_read_all()` refuses a part of a value, but a part of a number is a
  number too, and has a line break now.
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

Each function is described in its header. `ndjson.h` includes the other one:

| Header | Function | What it does |
|---|---|---|
| [`ndjson.h`](include/ndjson.h) | `ndjson_read_all()` | reads a file, and gives each value to a function of yours |
| | `ndjson_refuse_record()` | refuses a value with a reason, in that function |
| | `ndjson_write_record()` | writes one value, and ends its line |
| [`ndjson_status_codes.h`](include/ndjson_status_codes.h) | `ndjson_status_text()` | gives the sentence for a status |
| | `ndjson_error_text()` | writes the sentence of an error, with its line and its column |

## How it is built

Each file of `src/` is one part, and each one calls only those above it:

| File | What it does |
|---|---|
| `line.c` | takes off what a line has besides its text: the byte-order mark and the line break |
| `status_codes.c` | has the sentence of each status |
| `error.c` | fills the error of a call, and makes one sentence of it |
| `read_all.c` | reads each line of a file, and gives its value to the function of the caller |
| `write_record.c` | writes a value on a line of its own |

So `ndjson_read_all()` in `read_all.c` takes the next line of the file from libfile. `line.c` takes
the byte-order mark and the line break off, and what is left goes to libjson, which gives the value.
When the line can't be read, is too long, is empty, has a zero byte or is no JSON, `error.c` writes
why, and the reading ends. `ndjson_write_record()` lets libjson write the whole text first, and then
writes it as one line.

## Upgrading

[UPGRADING.md](UPGRADING.md) says what a program has to change for each new major version.

## Contributing

Bug reports and pull requests are welcome.

1. Fork the repository, and create a branch for your change.
2. Make the change with a test for it, and run `.github/build.sh`, which builds the library and runs
   the tests.
3. Open a pull request that says what you changed and why.

What you send in comes under Apache-2.0 too, as section 5 of the license says.

## License

[Apache License 2.0](LICENSE), from version 2.1.0 on. You may use, change and pass on the library,
also in a program that is closed or sold. The license, the copyright lines and [NOTICE](NOTICE) have
to stay with it, and a file that you change has to say so. The versions before stay under the GNU
General Public License v3.0.

To credit the library, name it with its author and its address:

> libndjson by Adrián Morelos,
> https://github.com/adrian-tech-enthusiast/libndjson

[CITATION.cff](CITATION.cff) has the same for a program that writes a list of references.

## Contact

Mr. Adrián Morelos, <adrian.tech.enthusiast@gmail.com>
