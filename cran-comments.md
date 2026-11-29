## Submission

This is a feature update (0.3.0) to the version on CRAN (0.1.1). It follows
0.1.1 by a few weeks because it collects a substantial body of new
functionality; there are no open check problems on 0.1.1.

The main additions, all documented in NEWS.md, are:

* Editing a loaded model and writing it back to SBML: `setParameterValue()`,
  `setCompartmentSize()`, `setSpeciesIC()`, `setRateLaw()`, `removeReaction()`,
  `copyModel()` and `writeSBML()`, plus adding and removing components
  (`addParameter()`, `addCompartment()`, `addSpecies()`, `addReaction()`,
  `addAssignmentRule()`, `addRateRule()`, and the matching `remove*()`).
* New query functions `getReactionStoichiometry()` and
  `getReactionParameters()`, and a `Compartment` column on `getReactionTable()`.
* Two new `convertReactions()` formats: `"R-reactions"`, which writes the
  reactions as data (equation, rate law and a stoichiometry matrix) rather than
  inlining them into the ODEs, and `"cvode"`, which writes the model for the
  'sundialr' package (`cvode()` for ODEs, `ida()` for DAEs).
* A memory leak in `getModel()` is fixed, `getModel()` now refuses a file with
  no model, and the package builds for WebAssembly (webR).

## Test environments

* Local Ubuntu 26.04, R 4.6.1, GCC 15.2 (`R CMD check --as-cran`)
* GitHub Actions (`R CMD check --as-cran`):
  * Ubuntu 24.04: R-devel, R-release, R-oldrel-1
  * macOS (latest and macOS 15), R-release
  * Windows Server, R-release
* win-builder, R-devel
* R-hub clang-asan: clang with libc++, AddressSanitizer and
  UndefinedBehaviorSanitizer (`R CMD check --as-cran`, including tests and
  vignettes)

## R CMD check results

0 errors | 0 warnings | 2 NOTEs, on the local Ubuntu run:

* "non-portable flag(s): -mno-omit-leaf-frame-pointer": this comes from the
  CXXFLAGS in Ubuntu's R configuration, not from the package.
* "Skipping checking HTML validation: no command 'tidy' found": HTML Tidy is
  not installed on that machine.

The win-builder R-devel check and the GitHub Actions runs (Ubuntu R-devel,
R-release and R-oldrel, macOS and Windows R-release) all returned 0 errors and
0 warnings.

## Bundled library

The package bundles the source of 'libSBML' 5.21.0 (LGPL 2.1) as
`src/libsbml-mod-5.21.0.tar.gz`, an official release with the language
bindings, documentation, tests and unused SBML Level 3 packages removed; the
files kept are unchanged upstream sources. `configure` builds it as a static
library with cmake, so installing needs no network access. Before building, it
patches the 'libSBML' sources to remove writes to stdout/stderr and `sprintf`,
as Writing R Extensions requires, and to include `<new>` where `nothrow` is
used. The bundled archive is linked by its full path, so no system copy of
'libSBML' can be picked up, and it is built without zlib and bzip2 support,
which r2sbml does not use. Its authors and copyright holders are listed in
`Authors@R` and in `inst/COPYRIGHTS`.

The sanitizer suppression noted in earlier submissions is still in place:
`configure` compiles the sources under `sbml/validator/` with
`-fno-sanitize=vptr`, because 'libSBML' deliberately applies its
`SpeciesReference` constraints to `ModifierSpeciesReference` objects by casting
between these sibling classes. Fixing it would mean rewriting those constraints
upstream. No other sanitizer check is disabled, and the AddressSanitizer and
UndefinedBehaviorSanitizer runs reported no errors from the test suite.

A valgrind run reports "definitely lost" memory from the test suite. Every leak
is internal to the bundled 'libSBML': the allocations are in its reaction
converter (`SBMLReactionConverter`, `ASTNode::deepCopy`,
`replaceMathWithAssignedVariables`, the L3v2 extended-math AST plugin), reached
when `convertReactions()` calls 'libSBML' to replace reactions with rate rules.
No leak originates in r2sbml's own code, and this is not a regression --
`convertReactions()` has used that converter since the first CRAN version. The
leak is in the upstream library's converter; fixing it would mean patching
'libSBML' itself.

'libSBML' is built from source rather than linked from the system because it is
not packaged for most platforms, and where it is the version varies. Building it
takes a few minutes, which accounts for most of the install time.
