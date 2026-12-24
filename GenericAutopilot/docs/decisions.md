# Architecture decision record

D1 to D14 were **accepted** by the project owner on 2026-12-22, and D15 to D19 on 2026-12-23,
and D20 and D21 on 2026-12-24. Later
changes add a new entry that supersedes the old one, rather than rewriting it.

## D1. New directory, leaving `Eureka` alone
The framework lives in `GenericAutopilot/`. `Eureka` is not reused or modified.
- **Why:** `Eureka` does not compile with GCC or Clang. Its `_ALLOCATOR_H` include guard is the one
  libstdc++ uses, so its allocator disappears whenever `<memory>` or `<iostream>` comes first. It
  also has defects, including `Array::get` indexing by row count instead of column count,
  `transpose` copying without transposing, and an allocator that ignores its own overflow.
- **Alternative:** repair and reuse it. That is a separate project, and established
  libraries cover the need (D14).
- **Kept from it:** the JSF++ naming style.

## D2. libxml2 for XML and XSD
- **Why:** XSD validation is required. libxml2 provides it, does not use exceptions, and is widely packaged.
- **Alternatives:** Xerces-C++ also validates XSD, but uses exceptions and is much larger. pugixml and
  TinyXML-2 have no XSD support. Writing a validator is not justified.
- **Cost:** a C dependency with manual ownership, wrapped in one source directory. XSD 1.0 only, so
  cross-references are checked in C++.

## D3. No exceptions in framework code
Framework targets build with `-fno-exceptions` and return `Status` or `Result`.
- **Why:** the requirement is no uncontrolled exceptions in runtime code, and JSF++ prohibits them (AV Rule 208).
- **Alternative:** exceptions during startup only. This gives shorter startup code but two error styles.
- **Cost:** more explicit checks. Running out of memory at startup terminates the program. Tests are
  built with exceptions enabled because GoogleTest is.

## D4. Allocate during startup, never while running
This is what AV Rule 206 requires. Standard containers are allowed until the system is `initialized`. After that, any allocation fails a test.
- **Alternative:** fixed-capacity containers everywhere. This forces arbitrary limits on
  configuration size for no benefit at startup.

## D5. Values are visible immediately, and feedback is declared
A reader sees what its producer wrote earlier in the same tick. Loops need `delayed="true"`.
- **Alternative:** publish all outputs at the end of each tick. Order would not matter, but a chain
  of N components would add N ticks of hidden delay.
- **Cost:** execution order matters, so it is computed, recorded in the snapshot, and tested.

## D6. Late ticks slip rather than skip
- **Alternatives:** skipping ticks would make slow components miss their turn. Catching up runs
  bursts just when the system is overloaded.
- **Cost:** framework time falls behind wall time after an overrun. This is recorded, but is not
  acceptable for hardware, so a hardware backend needs a new decision.

## D7. Integer time derived from the tick count
- **Alternative:** accumulate a floating-point or nanosecond step. Rates such as 600 Hz drift.
- **Cost:** component rates must divide the base rate. Rates below 1 Hz are not supported at first.

## D8. Explicit component registration
Applications call a function such as `register_demo_components(registry)`.
- **Alternative:** self-registering static objects. They need mutable globals, depend on
  initialization order, and can be silently dropped when linked from a static library.
- **Cost:** adding a component type changes one line in the application, never in the framework.

## D9. Units are checked at startup, not in the C++ type system
Time and ids have distinct C++ types. Physical values are `float64` plus unit metadata.
- **Alternative:** a compile-time units library. Connections come from XML, so the check must exist
  at startup anyway, and the libraries add a large dependency.
- **Cost:** a unit mistake inside one component is not caught by the compiler.

## D10. Lifecycle state belongs to the manager
- **Alternative:** a base class that implements the state machine. Derived classes can bypass it,
  and every component inherits framework state.

## D11. One interface for mock vehicles and external simulators
- **Alternative:** a separate `Simulation_adapter`. It would have the same operations as `Vehicle_adapter`.

## D12. The execution plan is the backend boundary
The plan is immutable data and the engine interprets it. There is no abstract backend class yet.
- **Why:** an interface with one implementation would be a guess. The plan already carries the
  precedence a parallel backend needs.

## D13. GoogleTest for tests, all dependencies from system packages
- **Alternatives:** Catch2 and doctest are also suitable. GoogleTest has fixtures, parameterized
  tests, and death tests, and is packaged everywhere.
- **Why system packages:** nothing is vendored or downloaded during a build. D15 makes one optional exception.
- **Cost:** versions vary by distribution, so CMake states a minimum and CI records what it used.

## D14. Eigen for linear algebra, ERFA for Earth geometry and astronomy
A new `math` target wraps both. Components, controllers, and vehicle models may use it. The framework
core does not depend on it.
- **Eigen** (C++, header-only) supplies vectors, matrices, quaternions, and decompositions. It is widely
  used in robotics and simulation. Fixed-size types need no heap.
- **ERFA** (C, BSD-3-Clause) supplies WGS84 conversions, time scales, and Earth rotation. It is derived,
  with permission, from the International Astronomical Union's SOFA library. It covers only 3-vectors
  and 3x3 matrices, so it cannot replace Eigen.
- **Alternatives:** GSL is C and well established, but is GPL-licensed, which would constrain the
  framework's license, and its usual interface allocates on the heap. CMSIS-DSP is C and made for
  embedded use, but is centered on single precision and Arm. NASA's SPICE toolkit is aimed at mission
  geometry and relies on data files and global state. LAPACK is oriented to large matrices.
- **Rules:** only fixed-size Eigen types while running, enforced by building tests with
  `EIGEN_RUNTIME_NO_MALLOC`. `EIGEN_MPL2_ONLY` is always defined, which excludes Eigen's LGPL code. Eigen
  expressions are not stored in `auto` variables, because they can refer to expired temporaries.
- **Rotation convention:** Eigen rotates vectors, whereas ERFA's rotation matrices rotate the
  reference frame. For the same angle, one is the transpose of the other. Rotation types in `math`
  therefore name both frames, and raw ERFA matrices never leave the wrapper.
- **Cost:** Eigen is template-heavy and hard to review against JSF++. Neither library is claimed to be
  certified for safety-critical use.

## D15. JSBSim as the first external simulator

- **Decision (2026-12-23):** an optional target `jsbsim` adapts JSBSim 1.3.3 to `Vehicle_adapter` (D11). It is
  off by default. The owner asked for an open-source flight simulator, and approved this choice and the details
  below on the same day.
- **Why JSBSim:** it is a library rather than a program, has no graphics, is deterministic with a fixed
  step, comes with civil airplanes and gliders, and has been in use for over 20 years.
- **Alternatives:** FlightGear uses JSBSim itself and adds graphics, a separate process, and network timing,
  which would end exact repetition. Gazebo is centered on robots and brings many dependencies. X-Plane is
  not open source.
- **Exception to D13:** Ubuntu has no JSBSim package. CMake downloads the release from PyPI, which holds the
  complete C++ source, and checks a pinned SHA-256.
- **Cost:** JSBSim throws exceptions and allocates memory in each step (DEV-16, DEV-17), and its license is
  LGPL-2.1. Keeping it optional keeps all three out of every other build.
- **Rejected:** JSBSim's own reset, because two of the three aircraft tested did not repeat exactly after it.
  The adapter loads the aircraft again.

## D16. Vector and attitude properties are plain data

- **Decision (2026-12-23):** two more property types, `vector3` (x y z) and `attitude` (unit quaternion w x y z).
  The owner asked for them and approved the details below on the same day. This replaces the first
  version's rule that a vector is several properties.
- **Why:** the numbers of a vector then share one time and one quality, so a reader can never combine the
  north of one moment with the east of another. One connection replaces three or four.
- **Plain structs in `core`, not Eigen types:** the framework stays free of Eigen (D14). `math` converts them
  with `from_value` and `to_value`.
- **Quaternion rather than angles or a matrix:** it has no singularity and only one constraint, which every
  write checks. A quaternion that is not of unit length to about 1e-6 is rejected, not repaired, because it
  usually means a mistake.
- **One meaning for `attitude`:** body to north-east-down, the convention of `math`. Other rotations, such as
  a sensor's mounting angle, would need their own type.
- **Channels stay lists of numbers.** A vector takes three places and an attitude four. The interfaces of
  vehicles, controllers, and sensors did not change, and code without vectors works as before.
- **Alternatives:** general arrays would need a size in every descriptor and could not check a quaternion.
  Groups of scalar properties would keep the problem of mixed times.
- **Cost:** the coordinate frame of a `vector3` is not checked. Connecting a body vector to an input that
  expects north-east-down is accepted if the units agree, just as with single numbers before.

## D17. Coordinate frames are checked at startup, like units

- **Decision (2026-12-23):** a `vector3` property, port, or channel can name its coordinate frame. If a port
  names one, the connected property must name the same one, or configuration fails. This removes the cost
  stated in D16. The owner asked for the check and approved the details below on the same day.
- **Not stating a frame is an error** where a port expects one. Accepting it would leave the mistake hidden in
  exactly the configurations that were written with less care.
- **A port may accept any frame**, for components such as filters that treat all frames alike. It is the
  component's author who decides this, not the configuration.
- **Frames are names, not a fixed list**, because vehicles have their own, such as a camera or a wheel.
  `body`, `ned`, and `ecef` are defined in `GAF/core/Frames.h` and correspond to the types in `math`.
- **No automatic conversion.** Converting needs an attitude of a certain moment, so it belongs in a component
  that shows where it comes from, such as `demo.body-to-ned`.
- **Alternatives:** frame types in C++ only, as in `math`, cannot see connections made in XML. A tree of frames
  with conversions between them, as in ROS, is more than a startup check needs.
- **Cost:** a frame says how axes point, not where the origin is or at which moment. A path through a port that
  accepts any frame is checked only on each side. Parameters and recordings do not state frames.

## D18. Windows through MSYS2, with ERFA built from source

- **Decision (2026-12-23):** Windows is supported with GCC from MSYS2 (UCRT64), and tested on every push. The owner
  asked for a Windows build and approved the details below on the same day.
- **Why MSYS2:** it has the same compiler and nearly all dependencies as packages, so the build files, warnings,
  and presets stay the same. The programs are native.
- **Exception to D13:** ERFA is not installed there. With `GAF_DOWNLOAD_ERFA`, the default on Windows, CMake builds
  the same version 2.0.1 from the source in its Python package, with a pinned SHA-256, as for JSBSim (D15).
- **Alternatives:** Visual Studio would need its own set of warnings and options and a way to get the libraries.
  WSL runs the Linux build unchanged, but is not a Windows program.
- **Cost:** MSYS2 always provides the newest compiler and libraries, so its CI job can fail without a change here.

## D19. Teaching controllers that close the loop in simulation

- **Decision (2026-12-23):** two controllers, `simulation.height-hold` and `simulation.heading-hold`, close a loop
  around the mock vehicles. The owner asked for a simulation-only controller. This widens the scope of the
  brief, whose section 8 asked for mock controllers only. The owner approved the details below on the same day.
- **Still excluded:** operational control laws, flight-ready control loops, and commands to physical actuators.
  Actuators keep having no command interface.
- **Proportional only:** the demand is the error divided by a time constant. The mock vehicles follow a demanded
  rate by themselves, so nothing more is needed to reach the target, and there is no stored state that could
  build up while the helicopter waits on the ground.
- **One controller per quantity,** so that heading can be held by a boat too, and each is a short example.
- **In `simulation`, not in the framework core,** beside the mock vehicles they are meant for.
- **Cost:** nothing can technically stop somebody from connecting them to something else. The header, README, and
  this entry say that they are unfit for it: they do not notice a plausible but wrong measurement.

## D20. Visual Studio, with libraries from vcpkg

- **Decision (2026-12-24):** CMake also generates a solution for Visual Studio 2022 and 2026, with one
  project per target. The owner asked for it. This replaces the reason against Visual Studio in D18; MSYS2 stays.
- **Libraries:** vcpkg builds Eigen, libxml2, and GoogleTest, listed in `vcpkg.json`. ERFA and JSBSim are downloaded
  as before (D15, D18). The versions of the three are those of the installed vcpkg, not pinned.
- **Warnings:** `/W4` as errors. It has no equal of some GCC warnings, so GCC and Clang remain the stricter check.
- **Exceptions** stay enabled, because Microsoft's standard library does not officially support turning them off. The
  framework still throws none (DEV-20).
- **Without vcpkg (added 2026-12-24):** the owner's network refuses the programs that vcpkg downloads, and GitLab,
  where Eigen is hosted. With `GAF_DOWNLOAD_LIBRARIES`, CMake builds the three from pinned source instead. Eigen then
  comes from a Python package; its headers were compared with the 3.4.0 release and are identical.
- **Alternative:** hand-written project files would have to be kept in step with CMake.

## D21. The simulation on an STM32

- **Decision (2026-12-24):** `examples/stm32` runs a mock vehicle on a microcontroller. The owner asked for
  a way to run the framework from STM32CubeIDE.
- **Simulation only.** The brief excludes flight-ready configurations and actuator commands, and this does not
  change that: the program uses no peripheral except a serial port that sends logs.
- **Configuration as C++:** libxml2 and a file system do not belong on the chip, so `gaf_run --export-cpp` checks the
  XML and writes it as code. A test compares the stored code with the XML.
- **An example, not a new layer.** The framework needed no change except in its build files. `GAF_EMBEDDED` leaves out
  the libraries that need an operating system, Eigen, or ERFA.
- **Own startup code** for the STM32F4, without ST's libraries. It is short, needs no download or license, and runs in
  QEMU. Other chips supply two functions instead.
- **Cost:** a real board was not available, so clock, pin, and serial port are checked against an emulator only.
