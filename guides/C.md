# C
Picoware includes a native C engine built on the pshell compiler that runs C source in memory. It is exposed to Python through `picoware.system.c`.

## Python API

```python
from picoware.system.c import C

c = C()
result = c.run("""int main() { return 42; }""")   # returns 42
del c                                             # release the engine
```

| Item | Description |
|---|---|
| `C()` | Create a C engine instance |
| `run(code)` | Compile and run source (string or bytes); returns the `main()` return value as an int |
| `exec(path)` | Compile and run a `.c` file from the SD card; returns the `main()` return value |
| `is_initialized` | Whether the instance is still alive |

Notes:

- `run()` allocates 32 KB of RAM for the program space and raises `MemoryError` if unavailable. A GC pass runs after each execution.
- `exec()` requires an SD card build; source files are capped at 256 KB (`ValueError` when larger, `OSError` when missing). Paths are relative to the SD root (e.g. `picoware/c/demo.c`).
- Every run compiles fresh — state does not persist between calls.

## From the device UI

Open `Library` → `Applications` → `C`. Put `.c` files in `picoware/c/` on the SD card, select one with `Center`, and the result plus elapsed time is logged to the console view.

## Writing C code

Every program must define `int main()` — it is the entry point, and its return value becomes the result of `run()`/`exec()`. User-defined helper functions are allowed.

Local variable names cannot be reused within the same function. All locals of a function share one scope — blocks do not create new scopes — so declaring the same name twice in one function is a compile error. This also applies to `for` loop variables shadowing an outer local:

```c
int test()
{
    int x = 0;
    int y = x + 1;
    while(y < 100) y++;
    for(int x = 0; x < y; x++)   // error: 'x' already declared in test()
    {
        int z = y - x;
    }
    return x;
}

int main()
{
    test();
    return 0;
}
```

Rename the inner variable instead (e.g. `x2`). Reusing the same local names in different functions is fine — locals are released when each function's body ends.

Supported by the compiler:

- Types: integer, float, char, pointer (hex literals like `0xFFFF` work)
- Aggregates: arrays up to 3 dimensions, struct, union
- Flow control: `for`, `while`, `if/else`, `break`, `continue`, `switch/case`, `goto`
- Preprocessor: `#define` constants and macros

Button codes are not pre-defined for C programs — define your own to match the standard values (`BUTTON_NONE -1`, `BUTTON_UP 0` … `BUTTON_BACK 5`, letters A–Z start at 7, digits 0–9 at 33).

## Picoware functions

Display (colors are 565 numbers or hex literals):

| Function | Signature | Description |
|---|---|---|
| `lcd_fill` | `(color)` | Clear screen |
| `lcd_char` | `(x, y, c, color)` | Draw one character |
| `lcd_text` | `(x, y, text, color)` | Draw a string |
| `lcd_pixel` | `(x, y, color)` | Set pixel |
| `lcd_line` | `(x0, y0, x1, y1, color)` | Draw line |
| `lcd_rectangle` | `(x, y, w, h, color)` | Rectangle outline |
| `lcd_fill_rectangle` | `(x, y, w, h, color)` | Filled rectangle |
| `lcd_fill_round_rectangle` | `(x, y, w, h, r, color)` | Rounded filled rect |
| `lcd_circle` | `(x, y, radius, color)` | Circle outline |
| `lcd_fill_circle` | `(x, y, radius, color)` | Filled circle |
| `lcd_triangle` | `(x0..y2, color)` | Triangle outline |
| `lcd_fill_triangle` | `(x0..y2, color)` | Filled triangle |
| `lcd_fill_triangle_alpha` | `(x0..y2, color, alpha)` | Filled triangle with alpha (0–255) |
| `lcd_blit` | `(x, y, w, h, buffer)` | Blit 8-bit pixel buffer (`uint8_t*`) |
| `lcd_blit_16bit` | `(x, y, w, h, buffer)` | Blit 16-bit pixel buffer (`uint16_t*`) |
| `lcd_swap` | `()` | Swap display buffers |
| `screen_width`, `screen_height` | `()` | Display dimensions in pixels |

Input:

| Function | Signature | Description |
|---|---|---|
| `input_get` | `(int *was_capitalized, int *button, char *character)` | Read input; fill pointers (any may be 0) |
| `input_get_char` | `(int *was_capitalized)` | Read input, return key character |
| `input_get_button` | `()` | Read input, return mapped button code |

## Built-in libraries

File I/O (SD card and flash):

| Function | Description |
|---|---|
| `open(name, mode)`, `close(h)`, `read(h, buf, len)`, `write(h, buf, len)`, `lseek(h, pos, set)` | File operations (`O_RDONLY`, `O_WRONLY`, `O_RDWR`, `O_CREAT`, `O_EXCL`, `O_TRUNC`, `O_APPEND`; `SEEK_SET/CUR/END`) |
| `remove(name)`, `rename(old, new)` | Delete / rename files |
| `opendir(name)`, `readdir(h, buf)` | Directory listing (`struct lfs_info` entries) |
| `storage_file_open/close/seek/write_open/read/write/read_chunk/file_read_chunk/size/list` | Higher-level SD file API (SD builds only) |

Strings and memory: `strcmp`, `strcpy`, `strncpy`, `strcat`, `strncat`, `strchr`, `strrchr`, `strlen`, `strtol`, `memcmp`, `memcpy`, `memset`, `strdup`, `malloc`, `calloc`, `free`, `atoi`, `popcount`, `rand`, `srand`, `exit`.

Math: `sqrt`, `powf`, `fmodf`, `log10f`, `sin/cos/tanf`, `asin/acos/atanf`, plus hyperbolics (`sinh/cosh/tanhf`, `asinh/acosh/atanhf`) on Pico builds.

Time: `delay_ms`, `time_ms`.

Output: `sprintf`, `putchar`, `getchar`, `getchar_timeout_us` (UART console).

## Hardware SDK functions

On Pico builds (RP2040/RM2040, RP2350/RM2350), the full Raspberry Pi Pico SDK surface is available through named function groups — GPIO (`gpio_init`, `gpio_set_dir`, `gpio_put`, IRQs …), I2C, SPI, UART, PWM, ADC, IRQ, and clocks (`KHZ`/`MHZ`, `clock_configure`). Constants such as `GPIO_FUNC_UART`, `PWM_CHAN_A`, `TIMER0_IRQ_0`, and instances `i2c0`, `spi1`, `uart0` are provided.

ESP32 and desktop builds compile a smaller set: display, input, delay, math, memory, and file I/O only. On ESP32, compiled programs run on a Thumb-16 interpreter (`thumb_interp.c`) rather than native code, so the same integer, float, and loop constructs work as on Pico builds.

## Example

```c
#define BUTTON_UP 0
#define BUTTON_CENTER 4
#define BUTTON_BACK 5

int main()
{
    int button = -1;
    char c;
    int running = 1;

    lcd_fill(0x0000);
    lcd_text(10, 10, "Press any key...", 0xFFFF);
    lcd_swap();

    while (running) {
        input_get(0, &button, &c);
        if (button == BUTTON_CENTER) running = 0;
        else if (button != -1) {
            lcd_fill(0x0000);
            lcd_char(10, 10, c, 0xFFFF);
            lcd_swap();
        }
    }

    lcd_fill(0x0000);
    lcd_text(10, 40, "Press BACK to exit", 0xFFFF);
    lcd_swap();
    running = 1;
    while (running) {
        input_get(0, &button, 0);
        if (button == BUTTON_BACK) running = 0;
    }

    lcd_fill(0x0000);
    lcd_swap();
    return 0;
}
```