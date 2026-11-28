## Submission

This is a feature release (0.2.0). It adds the ability to edit a loaded model
and write it back to SBML: `setParameterValue()`, `setCompartmentSize()`,
`setSpeciesIC()` and `setRateLaw()` change a model in place, `removeReaction()`
deletes a reaction, `copyModel()` makes an independent copy, and `writeSBML()`
validates the model and writes it to a file. It also fixes a memory leak in
`getModel()`, makes `getModel()` refuse a file that contains no model, and lets
the package build for WebAssembly so it runs in webR. The full list of changes
is in NEWS.md.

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

The sanitizer suppression noted in the 0.1.1 submission is still in place:
`configure` compiles the sources under `sbml/validator/` with
`-fno-sanitize=vptr`, because 'libSBML' deliberately applies its
`SpeciesReference` constraints to `ModifierSpeciesReference` objects by casting
between these sibling classes. Fixing it would mean rewriting those constraints
upstream. No other sanitizer check is disabled, and the AddressSanitizer run
reported no errors from the test suite.

'libSBML' is built from source rather than linked from the system because it is
not packaged for most platforms, and where it is the version varies. Building it
takes a few minutes, which accounts for most of the install time.
