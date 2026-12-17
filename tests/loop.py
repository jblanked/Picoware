import utime
from picoware.system.js import JS
import micropython
from picoware.system.decorator import timed_function
from picoware.system.c import C
from picoware.system.view_manager import ViewManager

vm = ViewManager()

mjs = JS()
c = C()

# 1. MicroPython Viper Loop Test
print("Starting MicroPython Viper Loop Test...")
@micropython.viper
def test():
    count_py = 0
    for i in range(100000):
        count_py += 1
start_py = utime.ticks_us()
test()
end_py = utime.ticks_us()
duration_py = utime.ticks_diff(end_py, start_py) / 1000 # Convert to milliseconds
print(f"MicroPython Speed test Finished: {duration_py:.2f} ms\n")


# 2. MicroPython Native Loop Test
print("Starting MicroPython Native Loop Test...")
@micropython.native
def test():
    count_py = 0
    for i in range(100000):
        count_py += 1
start_py = utime.ticks_us()
test()
end_py = utime.ticks_us()
duration_py = utime.ticks_diff(end_py, start_py) / 1000 # Convert to milliseconds
print(f"MicroPython Speed test Finished: {duration_py:.2f} ms\n")


# 3. MicroPython Loop Test
print("Starting MicroPython Loop Test...")
start_py = utime.ticks_us()

count_py = 0
for i in range(100000):
    count_py += 1

end_py = utime.ticks_us()
duration_py = utime.ticks_diff(end_py, start_py) / 1000 # Convert to milliseconds
print(f"MicroPython Finished: {duration_py:.2f} ms\n")

# 4. C
c_code = "int main() { int count_c = 0; while(c < 100000){ c++; } return 0; }"

print("Starting C Loop Test...")

start_c = utime.ticks_us()

c.run(c_code)

end_c = utime.ticks_us()
duration_c= utime.ticks_diff(end_c, start_c) / 1000 # Convert to milliseconds
print(f"C Finished: {duration_c:.2f} ms\n")

del c
c = None


# 5. MJS (JavaScript)
js_code = "let count_js = 0; for (let i = 0; i < 100000; i++) {count_js++;}"

print("Starting MJS (JavaScript) Loop Test...")
start_js = utime.ticks_us()

mjs.run(js_code)

end_js = utime.ticks_us()
duration_js = utime.ticks_diff(end_js, start_js) / 1000 # Convert to milliseconds
print(f"MJS Finished: {duration_js:.2f} ms\n")

del mjs
mjs = None

vm.__cleanup()
del vm
vm = None