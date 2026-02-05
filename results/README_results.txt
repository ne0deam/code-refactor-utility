check_refactor:
- ./check_refactor.sh passed for all test cases.

ASan:
- Demonstration example shows memory leak before refactoring due to non-virtual base destructor.
- After refactoring, LeakSanitizer reports no leaks.
- See asan_before.txt / asan_after.txt.

Performance:
- System perf tool is not available in the container.
- Performance measured using bash built-in 'time'.
- Repeated runs (50 iterations) show reduced execution time after removing copies in range-for loops.
- See perf_before.txt / perf_after.txt.
