# Coding standard

The basis is the *Joint Strike Fighter Air Vehicle C++ Coding Standards* (JSF++), applied where it
makes sense for C++17, with ideas from MISRA C++ and AUTOSAR C++. **No compliance is claimed.**
Rule numbers below were checked against [document 2RDU00001 Rev C, December 2005](https://www.stroustrup.com/JSF-AV-rules.pdf).

## Rules and enforcement

| Rule | AV Rule | Enforced by |
|---|---|---|
| Types and namespaces start with a capital, acronyms are uppercase, words are joined by `_` (`Property_store`, `GAF::HAL`) | 45, 49, 50 | clang-tidy, review |
| Functions, variables, constants, and enumerators are lowercase | 51, 52 | clang-tidy |
| Braces on their own lines; lines up to 120 characters; no tabs | 41, 43, 60, 61 | clang-format (CI) |
| `#ifndef` guards, not `#pragma once`; no identifier starts with `_` | 26, 27, 47 | `check_conventions.py`, review |
| Includes use `<...>` | 33 | `check_conventions.py` |
| Functions up to 200 lines, cyclomatic complexity up to 20 | 1, 3 | clang-tidy (line limit and cognitive complexity as a proxy), review |
| No exceptions in framework targets | 208 | `-fno-exceptions` |
| No heap allocation after initialization | 206 | Allocation-counting test |
| No recursion | 119 | clang-tidy |
| No unencapsulated global data | 207 | clang-tidy, review |
| No unsigned arithmetic, no mixed signedness | 162, 163 | Compiler for mixing, review |
| No C-style casts and no `dynamic_cast` | 178, 185 | Compiler, clang-tidy, `check_conventions.py` |
| No unions, `goto`, or `continue` | 153, 189, 190 | `check_conventions.py` |
| No comma operator, no variadic functions | 108, 168 | `check_conventions.py` |
| No side effects to the right of `&&` or `\|\|` | 157 | Review |
| `if`/`else if` chains end in `else` or a comment | 192 | Review |
| Variables are initialized at declaration | 142, 143 | clang-tidy |
| Returned errors are tested | 115 | `[[nodiscard]]`, warnings as errors |
| No exact floating-point equality tests | 202 | `-Wfloat-equal` |
| Fixed-width types | 209 | `check_conventions.py` |
| No defects known to a second analyzer | | cppcheck (CI) |
| Warnings are fixed, not suppressed. An unavoidable suppression has a reason beside it | 218 | Review |

Warning set: `-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow -Wold-style-cast
-Wdouble-promotion -Wfloat-equal -Wnull-dereference -Werror`. Visual Studio: `/W4 /WX`.

## Deviations from JSF++

JSF++ requires approval to break any rule (AV Rules 4 and 5). It also requires each deviation from a
"shall" rule to be documented in the file that contains it (AV Rule 6). DEV-1 to DEV-11 were
approved on 2026-12-22. DEV-12 was withdrawn: the code now meets Rule 168. DEV-13 to DEV-15 were
found in the audit below and describe existing code. They were accepted on 2026-12-23, when the owner
asked for the work to be completed without waiting for approvals; the owner did not comment on them
individually. DEV-16 and DEV-17 came with JSBSim ([D15](decisions.md)) and were
approved on 2026-12-23. DEV-18 came with the Windows build and was approved on the same day.
DEV-19 and DEV-20 came with the STM32 example and Visual Studio, and were approved on 2026-12-24.

| ID | AV Rule | Strength | Deviation | Reason |
|---|---|---|---|---|
| DEV-1 | 8 | shall | C++17 instead of C++ 2002 | Required by the brief |
| DEV-2 | 113 | will | Early return for error checks | Clearer than nested conditions when every call returns a status. The rule itself allows this where a single exit would obscure control flow |
| DEV-3 | 175 | shall | `nullptr` instead of `0` | Type-safe; did not exist in 2002 |
| DEV-4 | 163 | shall | `std::size_t` arithmetic for container sizes and indexes | Imposed by the standard library; all other arithmetic is signed |
| DEV-5 | 215 | will | Pointer arithmetic inside `Span` | Confined to one class so other code needs none |
| DEV-6 | 29, 31 | shall, will | One assertion macro | C++17 has no other way to capture the source location |
| DEV-7 | 26, 28 | shall, will | Conditional compilation for libxml2 version differences | Its callback type changed between versions; confined to the XML wrapper |
| DEV-8 | 182 | shall | Pointer casts in the XML wrapper | libxml2 passes callback context as `void*` and text as `unsigned char*` |
| DEV-9 | 130, 132 | will | Comments only where they add information | Commenting every statement and member repeats the code |
| DEV-10 | 208 | shall | Tests are built with exceptions enabled | GoogleTest; test code only |
| DEV-11 | 97 | shall | C arrays passed to ERFA in the math wrapper | ERFA's C interface requires them |
| DEV-13 | 48 | will | A type and a variable, or a member and its accessor, may differ only by case or a trailing `_` (`Status status`, `slip_` and `slip()`) | Follows from the capitalized type names of Rule 50; the compiler rejects any mix-up |
| DEV-14 | 58 | will | More than two parameters may share a line if they fit; otherwise each gets its own line | clang-format 18 cannot enforce the stricter form |
| DEV-15 | 133 | will | The introductory comment omits the file name and legal statement | The file name repeats what is visible. The MIT license in `LICENSE` covers every file |
| DEV-16 | 208 | shall | `src/jsbsim` is compiled with exceptions and catches them | JSBSim throws. Every call to it is wrapped, so no exception leaves the adapter |
| DEV-17 | 206 | shall | The JSBSim airplane allocates memory while running | JSBSim does so internally. Optional simulation target only |
| DEV-18 | 26 | shall | Conditional compilation in `tests/support/Allocation_counter.cpp` and `tests/integration/Jsbsim_tests.cpp` | Windows has no `std::aligned_alloc` or `setenv`; test code only |
| DEV-19 | 47, 182, 209 | shall | Fixed register addresses, names that start with `_`, and `int` in `examples/stm32/Board_stm32f4.cpp` | A chip's registers and the functions its C library calls are given; example code only |
| DEV-20 | 208 | shall | Visual Studio builds the framework with exceptions enabled | Its standard library does not officially support turning them off. The framework throws none, which the other builds enforce |

AV Rule 16 restricts the libraries usable in safety-critical code. None of libxml2, Eigen, ERFA, or the desktop
standard library is claimed to meet it, which is one reason this framework is not suitable for such use.

## Audit of 2026-12-23

The code of Phases 1 to 3 was compared with the JSF++ rules that
the Polyspace Bug Finder documentation lists as checkable ("JSF AV C++ Coding Rules", R2026b).
**Polyspace itself was not run.** One-off clang-query searches, text searches, and `lizard` were used
instead, so a Polyspace run may still report more.

Found and fixed:

| AV Rule | Finding |
|---|---|
| 157 | Four conditions called a function with side effects to the right of `&&` or `\|\|` |
| 168 | Two comma folds (formerly DEV-12) |
| 192 | One `if`/`else if` without a final `else` |
| 209 | `int` used directly in the XML wrapper and in template parameters |

Results that a strict checker would still report, besides the deviations above:

- **Rule 68:** compiler-generated copy operations are not mentioned where they are correct. Rule 80
  asks for this. Classes that must not be copied delete them.
- **Rule 99:** an unnamed namespace inside `GAF::Math` or `GAF::XML` is a third level, but adds no name.
- **Rule 194:** a `switch` over an enumeration has no `default`. The rule allows this if every value is
  handled, and the compiler checks that.
- **Rule 151:** a few literals appear in type definitions and in three-element vector code, such as
  `Vector<3>` and `xyz[2]`.
- **Rule 122 (should):** some trivial accessors are defined in `.cpp` files.

Code of Phases 4 to 6 was checked on the same day for Rules 110, 157, 160, 168, 184, 192, 200, and 206, with no
violations found.

The largest cyclomatic complexity is 18; the limit is 20. Not examined systematically: Rules 113 (see
DEV-2), 136, 137, 203, and 204.
