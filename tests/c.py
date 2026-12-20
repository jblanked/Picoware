from picoware.system.c import C
from picoware.system.view_manager import ViewManager

vm = ViewManager()


c = C()

print(c.run("""// lcd test
#define BUTTON_BACK 5
#define SCREEN_W 320
#define SCREEN_H 320
#define CELL_W (SCREEN_W / 4)
#define CELL_H (SCREEN_H / 4)

#pragma uchar // zero-extend char loads

int palette[256];          // RGB565 fire colors
char fire[CELL_H][CELL_W]; // starts zeroed

int main()
{
    int width = SCREEN_W / 4;
    int height = SCREEN_H / 4;
    int pixel_w = SCREEN_W / width;
    int pixel_h = SCREEN_H / height;

    int value = 0;

    // Pre-calculate the fire palette.
    for (value = 0; value < 256; value++)
    {
        int r, g, b;
        if (value < 85)
        {
            r = value * 3;
            g = 0;
            b = 0;
        }
        else if (value < 170)
        {
            r = 255;
            g = (value - 85) * 3;
            b = 0;
        }
        else
        {
            r = 255;
            g = 255;
            b = (value - 170) * 3;
        }
        palette[value] = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
    }

    value = 0;

    lcd_fill(0x0000);
    lcd_swap();

    int seed = 12345; // LCG state
    int running = 1;
    int x = 0;
    int y = 0;

    while (running)
    {
        if (input_get_button() == BUTTON_BACK)
            running = 0;

        // Seed the bottom row.
        for (x = 0; x < width; x++)
        {
            seed = seed * 1103515245 + 12345;
            fire[height - 1][x] = 200 + (((seed >> 16) & 0x7fff) % 56);
        }

        // Propagate flames upward.
        for (y = 0; y < height - 1; y++)
        {
            for (x = 0; x < width; x++)
            {
                int total = fire[y + 1][x];
                int count = 1;
                if (x > 0)
                {
                    total += fire[y + 1][x - 1];
                    count++;
                }
                if (x < width - 1)
                {
                    total += fire[y + 1][x + 1];
                    count++;
                }
                seed = seed * 1103515245 + 12345;
                value = total / count - (((seed >> 16) & 0x7fff) % 11);
                if (value < 0)
                    value = 0;
                fire[y][x] = value;
            }
        }

        value = 0;

        // Draw the fire.
        lcd_fill(0x0000);
        for (y = 0; y < height; y++)
        {
            int y_pos = y * pixel_h;
            for (x = 0; x < width; x++)
            {
                value = fire[y][x];
                if (value > 0)
                    lcd_fill_rectangle(x * pixel_w, y_pos, pixel_w, pixel_h, palette[value]);
            }
        }
        lcd_swap();
        delay_ms(50);
    }

    return 0;
}
"""))

print(c.run("""// C test
int main()
{
    int i = 0;
    for (int j = 0; j < 10; j++)
    {
        i += j;
        i++;
    }
    int x = 5;
    while(i > 50)
    {
        x += i;
        i--;
    }
    return x;
}
"""))

print(c.exec("test.c")) # on root of SD card

del c
c = None

vm.__cleanup()
del vm
vm = None