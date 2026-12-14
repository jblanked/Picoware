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
    char c = '\0';
    char text[3];
    int running = 1;

    lcd_fill(0x0000);
    lcd_text(10, 40, "Press any key...", 0xFFFF);
    lcd_swap();

    // Loop until the center button is pressed, printing what was pressed.
    while (running)
    {
        input_get(&was_capatilized, &button, &c);
        if (button == BUTTON_CENTER)
            running = 0;
        else
        {
            text[0] = c;
            text[1] = 0;
            lcd_fill(0x0000);
            lcd_text(10, 40, text, 0xFFFF);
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