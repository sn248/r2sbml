# Reactants, products and modifiers of each reaction

Returns the species references of every reaction as a long (tidy) table,
one row per participating species, so a reaction with two reactants and
one product contributes three rows. This is the structure that
[`getReactionTable()`](https://sn248.github.io/r2sbml/reference/getReactionTable.md)
leaves out: it gives the rate law but not which species the reaction
consumes or produces.

## Usage

``` r
getReactionStoichiometry(input_model)
```

## Arguments

- input_model:

  input should be an SBML Model

## Value

a data frame with columns `Reaction` (the reaction id), `Species` (the
species id), `Role` (`"reactant"`, `"product"` or `"modifier"`) and
`Stoichiometry` (the stoichiometry of a reactant or product, or `NA` for
a modifier or when the reaction leaves it unset, e.g. because a rule or
initial assignment sets it)

## See also

[`getReactionTable()`](https://sn248.github.io/r2sbml/reference/getReactionTable.md)
and
[`getReactionParameters()`](https://sn248.github.io/r2sbml/reference/getReactionParameters.md).

## Examples

``` r
sbml_file <- system.file("examples", "sbmlsimple.xml", package = "r2sbml")
model <- getModel(sbml_file)
#> 
#>   filename: /home/runner/work/_temp/Library/r2sbml/examples/sbmlsimple.xml
#>   error(s): 0
#> 
#> 
#> File: /home/runner/work/_temp/Library/r2sbml/examples/sbmlsimple.xml (Level 3, version 2)
getReactionStoichiometry(model)
#>   Reaction Species     Role Stoichiometry
#> 1      veq       E reactant             1
#> 2      veq       S reactant             1
#> 3      veq      ES  product             1
#> 4     vcat      ES reactant             1
#> 5     vcat       E  product             1
#> 6     vcat       P  product             1
```
