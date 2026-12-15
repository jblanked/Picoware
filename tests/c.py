from picoware.system.c import C
from picoware.system.view_manager import ViewManager

vm = ViewManager()


c = C()

c.run("""// lcd test
#define BUTTON_UP 0
#define BUTTON_DOWN 1
#define BUTTON_RIGHT 2
#define BUTTON_LEFT 3
#define BUTTON_CENTER 4
#define BUTTON_BACK 5

int main()
{
    int was_capatilized = 0;
    int button = -1;
    char c;
    int running = 1;

    lcd_fill(0x0000);
    lcd_text(10, 10, "Press any key...", 0xFFFF);
    lcd_swap();

    // Loop until the center button is pressed, printing what was pressed.
    while (running)
    {
        input_get(&was_capatilized, &button, &c);
        if (button == BUTTON_CENTER)
            running = 0;
        else if (button != -1)
        {
            lcd_fill(0x0000);
            lcd_char(10, 10, c, 0xFFFF);
            lcd_swap();
        }
    }

    // Prompt the user to press back to exit.
    lcd_fill(0x0000);
    lcd_text(10, 40, "Press BACK to exit", 0xFFFF);
    lcd_swap();
    running = 1;
    while (running)
    {
        input_get(&was_capatilized, &button, &c);
        if (button == BUTTON_BACK)
            running = 0;
    }

    lcd_fill(0x0000);
    lcd_swap();
    return 0;
}
""")

result = c.run("""// C test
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
""")
print(result)

new_res = c.exec("test.c") # on root of SD card
print(new_res)

del c
c = None

vm.__cleanup()
del vm
vm = None