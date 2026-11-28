# Add a reaction

Add a reaction to a loaded model, in place, with its reactants,
products, modifiers and (optionally) a rate law.

## Usage

``` r
addReaction(
  input_model,
  id,
  reactants = NULL,
  products = NULL,
  modifiers = NULL,
  rateLaw = NULL,
  reversible = FALSE
)
```

## Arguments

- input_model:

  a model pointer from
  [`getModel()`](https://sn248.github.io/r2sbml/reference/getModel.md)

- id:

  the id of the new reaction

- reactants:

  a named numeric vector of reactant stoichiometries, or `NULL`

- products:

  a named numeric vector of product stoichiometries, or `NULL`

- modifiers:

  a character vector of modifier species ids, or `NULL`

- rateLaw:

  the rate law, a single string; `NULL` adds no kinetic law

- reversible:

  whether the reaction is reversible (default `FALSE`)

## Value

the model pointer, invisibly, so calls can be chained

## Details

`reactants` and `products` are named numeric vectors mapping a species
id to its stoichiometry, e.g. `c(E = 1, S = 1)`; `modifiers` is a
character vector of species ids. Every species named must already be in
the model (add it first with
[`addSpecies()`](https://sn248.github.io/r2sbml/reference/addComponent.md)).
`rateLaw` is an infix formula in the same Level 3 syntax
[`setRateLaw()`](https://sn248.github.io/r2sbml/reference/setRateLaw.md)
takes, over the model's compartments, species, parameters and reactions;
local parameters are not added here, so name global parameters (add them
with
[`addParameter()`](https://sn248.github.io/r2sbml/reference/addComponent.md)).
Anything unresolved, or an unknown species, is an error and the model is
left unchanged.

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
addParameter(model, "kdeg", 0.1)
addReaction(model, "deg", reactants = c(P = 1), rateLaw = "comp * kdeg * P")
getReactionTable(model)
#>   Number   ID Name Reversible Compartment                          RateLaw
#> 1      1  veq            TRUE             comp * (kon * E * S - koff * ES)
#> 2      2 vcat           FALSE                             comp * kcat * ES
#> 3      3  deg           FALSE                              comp * kdeg * P
getReactionStoichiometry(model)
#>   Reaction Species     Role Stoichiometry
#> 1      veq       E reactant             1
#> 2      veq       S reactant             1
#> 3      veq      ES  product             1
#> 4     vcat      ES reactant             1
#> 5     vcat       E  product             1
#> 6     vcat       P  product             1
#> 7      deg       P reactant             1
```
