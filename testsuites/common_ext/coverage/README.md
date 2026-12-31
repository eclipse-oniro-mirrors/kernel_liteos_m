# Kernel code coverage guide

## Steps

### 1. Build

```bash
bash ~/.config/opencode/skills/board-test-runner/scripts/qemu-system-arm/compile.sh
bash ~/.config/opencode/skills/board-test-runner/scripts/ws63/compile.sh
```

### 2. Run the tests (the serial log is captured automatically)

```bash
bash ~/.config/opencode/skills/board-test-runner/scripts/qemu-system-arm/run.sh
bash ~/.config/opencode/skills/board-test-runner/scripts/ws63/run.sh
```

### 3. Generate the coverage report

```bash
bash kernel/liteos_m/testsuites/common_ext/coverage/gen_coverage.sh <2>
```

## Checks

| Check | How |
|---|---|
| coverage macro active | `grep LOSCFG_TEST_KERNEL_COVERAGE out/<board>/<product>/config.h` is defined |
| dump completed | the log ends with `GCOV_DUMP_START` ... `GCOV_DUMP_DONE`, with one `GCOV_BEGIN`/`GCOV_END` frame per file group |
| a .h change has no effect | the toolchain does not track header dependencies: touch the .c files (or all sources) and rebuild |
| report is 0% / version error | do not pass `--gcov-tool`; `gen_coverage.sh` matches it automatically |
