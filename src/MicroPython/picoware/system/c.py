"""C engine wrapper.

Methods:
    - exec(path: str | list[str]): Executes the C code from the specified file path(s) and returns the result.
    - run(c_code): Executes the provided C code and returns the result.
"""

from c import C
