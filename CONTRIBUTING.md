# Contributing

1. **Run the tests first:** `make -C tests` (Ubuntu or WSL). They need no
   board and run with AddressSanitizer and UBSan.
2. **Keep hardware-free logic hardware-free.** Anything that decides
   something (calibration, the curve, buttons, the report layout, USB
   requests, LED patterns) goes in `core/`, with a test in `tests/`. Write
   the test first. `firmware/` only moves data between the pins, `core/`
   and USB.
3. **If you change how pointing feels** (anything in `tuning.h` or the
   pipeline), run `make -C host run` and compare the numbers before and
   after. If a scenario test fails, the change broke something a user would
   notice; fix the change, not the test.
4. **Prove a new test can fail.** Break the code it guards on purpose and
   watch it go red before you trust it.
5. **Build without warnings:** `make -C firmware` builds with `-Werror`.
6. **Update the docs in the same pull request** when you change a pin, a
   button, the USB descriptors or a tuning number: `README.md`,
   `docs/design.md`, `VERIFY_ON_HARDWARE.md`, `firmware/board.h`.
7. **Never trust the host:** every USB request is checked (length, index,
   values) in `core/src/hid.c` and anything unexpected is refused.
8. Commit messages: `feat: ...`, `fix: ...`, `docs: ...`, `test: ...`, `ci: ...`.
