from picoware.system import view_manager, c

vm = view_manager.ViewManager()
cm = c.C()
s = vm.storage

if s.exists("test.c"):
    s.remove("test.c")
if s.exists("test2.c"):
    s.remove("test2.c")
if s.exists("test3.c"):
    s.remove("test3.c")  
    
test_1 = """
#define IS_TESTING 1
"""

test_2 = """
void run()
{
    lcd_fill(0x0000);
#if IS_TESTING
    lcd_text(10, 10, "Hi there", 0xFFFF);
#else
    lcd_text(10, 10, "Uh oh,,,", 0xFFFF);
#endif
    lcd_swap();
    delay_ms(1000);
}
"""

test_3 = """
int main()
{
    run();
    return 0;
}
"""

s.write("test.c", test_1)
s.write("test2.c", test_2)
s.write("test3.c", test_3)

print(cm.exec(["test.c", "test2.c", "test3.c"]))

del cm; cm = None
vm.__cleanup()
del vm; vm = None