# Add a component to a model

Add a parameter, compartment or species to a loaded model, in place. The
new component needs an id that is a valid SBML id and not already used
in the model.

## Usage

``` r
addParameter(input_model, id, value = NULL, constant = TRUE)

addCompartment(
  input_model,
  id,
  size = NULL,
  spatialDimensions = 3,
  constant = TRUE
)

addSpecies(
  input_model,
  id,
  compartment,
  initial = NULL,
  as = "amount",
  hasOnlySubstanceUnits = FALSE,
  boundaryCondition = FALSE,
  constant = FALSE
)
```

## Arguments

- input_model:

  a model pointer from
  [`getModel()`](https://sn248.github.io/r2sbml/reference/getModel.md)

- id:

  the id of the new component

- value:

  a parameter's value; `NULL` (the default) or `NA` leaves it unset

- constant:

  whether the component is constant (species default `FALSE`, parameter
  and compartment default `TRUE`)

- size:

  a compartment's size; `NULL` or `NA` leaves it unset

- spatialDimensions:

  a compartment's spatial dimensions (default 3)

- compartment:

  the id of the compartment a new species lives in

- initial:

  a species' initial value; `NULL` or `NA` leaves it unset

- as:

  whether a species' `initial` is an `"amount"` or a `"concentration"`

- hasOnlySubstanceUnits:

  whether the species is measured as an amount

- boundaryCondition:

  whether the species is a boundary species

## Value

the model pointer, invisibly, so calls can be chained

## Details

As with the setters the model changes in place; use
[`copyModel()`](https://sn248.github.io/r2sbml/reference/copyModel.md)
first to keep the original, and see
[editModel](https://sn248.github.io/r2sbml/reference/editModel.md). A
new species names the compartment it lives in, which must already exist.
[`writeSBML()`](https://sn248.github.io/r2sbml/reference/writeSBML.md)
runs the full consistency checks, so a model an edit leaves inconsistent
is reported there.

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
addCompartment(model, "cell", 1)
addSpecies(model, "P2", "comp", 0, as = "concentration")
getParameterTable(model)
#>   Number   ID Name Value Units
#> 1      1 kdeg        0.1      
```
