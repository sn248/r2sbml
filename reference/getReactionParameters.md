# Local parameters of each reaction

Returns every reaction's local (kinetic-law) parameters as a long table.
The parameter name carries the reaction id as a prefix,
`<reaction>_<parameter>`, which is the global name
[`convertReactions()`](https://sn248.github.io/r2sbml/reference/convertReactions.md)
gives it when it promotes local parameters, so the names here match the
`parameters` in generated simulation code (e.g. a local `kon` in
reaction `veq` is reported as `veq_kon`).

## Usage

``` r
getReactionParameters(input_model)
```

## Arguments

- input_model:

  input should be an SBML Model

## Value

a data frame with columns `Reaction` (the reaction id), `Parameter` (the
prefixed name `<reaction>_<parameter>`), `Local` (the parameter id as
written inside the kinetic law) and `Value` (`NA` when the parameter
leaves its value unset). A model whose reactions have no local
parameters yields a zero-row data frame.

## See also

[`getReactionTable()`](https://sn248.github.io/r2sbml/reference/getReactionTable.md)
and
[`getReactionStoichiometry()`](https://sn248.github.io/r2sbml/reference/getReactionStoichiometry.md).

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
getReactionParameters(model)
#>   Reaction Parameter Local Value
#> 1      veq   veq_kon   kon 1e+06
#> 2      veq  veq_koff  koff 2e-01
#> 3     vcat vcat_kcat  kcat 1e-01
```
