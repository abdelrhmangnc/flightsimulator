# Generic Autopilot Framework

A vehicle-independent C++17 framework for building, configuring, and testing autopilot
software components in simulation. For civilian robotics research and education.

**Status: all six planned phases are complete.** Simulated systems can be configured in XML, run, logged,
and replayed. [The assessment](docs/assessment.md) says what works, what does not, and what was not tried.

This is not flight-ready software. It contains no operational control algorithms and issues no
physical actuator commands, and it makes no claim of compliance with, or certification to, any
standard.

| Document | Read it for |
|---|---|
| [Developer guide](docs/developer-guide.md) | Adding a component, vehicle, controller, or sensor |
| [Architecture](docs/architecture.md) | Structure, execution model, lifecycle, error handling, risks |
| [Decisions](docs/decisions.md) | Each major choice, its alternatives, and its cost |
| [Interfaces](docs/interfaces.md) | Public C++ API |
| [Configuration reference](docs/configuration-reference.md) | XML files and rules |
| [Component reference](docs/component-reference.md) | Ports and parameters of every component type |
| [JSBSim airplanes](docs/jsbsim.md) | Optional airplanes from an established flight simulator |
| [The simulation on an STM32](docs/stm32.md) | Building with STM32CubeIDE, and what was tried |
| [Logs and reports](docs/logging.md) | Files that a run writes, and replay |
| [Verification](docs/verification.md) | What was checked, failure modes, and known gaps |
| [Requirements](docs/requirements.md) | Requirements, assumptions, and traceability |
| [Coding standard](docs/coding-standard.md) | Rules, enforcement, and JSF++ deviations |
| [Implementation plan](docs/implementation-plan.md) | Phases 2 to 6 and their exit criteria |

## Build

On Ubuntu 24.04, with GCC 13 or Clang 18:

    sudo apt-get install cmake ninja-build g++ libxml2-dev libeigen3-dev liberfa-dev libgtest-dev
    cmake --preset gcc-release
    cmake --build --preset gcc-release
    ctest --preset gcc-release

On Windows, install [MSYS2](https://www.msys2.org). Then open **MSYS2 UCRT64** from the Start menu, not another
MSYS2 window, and run:

    pacman -S --needed git mingw-w64-ucrt-x86_64-{gcc,cmake,ninja,libxml2,eigen3,gtest,python}
    git clone https://github.com/abdelrhmangnc/flightsimulator
    cd flightsimulator/GenericAutopilot
    cmake --preset gcc-release
    cmake --build --preset gcc-release
    ctest --preset gcc-release

The first `cmake` command also downloads the source of ERFA. The result is an ordinary Windows program,
`gaf_run.exe`. It needs DLLs of MSYS2, so start it from the same window, or add `C:\msys64\ucrt64\bin` to your
`PATH`.

### Visual Studio

This creates a solution for Visual Studio 2022 with one project for each library, program, and test, sorted into
folders. JSBSim is included. You need the workload *Desktop development with C++*, Python, and
[vcpkg](https://github.com/microsoft/vcpkg), which builds the libraries. In **Developer PowerShell**:

    git clone https://github.com/microsoft/vcpkg C:\vcpkg
    C:\vcpkg\bootstrap-vcpkg.bat
    $env:VCPKG_ROOT = "C:\vcpkg"
    git clone https://github.com/abdelrhmangnc/flightsimulator
    cd flightsimulator\GenericAutopilot
    cmake --preset visual-studio
    cmake --open build\visual-studio

For Visual Studio 2026, use `visual-studio-2026` in both places. The first `cmake` command builds the libraries, which
takes several minutes. Then press F5 in Visual Studio to run the helicopter-hold example. Its logs go to `log`.

**Without vcpkg:** some networks block the programs that vcpkg downloads. The preset `visual-studio-source` needs no
vcpkg and no `VCPKG_ROOT`. It gets the source code of the libraries, with Git from GitHub and as archives from
files.pythonhosted.org, and builds them as part of the solution:

    cmake --preset visual-studio-source
    cmake --build --preset visual-studio-source --parallel
    cmake --open build\visual-studio-source

The `.sln` file is generated, so change `CMakeLists.txt` instead of the project settings. To build and test without
opening Visual Studio, use `cmake --build --preset visual-studio` and `ctest --preset visual-studio`.

### STM32

The helicopter example also runs on an STM32F4 microcontroller, as a simulation without any control of hardware.
[The simulation on an STM32](docs/stm32.md) explains how to build it with STM32CubeIDE.

Dependencies: libxml2 (XML and XSD), Eigen and ERFA (math), GoogleTest (tests only).

## Try it

    ./build/gcc-release/examples/gaf_run examples/configurations/rover.xml

This runs one simulated minute in a fraction of a second and writes CSV files to `log/rover`.
`--output <directory>` chooses another place.

To see the run as charts, with [`plot_run.py`](tools/plot_run.py):

    python3 tools/plot_run.py log/rover --open

It writes `plots.html` to the log directory and needs nothing but Python. [Logs and reports](docs/logging.md)
says more.

| Configuration | Shows |
|---|---|
| `signals.xml` | A signal that is interrupted: its reader notices, reports it, and recovers. Also a message channel |
| `signals-real-time.xml` | The same system paced by the real clock |
| `rover.xml`, `multirotor.xml`, `boat.xml`, `helicopter.xml` | The same loop with four different mock vehicles. Only configuration differs. The boat drifts with a current and can turn only while moving. The helicopter lifts off once its rotor is up to speed |
| `helicopter-hold.xml` | The helicopter climbs to a height, turns to a heading, and holds both |
| `attitude.xml` | Vector and attitude properties: an arm on a tilted turntable |
| `tutorial.xml` | The system built in the developer guide |
| `jsbsim-airplane.xml`, `jsbsim-glider.xml` | Realistic airplanes, in the [optional build with JSBSim](docs/jsbsim.md) |
| `replay.xml` | Recorded data in place of a vehicle, and what happens when it ends |

Apart from the JSBSim airplanes, the vehicles are mocks with simplified motion. Controllers
are open-loop mocks, except in `helicopter-hold.xml`: its two teaching controllers work on the mock vehicles and
must not be used to operate a real one.

## License

[MIT](LICENSE). It covers this directory only, not `../Eureka`. The optional JSBSim is downloaded, not included,
and is licensed under LGPL-2.1.
