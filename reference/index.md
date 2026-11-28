# Package index

## Reading a model

Everything except
[`convertReactions()`](https://sn248.github.io/r2sbml/reference/convertReactions.md)
works in two phases: read the file once, then query the pointer that
comes back.

- [`getModel()`](https://sn248.github.io/r2sbml/reference/getModel.md) :
  Read an SBML model

## Querying components

These return R objects. Note that a query for a component the model does
not have raises an error rather than returning an empty result.

- [`getSpeciesTable()`](https://sn248.github.io/r2sbml/reference/getSpeciesTable.md)
  : Table of the species in a model
- [`getParameterTable()`](https://sn248.github.io/r2sbml/reference/getParameterTable.md)
  : Table of the parameters in a model
- [`getReactionTable()`](https://sn248.github.io/r2sbml/reference/getReactionTable.md)
  : Table of the reactions in a model
- [`getReactionStoichiometry()`](https://sn248.github.io/r2sbml/reference/getReactionStoichiometry.md)
  : Reactants, products and modifiers of each reaction
- [`getReactionParameters()`](https://sn248.github.io/r2sbml/reference/getReactionParameters.md)
  : Local parameters of each reaction
- [`getSpeciesNames()`](https://sn248.github.io/r2sbml/reference/getSpeciesNames.md)
  : Names of the species in a model
- [`getSpeciesIC()`](https://sn248.github.io/r2sbml/reference/getSpeciesIC.md)
  : Initial values of the species in a model
- [`getNumSpecies()`](https://sn248.github.io/r2sbml/reference/getNumSpecies.md)
  : Number of species in a model
- [`getCmtNames()`](https://sn248.github.io/r2sbml/reference/getCmtNames.md)
  : Names of the compartments in a model
- [`getCmtSizes()`](https://sn248.github.io/r2sbml/reference/getCmtSizes.md)
  : Sizes of the compartments in a model

## Printing the mathematics

These write to the console and return `0` invisibly, so capture them
with [`capture.output()`](https://rdrr.io/r/utils/capture.output.html)
rather than assigning them.

- [`getRuleMath()`](https://sn248.github.io/r2sbml/reference/getRuleMath.md)
  : Print the rules of a model
- [`getReactionMath()`](https://sn248.github.io/r2sbml/reference/getReactionMath.md)
  : Print the rate laws of a model
- [`getFunctionDefinition()`](https://sn248.github.io/r2sbml/reference/getFunctionDefinition.md)
  : Print the function definitions of a model
- [`getEventMath()`](https://sn248.github.io/r2sbml/reference/getEventMath.md)
  : Print the events of a model

## Printing the document

The exception to the two-phase rule: these take a filename, not a model
pointer.

- [`printSBML()`](https://sn248.github.io/r2sbml/reference/printSBML.md)
  : Summarise an SBML file
- [`echoSBML()`](https://sn248.github.io/r2sbml/reference/echoSBML.md) :
  Check an SBML file for errors

## Editing a model

These change the model in place, so every R variable holding the same
pointer sees the edit;
[`copyModel()`](https://sn248.github.io/r2sbml/reference/copyModel.md)
makes an independent copy first.

- [`setParameterValue()`](https://sn248.github.io/r2sbml/reference/editModel.md)
  [`setCompartmentSize()`](https://sn248.github.io/r2sbml/reference/editModel.md)
  [`setSpeciesIC()`](https://sn248.github.io/r2sbml/reference/editModel.md)
  : Edit a model's values
- [`setRateLaw()`](https://sn248.github.io/r2sbml/reference/setRateLaw.md)
  : Replace a reaction's rate law
- [`addParameter()`](https://sn248.github.io/r2sbml/reference/addComponent.md)
  [`addCompartment()`](https://sn248.github.io/r2sbml/reference/addComponent.md)
  [`addSpecies()`](https://sn248.github.io/r2sbml/reference/addComponent.md)
  : Add a component to a model
- [`addReaction()`](https://sn248.github.io/r2sbml/reference/addReaction.md)
  : Add a reaction
- [`addAssignmentRule()`](https://sn248.github.io/r2sbml/reference/addRule.md)
  [`addRateRule()`](https://sn248.github.io/r2sbml/reference/addRule.md)
  : Add a rule
- [`removeReaction()`](https://sn248.github.io/r2sbml/reference/removeReaction.md)
  : Remove a reaction
- [`removeParameter()`](https://sn248.github.io/r2sbml/reference/removeComponent.md)
  [`removeSpecies()`](https://sn248.github.io/r2sbml/reference/removeComponent.md)
  [`removeCompartment()`](https://sn248.github.io/r2sbml/reference/removeComponent.md)
  [`removeRule()`](https://sn248.github.io/r2sbml/reference/removeComponent.md)
  : Remove a component
- [`copyModel()`](https://sn248.github.io/r2sbml/reference/copyModel.md)
  : Copy a model

## Writing a model

Validates the model and writes it, edits included, back to an SBML file.

- [`writeSBML()`](https://sn248.github.io/r2sbml/reference/writeSBML.md)
  : Write a model to an SBML file

## Exporting mass balances

Writes ready-to-simulate code for one of six ODE targets. Takes an SBML
file or a model pointer; a model, edits included, is converted through a
copy and left untouched.

- [`convertReactions()`](https://sn248.github.io/r2sbml/reference/convertReactions.md)
  : Convert an SBML model to simulation code
