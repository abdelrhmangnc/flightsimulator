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
| Variables are initialized at declaration | 142, 143 | clang-tidy |
| Returned errors are tested | 115 | `[[nodiscard]]`, warnings as errors |
| No exact floating-point equality tests | 202 | `-Wfloat-equal` |
| Fixed-width types | 209 | clang-tidy, review |
| Warnings are fixed, not suppressed. An unavoidable suppression has a reason beside it | 218 | Review |

Warning set: `-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow -Wold-style-cast
-Wdouble-promotion -Wfloat-equal -Wnull-dereference -Werror`.

## Deviations from JSF++

JSF++ requires approval to break any rule (AV Rules 4 and 5). It also requires each deviation from a
"shall" rule to be documented in the file that contains it (AV Rule 6). DEV-1 to DEV-11 were
approved on 2026-12-22. **DEV-12 is new and awaits approval.** Source files that use a "shall" deviation will also note it in their header comment.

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
| DEV-12 | 168 | shall | Fold expressions over the comma operator, in `Property_store.cpp` | The C++17 way to visit every element of a tuple; the alternative is six repeated calls each time |

AV Rule 16 restricts the libraries usable in safety-critical code. None of libxml2, Eigen, ERFA, or the desktop
standard library is claimed to meet it, which is one reason this framework is not suitable for such use.

