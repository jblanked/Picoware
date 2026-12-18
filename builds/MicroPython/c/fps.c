#define BUTTON_BACK 5
int now = 0;
int past = 0;
int diff = 0;

float fps()
{
    now = time_ms();
    diff = now - past;
    past = now;
    return diff > 0 ? (1000.0 / (float)diff) : 0.0;
}

int main()
{
    char *text = (char *)malloc(64);
    if (!text)
        return 1;
    past = time_ms();
    int running = 1;
    while (running)
    {
        if (input_get_button() == BUTTON_BACK)
            running = 0;

        lcd_fill(0x0000);
        sprintf(text, "Frames per second %.1f", fps());
        lcd_text(10, 20, text, 0xFFFF);
        lcd_swap();
    }
    free(text);
    return 0;
}