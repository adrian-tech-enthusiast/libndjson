# libndjson

| **Language** | **Coverage** |
|---|---|
| ![C11](.github/language.svg) | [![coverage](.github/coverage.svg)](https://github.com/adrian-tech-enthusiast/libndjson/actions/workflows/unit-tests.yml) |

A C library that reads and writes NDJSON files: one JSON value on each line, so that a program can
add to a file without reading it, and read it back one value at a time.

## Features

- **One value at a time:** `ndjson_read_record()` gives the value on the next line, whatever the
  line's length. Lines end with an LF or a CRLF, the last one also with nothing, and a UTF-8
  byte-order mark at the start is dropped.
- **Nothing skipped in silence:** an empty line, a line that isn't one JSON value, a zero byte or a
  line over your limit ends the reading with a reason that names the line.
- **Large files:** a file is read in blocks, and the memory follows the longest line, not the file.
- **One value, one line:** `ndjson_write_record()` writes a JSON value without spaces and ends its
  line with an LF.
- **Whole lines only:** a value that can't be written on one line is refused before the first byte
  is written, and a write that fails gives an error.
- **Built on libjson:** the values are its `struct json`. Two of the values that it can build are
  refused: a number that isn't finite, which JSON doesn't have, and until libjson writes the escape,
  a string with a line break.

## Requirements

You need a C compiler, such as `gcc` or `clang`. These libraries come first:

| Library | Version | What it does here |
|---|---|---|
| [libjson](https://github.com/adrian-tech-enthusiast/libjson#installation) | [2.0.0](https://github.com/adrian-tech-enthusiast/libjson/releases/tag/v2.0.0) or later | builds the values, reads them from a text and writes them as one |
| [libstr](https://github.com/adrian-tech-enthusiast/libstr#installation) and [libfile](https://github.com/adrian-tech-enthusiast/libfile#installation) | the ones that libjson needs | |

## Installation

There is no release yet. To build the library yourself, clone the repository and run
`.github/build.sh install`, which writes to `/usr/local`, or to the folder in `PREFIX`:

```bash
git clone https://github.com/adrian-tech-enthusiast/libndjson.git
cd libndjson
sudo .github/build.sh install
sudo ldconfig
```

## Usage

### Example: read a file

```c
#include <stdio.h>
#include <stdlib.h>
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
    char *text = json_encode(value);
    printf("Line %zu: %s\n", ndjson_reader_line(reader), (text == NULL) ? "?" : text);
    free(text);
    // Each value is the caller's.
    json_destroy(value);
    status = ndjson_read_record(reader, &value);
  }
  if (status == NDJSON_FAILURE) {
    fprintf(stderr, "Error: %s.\n", ndjson_reader_error(reader));
  }
  ndjson_reader_destroy(reader);
  return (status == NDJSON_END) ? EXIT_SUCCESS : EXIT_FAILURE;
}
```

Give it this file with `./my_program < cities.ndjson`:

```
{"name": "Quito", "height": 2850}
{"name": "Lima", "height": 154}

{"name": "Cusco", "height": 3399}
```

It prints the values before the mistake, and then the reason:

```
Line 1: {"name":"Quito","height":2850}
Line 2: {"name":"Lima","height":154}
Error: line 3: it is empty.
```

- **What a value must hold** is your program's rule: its type and its keys. `ndjson_reader_line()`
  gives the line for a message about it.
- **The limit** counts the bytes of a line, its line break not included. Pass `SIZE_MAX` for no
  limit.
- **Files from strangers:** keep the limit under 100,000 bytes for now. libjson 2.0.0 crashes on a
  line of a million `[`, and no value has more levels than bytes.

### Example: write two values

```c
#include <stdio.h>
#include <stdlib.h>
#include <ndjson.h>

int main(void) {
  struct json *city = json_empty_object();
  struct json *numbers = json_decode("[1, 2.5, null]");
  int status = 1;
  if ((city != NULL) && (numbers != NULL)) {
    json_push(city, json_object_string("name", "Quito"));
    json_push(city, json_object_number("height", 2850));
    status = ndjson_write_record(stdout, city);
    status += ndjson_write_record(stdout, numbers);
  }
  // The values are the caller's.
  json_destroy(city);
  json_destroy(numbers);
  if (status != 0) {
    fprintf(stderr, "Error: the values can't be written.\n");
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
```

It prints:

```
{"name":"Quito","height":2850}
[1,2.5,null]
```

The library doesn't open or close files. When you close one that you wrote, check what `fclose()`
returns: on a full disk, the error may show only there.

### What waits for the next libjson

libjson 2.0.0 keeps a string as it stands, in both directions, and skips some bytes that JSON
refuses. The first release of libndjson waits for the libjson that follows JSON here. Until then:

- **Writing:** a string that holds a line break is refused. One that holds a quote, a backslash or a
  tab gives a line that other programs refuse or read as something else.
- **Reading a string:** an escape such as `\n` stays two characters, a string with `\"` inside is
  refused, and a line that holds one string without its closing quote is accepted.
- **Reading a damaged line:** a control character or a byte above 127 between two values of an array
  is skipped, so `[1,é2]` reads as `[1,2]`.

### Compiling

Save the example as `my_program.c`, and link it with the library:

```bash
gcc -o my_program my_program.c -lndjson -ljson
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
