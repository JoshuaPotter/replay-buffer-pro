"""What differs between the systems the tests run on. Both modules have the same functions and constants."""

import os

if os.name == "nt":
    from machine_windows import *  # noqa: F403
else:
    from machine_linux import *  # noqa: F403
