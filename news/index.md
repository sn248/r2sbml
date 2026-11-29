# Changelog

## r2sbml 0.3.0

CRAN release: 2026-11-29

- [`convertReactions()`](https://sn248.github.io/r2sbml/reference/convertReactions.md)
  gains a `"cvode"` format (alias `"sundialr"`) for the ‘sundialr’
  package. It writes the same model as `"R"` but for sundialr’s calling
  convention: an ODE model is solved with `cvode()` and an
  algebraic-rule (DAE) model with `ida()`. The right-hand side is
  identical to the `"R"` output.

- [`convertReactions()`](https://sn248.github.io/r2sbml/reference/convertReactions.md)
  gains a `"R-reactions"` format (alias `"deSolve-reactions"`). It
  writes the same deSolve model as `"R"` but keeps the reactions as data
  – `r2sbml_reactions` lists each reaction’s equation and rate law as an
  unevaluated expression, `r2sbml_S` is the stoichiometry matrix, and
  `massBalances()` assembles the right-hand side from them, so a reader
  can rebuild it after editing a rate or a parameter. It integrates to
  the same trajectory as `"R"`. Algebraic-rule (DAE) models, rule-set
  stoichiometries and a reaction id used as a rate in other math are not
  supported in this format.

- Models can now gain components, not only have existing ones edited.
  [`addParameter()`](https://sn248.github.io/r2sbml/reference/addComponent.md),
  [`addCompartment()`](https://sn248.github.io/r2sbml/reference/addComponent.md)
  and
  [`addSpecies()`](https://sn248.github.io/r2sbml/reference/addComponent.md)
  add those components,
  [`addReaction()`](https://sn248.github.io/r2sbml/reference/addReaction.md)
  adds a reaction from named reactant/product stoichiometries, a
  modifier list and a rate law, and
  [`addAssignmentRule()`](https://sn248.github.io/r2sbml/reference/addRule.md)
  and
  [`addRateRule()`](https://sn248.github.io/r2sbml/reference/addRule.md)
  add rules.
  [`removeParameter()`](https://sn248.github.io/r2sbml/reference/removeComponent.md),
  [`removeSpecies()`](https://sn248.github.io/r2sbml/reference/removeComponent.md),
  [`removeCompartment()`](https://sn248.github.io/r2sbml/reference/removeComponent.md)
  and
  [`removeRule()`](https://sn248.github.io/r2sbml/reference/removeComponent.md)
  remove components other than reactions, each refusing while remaining
  math or structure still references the component. Every adder
  validates before it mutates, so a rejected edit leaves the model
  unchanged.

- New functions expose a reaction’s structure, not only its rate law.
  [`getReactionStoichiometry()`](https://sn248.github.io/r2sbml/reference/getReactionStoichiometry.md)
  returns the reactants, products and modifiers of every reaction with
  their stoichiometries, and
  [`getReactionParameters()`](https://sn248.github.io/r2sbml/reference/getReactionParameters.md)
  returns each reaction’s local parameters under the prefixed names
  (`<reaction>_<parameter>`) that
  [`convertReactions()`](https://sn248.github.io/r2sbml/reference/convertReactions.md)
  gives them, so they match the parameters in generated code.
  [`getReactionTable()`](https://sn248.github.io/r2sbml/reference/getReactionTable.md)
  gains a `Compartment` column.

- Models can now be edited and written back to SBML:
  [`setParameterValue()`](https://sn248.github.io/r2sbml/reference/editModel.md),
  [`setCompartmentSize()`](https://sn248.github.io/r2sbml/reference/editModel.md),
  [`setSpeciesIC()`](https://sn248.github.io/r2sbml/reference/editModel.md)
  and
  [`setRateLaw()`](https://sn248.github.io/r2sbml/reference/setRateLaw.md)
  change a loaded model in place,
  [`copyModel()`](https://sn248.github.io/r2sbml/reference/copyModel.md)
  makes an independent copy, and
  [`writeSBML()`](https://sn248.github.io/r2sbml/reference/writeSBML.md)
  validates the model and writes it to a file. A value setter warns when
  an initial assignment or assignment rule overrides the value it sets.
  [`setRateLaw()`](https://sn248.github.io/r2sbml/reference/setRateLaw.md)
  parses an infix formula, refuses one naming an id the reaction cannot
  see, and keeps the reaction’s local parameters.
  [`removeReaction()`](https://sn248.github.io/r2sbml/reference/removeReaction.md)
  deletes a reaction, refusing while remaining math reads its rate or
  one of its stoichiometries.

- Fixed a memory leak in
  [`getModel()`](https://sn248.github.io/r2sbml/reference/getModel.md).
  When R collected a model, the pointer freed the model but leaked the
  SBML document that owns it. It now frees the document, and the model
  with it.

- [`getModel()`](https://sn248.github.io/r2sbml/reference/getModel.md)
  now refuses a file that contains no model, with an error naming the
  file. It used to return a pointer that the query functions then
  rejected with the unhelpful error “external pointer is not valid”.

- The package now builds for WebAssembly, so it runs in webR (R in the
  browser). Building with webR’s `rwasm` used to fail configuring the
  bundled ‘libSBML’, because cmake searched the build machine for
  libxml2 and zlib. When the compiler is `emcc`, the build now passes
  cmake emscripten’s toolchain file and the WebAssembly libxml2 and
  zlib.

- Installation no longer fails when
  [`parallel::detectCores()`](https://rdrr.io/r/parallel/detectCores.html)
  cannot count the physical cores and returns `NA`, as it did under
  `rwasm`. ‘libSBML’ then builds on two cores.

## r2sbml 0.1.1

CRAN release: 2026-11-10

- Fixed installation with clang 23 and libc++, which failed compiling
  the bundled ‘libSBML’ sources because they did not include `<new>`.
- The package now links its bundled ‘libSBML’ by path. It used to be
  linked with `-lsbml-static`, which picked up a system ‘libSBML’
  installed by Linux distributions whenever R’s own library flags put
  the system directory first. This made the package fail to load on
  CRAN’s clang sanitizer check (undefined symbol `unzGoToFirstFile`).
- The bundled ‘libSBML’ is now built without zlib and bzip2 support,
  which r2sbml does not use, so libbz2 is no longer a system
  requirement.
- Installation now stops with an error if building ‘libSBML’ fails. It
  used to continue and fail later, with an unrelated error when loading
  the package.
- Fixed undefined behaviour reported by CRAN’s sanitizer checks: an
  out-of-range cast when generating ‘mrgsolve’ and ‘ubiquity’ code for
  very large literals, and invalid casts in the bundled ‘libSBML’
  sources.
- [`convertReactions()`](https://sn248.github.io/r2sbml/reference/convertReactions.md)
  no longer relies on ‘libSBML’ to create the parameter for a
  stoichiometry set by a rule. On CRAN’s macOS machines, that parameter
  was missing and the conversion failed.

## r2sbml 0.1.0

CRAN release: 2026-11-03

- Initial CRAN submission.
- [`getModel()`](https://sn248.github.io/r2sbml/reference/getModel.md)
  and the query functions list a model’s species, parameters,
  compartments, reactions, rules, events and function definitions.
- [`convertReactions()`](https://sn248.github.io/r2sbml/reference/convertReactions.md)
  writes a model as simulation code for ‘deSolve’, ‘mrgsolve’, ‘rxode2’,
  ‘MATLAB’, ‘Julia’ or ‘ubiquity’. Generated deSolve code is checked
  against the SBML Test Suite, where 1007 of the 1011 cases in scope
  pass.
