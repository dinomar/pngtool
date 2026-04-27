# pngtool

`pngtool` is a small experimental C utility for working with PNG files. It allows you to:

- Inject custom data into a PNG file using a custom chunk
- Read custom chunks from an existing PNG file

---

## Features

- Inject custom data into PNG files
- Read custom chunks by header name
- Supports both string input and file-based input
- Built using `libpng` and `argp`

---

## Requirements

- GCC (or compatible C compiler)
- `libpng` development library

### Install libpng (example)

```bash
# Debian
sudo apt install libpng-dev

