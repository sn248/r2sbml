# Remove a component

Remove a parameter, species, compartment or rule from a loaded model, in
place. To remove a reaction, use
[`removeReaction()`](https://sn248.github.io/r2sbml/reference/removeReaction.md).

## Usage

``` r
removeParameter(input_model, id)

removeSpecies(input_model, id)

removeCompartment(input_model, id)

removeRule(input_model, variable)
```

## Arguments

- input_model:

  a model pointer from
  [`getModel()`](https://sn248.github.io/r2sbml/reference/getModel.md)

- id:

  the id of the parameter, species or compartment to remove

- variable:

  the variable whose rule to remove

## Value

the model pointer, invisibly, so calls can be chained

## Details

Removal of a parameter, species or compartment is refused, and the model
left unchanged, while something that stays behind still uses it: math
that reads the id, a conversion factor pointing at a parameter, a
reaction whose species references a removed species, or a species or
reaction in a removed compartment. The error lists what uses it.
`removeRule()` takes the `variable` an assignment or rate rule sets and
removes that rule; the variable then keeps its declared value.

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
addParameter(model, "tmp", 1)
removeParameter(model, "tmp")
```
