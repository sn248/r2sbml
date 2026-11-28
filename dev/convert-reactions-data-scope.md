<!--
DISCLAIMER: This software is provided "as is", without warranty of any
kind, express or implied, including but not limited to the warranties of
merchantability, fitness for a particular purpose and non-infringement. In
no event shall the authors or copyright holders be liable for any claim,
damages or other liability, whether in an action of contract, tort or
otherwise, arising from, out of or in connection with this software or its
use.
-->

# Writing reactions as data in `convertReactions()` (qspfit request #2)

> **Status: implemented** in the development version as
> `convertReactions(format = "R-reactions")` (`writeFileRReactions()` in
> `src/convertReactions.cpp`). The chosen contract uses `r2sbml_`-prefixed names
> (`r2sbml_reactions`, `r2sbml_S`) to avoid clashing with a species called `S`;
> the mass balances are assembled as `cf * flux / V - dilution` with
> `flux = r2sbml_S %*% rates`. DAE, rule-set stoichiometry and reaction-id rates
> are refused with a pointer to `"R"` rather than handled. Correctness is checked
> state-by-state against the `"R"` writer in `test-convert-reactions-data.R`.
> The notes below are the original design scope.


Scope for r2sbml's second qspfit request (`dev/qspfit-suggestions.md` §2:
"Write reactions as data in `convertReactions(format = "R")`"). qspfit wants the
generated R to carry the reactions as *data* — each reaction's equation, rate
law and the stoichiometry matrix — so its web interface can show a reaction
table, let the user edit a rate law or parameter or switch a reaction off, and
rebuild the right-hand side without re-reading the SBML. request #1
(`getReactionStoichiometry()`, `getReactionParameters()`, shipped in 0.2.0)
gives qspfit the reactions from a *loaded model*; this gives them inside
*generated code*, which is what qspfit simulates.

This is deliberately a follow-up to 0.2.0, not part of it: it is a second code
generator, it defines a data contract qspfit builds against, and it needs the
numerical-equivalence tests below before it can ship.

## What qspfit asked for

```r
reactions <- list(
  binding = list(eq = "E + S <-> ES",
                 rate = quote(kon * E * S - koff * ES)),
  ...
)
```

plus a stoichiometry matrix (states × reactions) and `massBalances` written as
`S %*% rates`. "Keep the generated code to the constructs qspfit's model
validator allows (assignments, `function`, `c()`, `list()`, `quote()`,
arithmetic and the math functions from `getMath.cpp`)." And: the current format,
with rate laws copied into the ODEs, must still load in qspfit — so this is a
**new format**, not a change to the existing `"R"`/`"deSolve"` output.

## Why the clean sketch does not generalise

`massBalances <- S %*% rates` is correct only for a model whose species are
amounts, whose compartments are unit-volume and constant, and which has no
conversion factors. None of these hold in general, and six of the ten example
models are concentration-based. The full derivative of a species concentration
is

```
d[S]/dt = cf_S / V_S * ( sum_r stoich_{S,r} * rate_r )   # reaction flux
          - [S] * (dV_S/dt) / V_S                         # dilution, if V_S varies
```

and for a `hasOnlySubstanceUnits` species it is `cf_S * sum_r stoich * rate`
with no division. So the matrix product gives only the inner sum; the per-species
volume, conversion factor and dilution terms sit outside it. A faithful writer
has to emit all of them. Everything `replaceReactions` and its patches do today
(`src/convertReactions.cpp`) is exactly this bookkeeping — see the CLAUDE.md
sections "What `replaceReactions` gets wrong" and "Compartments whose volume is
not constant" — and the new writer must reproduce the result, only in a form
where the reactions survive as data.

## Approach: keep the reactions, assemble the derivative ourselves

The existing writers run **after** `replaceReactions`, by which point the
reactions are gone (that is why the current `## Reactions` section is empty —
`getNumReactions()` is 0). The reactions-as-data writer therefore uses a
**different pipeline for its own format**: it runs the converters that do *not*
destroy reactions and skips the one that does.

Run, in order, on the owned document:

1. `dropEmptyMath`, record `ownRateRuleSpecies` (as `convertReactions()` does now).
2. `promoteLocalParameters` — so a local `kon` in reaction `veq` becomes the
   global `veq_kon`, matching `getReactionParameters()` and the `parameters`
   vector. **Required**, and the reason the rate quotes can name plain globals.
3. `expandInitialAssignments`, `expandFunctionDefinitions` — so rate laws contain
   no function-definition calls and initial values are concrete.
4. `solveLinearAlgebraicRules`, then `sortRules`, `renameReservedIds`,
   `deriveVolumeRates` — same as now.
5. **Skip `replaceReactions`.** Capture the reactions instead (below).

Do **not** reuse `exposeRuleStoichiometry` / `restoreRuleStoichiometry`,
`reactionConversionFactors` / `applyConversionFactors`,
`referencedReactionRates` / `restoreReactionRates`,
`mergeRepeatedReferences`, `exposeReferencedStoichiometry`,
`exposeCompartmentSizes` — those all exist to feed `replaceReactions`. Here the
writer handles their concerns directly while building the matrix and the
per-species terms (see "Traps" below).

### Capture structure

After step 4, build one record per reaction:

```cpp
struct CapturedReaction {
  std::string id;
  bool reversible;
  std::map<std::string,double> reactants;   // species -> stoichiometry (summed on repeat)
  std::map<std::string,double> products;     // species -> stoichiometry
  std::vector<std::string> modifiers;        // species ids (appear in rate, not in S)
  const ASTNode* rate;                        // kinetic-law math (promoted names)
};
```

`reactants`/`products` sum repeated species (the `mergeRepeatedReferences`
concern — libSBML looks references up by id, so a species listed twice must add).
`modifiers` are names only; they never enter S, but they do appear in `rate`, so
they must resolve as locals at evaluation time (they are species, so they do).

## The data contract (generated R file)

A new format value — proposed `"R-reactions"` (alias `"deSolve-reactions"`);
**name is an open decision**. It writes:

```r
## ... header / model summary (as now) ...
library(deSolve)

## Compartments (constants; a varying one becomes a state, as now)
comp = 1e-14

## Initial amounts / parameters: identical to writeFileR() — same InitialAmounts
## and parameters vectors, same rNameTag()/sbmlId() naming.
InitialAmounts <- c( E = ..., S = ..., ES = ..., P = ... )
parameters     <- c( veq_kon = 1e6, veq_koff = 0.2, vcat_kcat = 0.1 )

## Reactions as data
reactions <- list(
  veq  = list(eq = "E + S <-> ES", reversible = TRUE,
              rate = quote(comp * (veq_kon * E * S - veq_koff * ES))),
  vcat = list(eq = "ES -> E + P",  reversible = FALSE,
              rate = quote(comp * vcat_kcat * ES))
)

## Stoichiometry matrix S[state, reaction] = products - reactants (constant entries)
S <- matrix(c( ... ), nrow = <n states>, byrow = TRUE,
            dimnames = list(c("E","S","ES","P"), c("veq","vcat")))

## Per-species scaling: conversion factor / volume (1 for amount species)
scale <- c(E = 1/comp, S = 1/comp, ES = 1/comp, P = 1/comp)

massBalances <- function(time, states, params){
  ## unpack states and params (as writeFileR)
  ...
  ## assignment rules (as writeFileR), then:
  rates <- vapply(reactions, function(r) eval(r$rate), numeric(1))
  flux  <- as.vector(S %*% rates)            # amount rate per state
  names(flux) <- rownames(S)
  dAmt  <- flux                               # + any reaction-id / variable-stoich terms
  ## concentration scaling and dilution:
  dE_dt  = scale[["E"]] * dAmt[["E"]]  - E  * dcomp_dt / comp   # dilution only if comp varies
  ...
  ## rate-rule states (species/params/compartments) and algebraic rows as in writeFileR
  MassBalances <- c( dE_dt, ... )
  return(list(MassBalances, <assignment-rule outputs>))
}
```

Key points of the contract:

- **`rate` is the kinetic law**, i.e. the amount-per-time reaction rate, promoted
  names, serialised through the same `formulaToInfix` + R-dialect path every
  writer uses (so `piecewise`→`ifelse`, relationals and `^` are R-valid).
  Editing it or a parameter and re-evaluating is what qspfit needs.
- **`S` is numeric and constant.** Entries are `product_stoich - reactant_stoich`,
  summed over repeats. A stoichiometry that a rule or initial assignment sets is
  *not* constant — see Traps.
- **`scale` and dilution live outside the matrix**, because they are per-species,
  not per-reaction. qspfit rebuilds `d/dt` as `scale * (S %*% rates) - dilution`,
  which is still a clean, documented formula it can reconstruct after an edit.
- Only `list()`, `c()`, `matrix()`, `quote()`, `eval()`, `vapply()`/`%*%`,
  assignment and arithmetic are used — confirm `matrix`, `%*%`, `vapply`, `eval`
  are in qspfit's validator allow-list before building (an **open decision**; if
  `vapply` is disallowed, unroll `rates <- c(veq = eval(reactions$veq$rate), ...)`).

## Traps the writer must handle (each is a `replaceReactions` patch today)

- **Concentration vs amount** — `hasOnlySubstanceUnits` ⇒ no `/V`; otherwise
  divide by the species' own compartment volume. 0-D / unset / zero-size
  compartment ⇒ divide by 1 (`compartmentValue`). Multi-compartment ⇒ per-species
  volume (`sbmlmutlicompartment.xml`: only `Y2` scales).
- **Conversion factors** — multiply `flux_S` by the species' `conversionFactor`,
  else the model's (`reactionConversionFactors` logic). Fold into `scale`.
- **Non-constant volume dilution** — `- [S]·(dV/dt)/V` for a species with no
  rate rule of its own, including `constant`/boundary species (amount is
  conserved); never for `hasOnlySubstanceUnits` or own-rate-rule species. Reuse
  `dilutingCompartment`, `volumeRate`, `deriveVolumeRates`, `assignmentVolumeRate`.
- **Rate-rule species** — derivative is the rate rule as-is, not `S %*% rates`;
  excluded from the reaction assembly (`ownRateRuleSpecies`).
- **Rate-rule parameters and compartments become states** — `integratedRateStates`;
  appended after the species to keep state indices stable; excluded from
  `parameters` (reuse `constantParameters`).
- **Assignment-rule species and parameters are outputs, not states** —
  `integratedSpecies` / `observedVariables`; computed as locals, returned as
  extra outputs. An assignment-rule *compartment* volume is diluted too.
- **Boundary / unreacted species** keep a state with an all-zero S column; still
  diluted if their volume varies (so a non-zero derivative is possible with no
  reaction — the growing-volume test).
- **A reaction id named in another rate law** (L3: the reaction's rate). Since
  reactions survive here, resolve it from the `rates` vector; evaluate rates in
  dependency order, or substitute `rates[["R"]]` for the name. Capture which
  reactions are referenced (as `referencedReactionRates` does).
- **Stoichiometry set by a rule / initial assignment** ⇒ S entry is not constant.
  Options: (a) emit that reaction's contribution outside the matrix as a
  rule-driven term, keeping S numeric for the rest; or (b) warn and fall back to
  the inlined `writeFileR` output for that model. **Open decision**; (a) is more
  faithful, (b) is cheaper. The suite cases 01464/01465/01552/01553/01657 and
  the §2 "stoichiometry a rule sets" note are the references.
- **Species-reference id read by other math** — once reactions stay, the id does
  not dangle, so `exposeReferencedStoichiometry` is unnecessary here; verify.
- **Empty-math rules / NaN initial assignments** — `dropEmptyMath`,
  `expandNaNInitialAssignments` still run.

## Algebraic rules (DAE)

After `solveLinearAlgebraicRules`, a residual algebraic rule makes the model a
DAE. The reactions-as-data writer keeps the same deSolve DAE shape as
`writeFileR`: `massBalances(time, states, derivs, params)` returning residuals,
integrated rows `derivs[[s]] - (scale*flux - dilution)`, constrained rows the
rule itself, plus `InitialDerivatives`. Reuse `algebraicStates`, `daeIsSquare`,
`deSolveOutputs`. **Open decision**: support the DAE path in v1, or warn + fall
back to `writeFileR` for DAE models (`sbmlalgebraicrules.xml`). Recommend support,
since the residual form composes cleanly with `scale*flux`.

## Scope boundaries

- **One target, R/deSolve only.** qspfit consumes R. mrgsolve, rxode2, MATLAB,
  Julia, ubiquity reactions-as-data are out of scope for #2 (possible later;
  each would need its own matrix spelling, and the C/Julia dialects their own
  serialiser as today).
- **Events** — the existing R writer does not emit events; neither does this.
- **`delay`** — passes through as `delay(...)`, non-runnable, exactly as now
  (`sbmldelay.xml`).
- **Models with no reactions** (`sbmlevent.xml`, `sbmldelay.xml`) — emit an empty
  `reactions` list and a states×0 `S`; all dynamics come from rate/assignment
  rules. The format must still produce a valid, runnable file (degenerate case),
  not error.

## Implementation phases

1. **Decide** the format name, and confirm qspfit's validator allows `matrix`,
   `%*%`, `eval`, `quote`, and `vapply` (else unroll `rates`). These two gate the
   contract.
2. **Capture + state set.** `CapturedReaction` records after the no-replace
   pipeline; a `reactionStates()` that mirrors `integratedSpecies` but for the
   pre-replace model; build numeric `S` (summing repeats); per-species `scale`
   (volume × conversion factor); referenced-reaction-rate dependency order.
3. **`writeFileRReactions(document, outfile)`** — header/compartments/initials/
   parameters identical to `writeFileR`; then `reactions`, `S`, `scale`;
   `massBalances` assembling `scale*(S%*%rates) - dilution`, rate-rule states,
   assignment-rule outputs; DAE branch.
4. **Dispatch** — add the format to `convertReactions()`'s `if/else` and its
   roxygen `@param format` and `@examples`; `compileAttributes()` →
   `document()`; add to `_pkgdown.yml` is not needed (same export), but update
   the `convertReactions` reference text.
5. **Tests** (the acceptance gate) — see below.
6. **Docs** — NEWS entry; a short section in `v01-r2sbml.Rmd` or a note in
   `v03-limitations.Rmd`; mention in `dev/qspfit-suggestions.md`.

## Acceptance tests (the correctness proof)

The writer is correct iff the new format integrates to the **same trajectory**
as the existing `"R"` format. So, for every applicable example and fixture:

- **Numerical equivalence.** Generate both the `"R"` and `"R-reactions"` files,
  `source()` each, `ode()`/`daspk()` both over the same times, and
  `expect_equal` the solutions (within tolerance). Covers
  `sbmlsimple`, `sbmlmutlicompartment` (per-species volume), both
  `sbmlconversionfactor*`, `sbmlassignmentrules`, `sbmlboundaryconditions`,
  `sbmlfunctiondefinition`, `sbmlalgebraicrules` (DAE).
- **Closed-form fixtures.** Reuse `decay_model()` and `growing_volume_model()`
  from `test-convert.R`; the growing-volume one proves dilution with no reaction.
- **The qspfit use case.** After `source()`, mutate a value in `parameters` and a
  rate in `reactions`, re-run, and assert the trajectory changes as expected —
  proving the RHS is genuinely rebuilt from the data, not frozen.
- **Validator constructs.** Assert the generated file uses only the allowed
  constructs (grep for anything outside the allow-list).
- **SBML Test Suite.** Extend `sts_run_case()` to optionally emit the new format
  and compare against `results.csv`, so the floor covers it too.

## Risks

- The assembly duplicates `speciesDerivative` / dilution logic in a second place;
  a shared helper that both `writeFileR` and the new writer call would avoid
  drift (the current `speciesDerivative` takes a formula-writer function pointer
  and could be reused for the per-species term).
- `eval(quote(...))` inside `massBalances` is slower than inlined arithmetic; fine
  for qspfit's interactive use, but note it. An option to also emit an inlined
  `MassBalances` alongside the data (best of both) is possible but doubles the
  surface — defer.
