# TwoStageStochasticBlock

[![Pipeline](https://gitlab.com/smspp/twostagestochasticblock/badges/develop/pipeline.svg)](https://gitlab.com/smspp/twostagestochasticblock/-/pipelines?ref=develop)
[![Release](https://gitlab.com/smspp/twostagestochasticblock/-/badges/release.svg)](https://gitlab.com/smspp/twostagestochasticblock/-/releases)
[![Doxygen](https://img.shields.io/badge/docs-Doxygen-blue)](https://smspp.gitlab.io/smspp-project/)
[![Sphinx](https://img.shields.io/badge/docs-Sphinx-blue)](https://smspp.gitlab.io/smspp-project/sphinx/api/TwoStageStochasticBlock/index.html)
[![Manual](https://img.shields.io/badge/docs-Manual-blue)](https://smspp.gitlab.io/smspp-project/manual/)
[![C++ Standard](https://img.shields.io/badge/C%2B%2B-20-blue.svg)](https://en.cppreference.com/w/cpp/20)
[![License: LGPL v3](https://img.shields.io/badge/License-LGPL_v3-blue.svg)](https://www.gnu.org/licenses/lgpl-3.0)
[![Platforms](https://img.shields.io/badge/platform-Linux%20%7C%20macOS%20%7C%20Windows-lightgrey)](https://github.com/SMSpp-Project/smspp-project/actions/workflows/platforms.yml)

SMS++ Block for two-stage stochastic programming problems.

The `TwoStageStochasticBlock` is a `:Block` that represents a two-stage
stochastic programming problem contained in its inner `Block`. It currently
supports the "Lagrangian version" of the formulation by building the
explicit form of a two-stage stochastic problem by:

- creating N copies of the inner deterministic `Block` (one per scenario)

- adding non-anticipativity constraints to ensure first-stage variables
  are the same across all scenarios

- combining objectives weighted by probabilities.

TODO: We need `Objective::scale()` to be implemented. Currently we have a
workaround for `LinearFunction` objectives (like those of
`CapacitatedFacilityLocationBlock` or `UCBlock`) that should be replaced.

The class uses serialization/deserialization to create copies of the inner
`Block`, which works for all `Block` types without requiring them to implement
any special copy methods. The inner `Block` is serialized once and then
deserialized N times to create independent copies for each scenario.

Scenario data is applied automatically when a `ScenarioGenerator` is provided,
either through deserialization (when a `ScenarioSet` is present in the netCDF)
or by explicitly setting one via `set_scenario_generator()`. The class uses
the `StochasticBlock` as a temporary "applicator" for scenarios: it sets each
Block copy as the inner block of `StochasticBlock`, applies the scenario data
through the `StochasticBlock::set_data()` method (which uses the
`DataMappings`), then restores the original inner `Block`. This approach
eliminates the need for `DataMapping::set_caller()` and provides a cleaner
architecture.


## Getting started

These instructions will let you build TwoStageStochasticBlock on your system.

The module also comes ready-made: on Ubuntu as `libsmspp-tssb-dev` (and
`smspp-tssb` for the tool), in vcpkg as `smspp[core,tssb]`, and in the other
channels that the [installation
guide](https://smspp.gitlab.io/smspp-project/latest/manual/chapters/E-installing.html) of
SMS++ lists. What follows is about building it yourself.

### Requirements

- [SMS++ StochasticBlock](https://gitlab.com/smspp/stochasticblock).
  which in turn requires the "core SMS++"

### Build and install with CMake

Configure and build the library with:

```sh
mkdir build
cd build
cmake ..
cmake --build .
```

The library has the same configuration options of
[SMS++](https://smspp.gitlab.io/smspp-project/latest/manual/guides/Customize-the-Configuration.html).

Optionally, install the library in the system with:

```sh
cmake --install .
```

### Usage with CMake

After the library is built, you can use it in your CMake project with:

```cmake
find_package(TwoStageStochasticBlock)
target_link_libraries(<my_target> SMS++::TwoStageStochasticBlock)
```

### Build and install with makefiles

Carefully hand-crafted makefiles have also been developed for those unwilling
to use CMake. Makefiles build the executable in-source (in the same directory
tree where the code is) as opposed to out-of-source (in the copy of the
directory tree constructed in the build/ folder) and therefore it is more
convenient when having to recompile often, such as when developing/debugging
a new module, as opposed to the compile-and-forget usage envisioned by CMake.

Each executable using `TwoStageStochasticBlock` has to include a "main
makefile" of the module, which typically is either [makefile-c](makefile-c)
including all necessary libraries comprised the "core SMS++" one, or
[makefile-s](makefile-s) including all necessary libraries but not the "core
SMS++" one (for the common case in which this is used together with other
modules that already include them). A relevant example is the
[tssb_solver](https://gitlab.com/smspp/tools/-/blob/develop/tssb_solver/tssb_solver.cpp?ref_type=heads) available in the
[tools](https://gitlab.com/smspp/tools) repository. The makefiles in turn
recursively include all the required other makefiles, hence one should only
need to edit the "main makefile" for compilation type (C++ compiler and its
options) and it all should be good to go. In case some of the external
libraries (say, StOpt) are not at their default location, it should only be
necessary to create the `../extlib/makefile-paths` out of the
`extlib/makefile-default-paths-*` for your OS `*` and edit the relevant bits
(commenting out all the rest).

Check the [SMS++ configuration guide](https://smspp.gitlab.io/smspp-project/latest/manual/guides/Customize-the-Configuration.html#location-of-external-libraries)
for further details.

## Tests

The [test](test) folder contains a tester for `TwoStageStochasticBlock`, which
loads an instance from a netCDF file, attaches one or two `:Solver` through a
`BlockSolverConfig` and compares their results.

## Getting help

If you need support, you want to submit bugs or propose a new feature, you can
[open a new issue](https://gitlab.com/smspp/twostagestochasticblock/-/issues/new).

## Contributing

Please read [CONTRIBUTING.md](CONTRIBUTING.md) for details on our code of
conduct, and the process for submitting merge requests to us.

## Authors

### Current Lead Authors

- **Donato Meoli**  
  Dipartimento di Informatica  
  Università di Pisa

### Contributors

- **Antonio Frangioni**  
  Dipartimento di Informatica  
  Università di Pisa

## License

This code is provided free of charge under the [GNU Lesser General Public
License version 3.0](https://opensource.org/licenses/lgpl-3.0.html) -
see the [LICENSE](LICENSE) file for details.

## Disclaimer

The code is currently provided free of charge under an open-source license.
As such, it is provided "*as is*", without any explicit or implicit warranty
that it will properly behave or it will suit your needs. The Authors of
the code cannot be considered liable, either directly or indirectly, for
any damage or loss that anybody could suffer for having used it. More
details about the non-warranty attached to this code are available in the
license description file.
