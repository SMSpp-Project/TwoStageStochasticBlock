# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.0.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Changed

- the coupling u - z of the leaves to the master copy of
  `get_Benders_form()` is an equality by default, which makes the form the
  problem whatever the recourse, and u - z <= 0 only when bit 1 of the
  `f_static_constraints_Configuration` declares the recourse monotone (it
  was u - z <= 0 always, a relaxation where the recourse is not monotone);
  `add_Benders_link()` takes the sense as an argument

- the Doxygen of `get_Benders_form()` and `add_Benders_link()` states the
  hypothesis under which the coupling u - z <= 0 of the Benders form is
  exact, monotone recourse (raising the here-and-now Variable never
  increases the value of a leaf), and that the form is a relaxation of the
  problem where it does not hold

- `get_Benders_form()` and `give_back_Benders_form()` are virtual, so that a
  derived class gives its own form, and their steps (the copies of the
  master, with their box and integrality, the cost taken out of the leaves
  and written back, the coupling rows, the wrapper of a leaf and its
  Objective) are protected static methods that such a form reuses

- the non-anticipativity constraints are in the anchor form by default,
  i.e., when the `BlockConfig` gives no `f_static_constraints_Configuration`;
  the sequential one, the default before, is asked with value 1

- the documentation of `TwoStageStochasticBlock` writes the two-stage
  problem and its extensive form (Birge and Louveaux 2011), cites the
  L-shaped method of Van Slyke and Wets (1969) for `get_Benders_form()`,
  says that any nonzero value of `f_static_constraints_Configuration` gives
  the sequential non-anticipativity form, and proves why the anchor one is
  better conditioned: the Gram matrix of its rows has condition number S,
  that of the sequential rows about 4 S^2 / pi^2

- the makefiles give the shared library of the module by default, a DLL on
  Windows, as CMake does, and its objects with `SMSppSTATIC` [see
  `lib/makefile-shared` of SMS++]

- the library is kept in whoever links it by a source that calls its
  `SMSpp_force_load_` function, the tests and the tools take the static
  libraries whole by the `WHOLE_ARCHIVE` feature of CMake and copy the DLLs
  next to them only where there are any, and the installed run-time path is
  the one of `smspp_install_rpath()`, with no test on the system or on the
  compiler [see `SMSppModule.cmake` of SMS++]; CMake 3.24 or later is needed

### Fixed

- bit 0 alone of the `f_static_constraints_Configuration` chooses the
  anchor or the sequential non-anticipativity, which any nonzero value
  chose before

- `TwoStageStochasticBlock_test` gives its scenarios the deleters of their
  `Variable` and has them delete their `Objective`, neither of which an
  `AbstractBlock` deletes

- `give_back_Benders_form()` no longer leaks the `Objective` of the form
  and of its wrappers, nor the containers of the copies of the design, of
  their boxes and of the coupling rows: `add_Benders_copies()` and
  `add_Benders_link()` tell the `AbstractBlock` to delete the containers,
  and `delete_Benders_form()` deletes the form and then its `Objective`,
  which an `AbstractBlock` does not delete, after taking the coupling rows
  out of the `Variable` of the leaves, which the destructor of an
  `AbstractBlock` would only `clear()`

- `deserialize()` gives the probability of each scenario as the weight of
  the Objective of its copy with no `Modification`: the `BlockWeightMod` of
  `eModBlck` reached the copy, being built, as an abstract `Modification`,
  which a `:Block` that rejects the ones it does not know (e.g.,
  `CapacitatedFacilityLocationBlock`) threw on; the unit test reads one of
  such `Block` with two probabilities

- a `deserialize()` that throws leaves the original inner `Block` in the
  `StochasticBlock` and each copy either in the scenarios or deleted, so that
  the destructor deletes every `Block` once: the copy that was the inner
  `Block` when the exception came was deleted twice, by the destructor and
  by the one of the `StochasticBlock`, and `new_Block()` died of it in place
  of returning `nullptr`; the unit test makes the second and the third
  deserialization of a `Block` throw

- the `TwoStageStochasticBlockSolution` keeps a copy of its own of the
  `Configuration` of the `Solution` of the scenarios, deleted with it and
  copied by `clone()`: before, `get_Solution()` leaked the
  `SimpleConfiguration< int >` it made of the bits from 3 on, and kept the
  pointer to the inner `Configuration` of a
  `SimpleConfiguration< std::pair< int , Configuration * > >`, which its
  owner deletes; `set_inner_Config()` copies its argument

- `TwoStageStochasticBlockSolution::scale()` scales the `Solution` of the
  scenarios, whose scaled copies it dropped (leaking them), leaving them
  as they were

- `take_Benders_cost()` sets the coefficient of the Variable to 0 instead of
  taking the Variable out of the LinearFunction, and
  `give_back_Benders_cost()` writes it back: a Block that keeps its
  Objective in its own data, e.g., a `BinaryKnapsackBlock`, does not read
  the removal of a Variable, and its Solver kept the cost of the design that
  the master pays already, which made the Lagrangian dual of a subproblem of
  the Benders form too large wherever a multiplier stayed at 0 (Kelley lower
  bound 354.97 above the optimum 344.44 in `batch-mmcf`)

- in the form of `get_Benders_form()` the sub-Block of a leaf carries the
  weight of the ancestors of the leaf below the `TwoStageStochasticBlock`,
  which was lost when the leaf was moved, e.g., the probability of a
  scenario stated on a Block between the two

## [0.5.0] - 2026-11-16


### Fixed

- the tester uses `smspp_terminate()` of the core, with which it aborts with
  a message when `std::terminate()` is called with no exception, e.g., by the
  destructor of a `std::thread` that can still be joined, where rethrowing
  the null exception crashed

- the installed module `smspp.twostagestochasticblock` could not be
  imported, since its package gave the interface of the module the target of
  the library by its name in the build tree, which an installed package does
  not have

## [0.4.0] - 2026-11-03

### Added

- the makefiles build the C++20 module `smspp.twostagestochasticblock` when
  `SMSppMOD` is not empty (e.g., `make SMSppMOD=1`), with clang++ 16 or
  later [see `lib/makefile-mod` of SMS++]

- `TwoStageStochasticBlockSolution` saves, writes back and serializes the
  dual values of the non-anticipativity constraints (bit 2 of the
  Configuration of `get_Solution()`, which threw before), and scales, sums
  and clones them: written into the Block before a `LagrangianDualSolver`
  is registered, they are its first multipliers, e.g., those of the
  continuous relaxation

- the C++20 module `smspp.twostagestochasticblock`
  (`src/TwoStageStochasticBlock.cppm`), which exports every name that the
  headers declare at namespace scope and re-exports `smspp.stochasticblock`,
  so that a source file can write `import smspp.twostagestochasticblock;` in
  place of the `#include` of the headers; it is built with the CMake option
  `SMSpp_BUILD_MODULE`, as the target
  `SMS++::TwoStageStochasticBlock_module`

### Changed

- the README leaves the channels that distribute SMS++ to the
  installation guide of the wiki (Installing-SMS++), keeping the names
  of the packages of the module

- the probability of a scenario is the weight of the Objective of its Block
  [see `Block::set_objective_weight()`], times the one the Block has read,
  given in `deserialize()`, rather than being multiplied into the
  coefficients of its Objective (`scale_objective_recursive()` is gone):
  any Objective is weighed, not only a `LinearFunction` or a
  `DQuadFunction`, and the data of the scenarios are those of the file;
  the Benders form moves the first-stage costs into the master with the
  weights

- the pipeline builds the module also with its makefiles, after CMake, and
  runs on a change of the makefiles too [see `ci/makefile` of the umbrella]

- `SMSpp_BUILD_MODULE` no longer stops the configuration when the C++20
  module cannot be built, i.e., with a CMake older than 3.28, a generator
  other than Ninja or Visual Studio, a compiler other than Clang 16 (with
  `clang-scan-deps`) or MSVC 19.34, or a module it imports that is not
  there: the option is turned off with a warning that says why, and the
  build goes on with the headers [see `cmake/CheckModule.cmake` of SMS++]

- `TwoStageStochasticBlockSolution::serialize()` writes the solutions of
  the scenarios stacked in the group `ScenarioSolution` [see
  `write_stacked()` of SMS++], in a time linear in the number of scenarios
  (the `Solution` of 200 scenarios of 88 units each took minutes to be
  written) and with the groups of the solution of one scenario however many
  the scenarios, rather than going over the 32767 groups a netCDF file
  holds (that of 20 scenarios of 88 units each went from 1821 groups to
  10); `deserialize()` still reads the groups `ScenarioSolution_k`

### Fixed

- on Windows, the executables that copy their DLLs next to themselves
  are linked one at a time (a job pool of Ninja), since two copies of the
  same DLL into one directory collided (e.g., with the clang++ of MSYS2)

- with the compilers of MinGW (MSYS2) the target asks whoever links it
  for the symbol that forces the module in, as with MSVC and on macOS:
  the linker imports a DLL only for the symbols asked for, so that a
  program that used none had the module left out and its classes
  missing from the factory

- the makefiles of the tests and of the tools build also with g++: they
  take the option that stops at the first error and the one of the
  debugging information, which clang++ and g++ spell differently
  (`-ferror-limit=1` and `-glldb` against `-fmax-errors=1` and `-ggdb`),
  from `SMSppSWERR` and `SMSppSWDBG` of `lib/makefile-OS` of SMS++

- a here-and-now `AbstractPath` selecting an explicit, non-contiguous subset
  of a group of `ColVariable` gives the elements of the subset: the
  non-anticipativity constraints, `get_first_stage_variables()`,
  `get_Benders_form()` and the here-and-now values of
  `TwoStageStochasticBlockSolution` took the k-th element after the first
  one, i.e., the wrong `Variable`, and possibly past the end of the group

- `generate_objective()` throws `std::invalid_argument` when it has to weigh
  by a probability other than 1 an Objective of a scenario, or of a Block
  nested in it, that is not an `FRealObjective` on a `LinearFunction` or a
  `DQuadFunction`: such an Objective was left as it was, i.e., it counted
  with weight 1; the same holds for the weights `MultiStageStochasticBlock`
  gives to its sub-Blocks

- `generate_abstract_constraints()` throws `std::invalid_argument` when an
  element of a here-and-now `AbstractPath` is no `ColVariable` of a
  scenario, e.g., an index past the end of its group, rather than building a
  non-anticipativity constraint on a null `Variable`, which crashed

## [0.3.0] - 2026-10-09

### Added

- `get_leaf_probability( leaf )`, the weight `generate_objective()` gives to
  the Objective of the leaf, i.e., the probability of its scenario (1 without
  a ScenarioGenerator), for whoever takes the leaves away before the
  Objective is generated and weighs them itself; the probabilities are kept
  when the scenarios are applied in `deserialize()`

- `get_Benders_form()` and `give_back_Benders_form()`: the same problem in the
  form a Benders decomposition asks for, i.e., a root holding a single copy of
  the static here-and-now Variable, integer where they are, with their box and
  the cost of the design, and one sub-Block per leaf holding the leaf and the
  coupling x^l - x <= 0; the leaves are moved into it, not copied, and are
  given back, with the cost of the design written back into them, when the
  form is deleted

### Changed

- whoever links the module keeps it: the classes of a module register
  themselves in the factory from a static initialiser, and a linker that
  drops what looks unused takes the registration away with it, so the target
  now tells whoever links it to keep the symbol that forces the module in,
  and on ELF, where naming the symbol is not enough, the library as a whole

### Fixed

- a Modification of a scenario reaches the Solver attached to the
  TwoStageStochasticBlock as it is, as for any other Block, instead of as an
  NBModification of the whole Block: a `LagrangianDualSolver` could not tell
  from it which component had changed, and under an `InvestmentFunction`
  it kept answering with the value of the design it had first seen

- on macOS a program linking the module lost the classes the module
  registers in the factories when the linker dropped the library, as it
  does under `-dead_strip_dylibs`, which conda sets: the target now asks the
  linker for the symbol that forces the module in (`-u`), which ld64,
  unlike the ELF linker, counts as a use of the library

- the test of this module enters the build and the pipeline runs it: its
  directory was never added, `BUILD_TESTING` being consumed by a comment, so
  the check of the direct construction and of the registration in the factory
  was built by nobody, and it now carries the label of the module, which is
  what `ctest -L <module>` selects

- the sub-Block generate their constraints out of their own Configuration,
  and not out of that of the `TwoStageStochasticBlock` (anchor or
  sequential), which a sub-Block read as its own: a
  `CapacitatedFacilityLocationBlock` whose `TwoStageStochasticBlock` had
  the anchor constraints lost its demand constraints

- the header includes the `Solution` it derives from, which it was getting by
  chance from another header and would have stopped getting the day that one
  stopped including it

## [0.2.0] - 2026-09-12

### Changed

- the first-stage AbstractPath are optional: without them the Block has no
  here-and-now Variable of its own

- the leaves of the scenario structure have a count and an accessor of their
  own, since a nested structure has more of them than it has scenarios

- the version of the module is the git tag of its repository, or the
  VERSION.txt of a release tarball, and the shared library carries it: its
  SONAME is major.minor while the major is 0, and it is installed with an
  RPATH relative to itself, so that an installed tree keeps working wherever
  it is moved

### Fixed

- the scenario copies keep this Block as their father: the StochasticBlock
  serving as the applicator was left in the chain, and silently dropped every
  Modification coming from a scenario

- `serialize()` writes a TwoStageStochasticBlock that `deserialize()` reads
  back

## [0.1.0] - 2025-12-12

### Added

- First test release.

[Unreleased]: https://gitlab.com/smspp/twostagestochasticblock/-/compare/0.5.0...develop
[0.5.0]: https://gitlab.com/smspp/twostagestochasticblock/-/compare/0.4.0...0.5.0
[0.4.0]: https://gitlab.com/smspp/twostagestochasticblock/-/compare/0.3.0...0.4.0
[0.3.0]: https://gitlab.com/smspp/twostagestochasticblock/-/compare/0.2.0...0.3.0
[0.2.0]: https://gitlab.com/smspp/twostagestochasticblock/-/compare/0.1.0...0.2.0
[0.1.0]: https://gitlab.com/smspp/twostagestochasticblock/-/tags/0.1.0
