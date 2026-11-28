# Add a rule

Add an assignment rule (the variable equals the formula at all times) or
a rate rule (the formula is the variable's time derivative) to a loaded
model, in place.

## Usage

``` r
addAssignmentRule(input_model, variable, formula)

addRateRule(input_model, variable, formula)
```

## Arguments

- input_model:

  a model pointer from
  [`getModel()`](https://sn248.github.io/r2sbml/reference/getModel.md)

- variable:

  the id the rule sets

- formula:

  the rule's math, a single string

## Value

the model pointer, invisibly, so calls can be chained

## Details

`variable` must be a non-constant species, compartment, parameter or
species reference the model already has, and not already set by another
rule. The `formula` is an infix formula in the same Level 3 syntax
[`setRateLaw()`](https://sn248.github.io/r2sbml/reference/setRateLaw.md)
takes; an unresolved name is an error and the model is left unchanged.
To start from a fresh parameter, add it with
`addParameter(model, id, constant = FALSE)` first.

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
addParameter(model, "Etot", constant = FALSE)
addAssignmentRule(model, "Etot", "E + ES")
getRuleMath(model)
#> Rule 0, formula: Etot = E + ES
#> [1] 0
```
