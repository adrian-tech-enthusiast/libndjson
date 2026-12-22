# libndjson

A C library that writes NDJSON files: one JSON value on each line, so that a program can add to a
file without reading it, and read it back one value at a time.

## Features

- **One value, one line:** `ndjson_write_record()` writes a JSON value without spaces and ends its
  line with an LF.
- **Whole lines only:** a value that can't be written on one line is refused before the first byte is
  written, and a write that fails gives an error.
- **Built on libjson:** the values are its `struct json`, so everything it builds can be written.

## Requirements

You need a C compiler, such as `gcc` or `clang`. These libraries come first:

| Library | Version | What it does here |
|---|---|---|
| [libjson](https://github.com/adrian-tech-enthusiast/libjson#installation) | [2.0.0](https://github.com/adrian-tech-enthusiast/libjson/releases/tag/v2.0.0) or later | builds the values and writes them as text |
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

### Strings with special characters

libjson 2.0.0 writes a string as it is, without the escapes that JSON asks for. A string that holds a
line break is therefore refused, and one that holds a quote, a backslash or a tab gives a line that
other programs refuse or read as something else. The first release of libndjson waits for the libjson
that writes them right.

### Compiling

Save the example as `my_program.c`, and link it with the library:

```bash
gcc -o my_program my_program.c -lndjson -ljson
```

## API

Each function is described in [`include/ndjson.h`](include/ndjson.h):

| Function | What it does |
|---|---|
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
