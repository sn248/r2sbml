// DISCLAIMER: This software is provided "as is", without warranty of any
// kind, express or implied, including but not limited to the warranties of
// merchantability, fitness for a particular purpose and non-infringement. In
// no event shall the authors or copyright holders be liable for any claim,
// damages or other liability, whether in an action of contract, tort or
// otherwise, arising from, out of or in connection with this software or its
// use.

/* Function to get the Reaction Information i.e., Reaction Number,
 * Reaction Name, Reaction ID, Reaction Reversible status, Reaction Rate Law
 * Reaction Rate law is a string, but can be used to make the model equations
 */

#include <Rcpp.h>
#include <iostream>
#include <vector>
#include <string>
#include <sbml/SBMLTypes.h>

#include "formulaToInfix.h"

using namespace std;
using namespace Rcpp;

LIBSBML_CPP_NAMESPACE_USE


//'Table of the reactions in a model
//'
//'Lists each reaction with its rate law written as infix math.
//'@param input_model input should be an SBML Model
//'@return a data frame with one row per reaction and columns `Number`, `ID`,
//'  `Name`, `Reversible`, `Compartment` (the reaction's compartment, `""`
//'  when unset) and `RateLaw`
//'@seealso [getReactionStoichiometry()] for the reactants and products of each
//'  reaction, and [getReactionParameters()] for its local parameters.
//'@examples
//'sbml_file <- system.file("examples", "sbmlsimple.xml", package = "r2sbml")
//'model <- getModel(sbml_file)
//'getReactionTable(model)
// [[Rcpp::export]]
Rcpp::DataFrame getReactionTable (SEXP input_model) {

  Model* model = Rcpp::XPtr<Model>(input_model);

  if (model == 0)
  {
    Rcpp::stop("No model present.");
  }

  int numReactions = model->getNumReactions();
  if (numReactions == 0){
    Rcpp::stop("No reactions present in the model.");
  }

  const KineticLaw* kl;
  Rcpp::NumericVector reactionNum;
  Rcpp::StringVector reactionID;
  Rcpp::StringVector reactionName;
  Rcpp::LogicalVector isReversible;
  Rcpp::StringVector reactionCompartment;
  Rcpp::StringVector rateLaw;

  for(int i = 0; i<numReactions; i++){

    Reaction* reaction = model->getReaction(i);

    reactionNum.push_back(i+1);
    reactionID.push_back(reaction->getIdAttribute());
    reactionName.push_back(reaction->getName());
    isReversible.push_back(reaction->getReversible());
    reactionCompartment.push_back(reaction->getCompartment());

    // Keep RateLaw in step with the other columns: a reaction with no kinetic
    // law (or none with math) still needs a cell, or the columns differ in
    // length and the data frame is malformed.
    std::string law;
    if (reaction->isSetKineticLaw())
    {
      kl = reaction->getKineticLaw();
      if ( kl->isSetMath() )
      {
        law = r2sbml::formulaToInfix( kl->getMath() );
      }
    }
    rateLaw.push_back(law);

  }

  Rcpp::DataFrame reactionTable = Rcpp::DataFrame::create(_("Number") = reactionNum,
                                                          _("ID") = reactionID,
                                                          _("Name") = reactionName,
                                                          _("Reversible") = isReversible,
                                                          _("Compartment") = reactionCompartment,
                                                          _("RateLaw") = rateLaw,
                                                          _["stringsAsFactors"] = false);

  return reactionTable;


}

//'Reactants, products and modifiers of each reaction
//'
//'Returns the species references of every reaction as a long (tidy) table, one
//'row per participating species, so a reaction with two reactants and one
//'product contributes three rows. This is the structure that `getReactionTable()`
//'leaves out: it gives the rate law but not which species the reaction consumes
//'or produces.
//'@param input_model input should be an SBML Model
//'@return a data frame with columns `Reaction` (the reaction id), `Species`
//'  (the species id), `Role` (`"reactant"`, `"product"` or `"modifier"`) and
//'  `Stoichiometry` (the stoichiometry of a reactant or product, or `NA` for a
//'  modifier or when the reaction leaves it unset, e.g. because a rule or
//'  initial assignment sets it)
//'@seealso [getReactionTable()] and [getReactionParameters()].
//'@examples
//'sbml_file <- system.file("examples", "sbmlsimple.xml", package = "r2sbml")
//'model <- getModel(sbml_file)
//'getReactionStoichiometry(model)
// [[Rcpp::export]]
Rcpp::DataFrame getReactionStoichiometry (SEXP input_model) {

  Model* model = Rcpp::XPtr<Model>(input_model);

  if (model == 0)
  {
    Rcpp::stop("No model present.");
  }

  int numReactions = model->getNumReactions();
  if (numReactions == 0){
    Rcpp::stop("No reactions present in the model.");
  }

  Rcpp::StringVector  reactionID;
  Rcpp::StringVector  speciesID;
  Rcpp::StringVector  role;
  Rcpp::NumericVector stoichiometry;

  for (int i = 0; i < numReactions; i++){

    Reaction* reaction = model->getReaction(i);
    const std::string rid = reaction->getIdAttribute();

    for (unsigned int j = 0; j < reaction->getNumReactants(); j++){
      const SpeciesReference* sr = reaction->getReactant(j);
      reactionID.push_back(rid);
      speciesID.push_back(sr->getSpecies());
      role.push_back("reactant");
      // An unset stoichiometry reads back as NaN; report it as a proper R NA
      // rather than letting it reach R as the literal nan.
      stoichiometry.push_back(sr->isSetStoichiometry() ? sr->getStoichiometry()
                                                        : NA_REAL);
    }

    for (unsigned int j = 0; j < reaction->getNumProducts(); j++){
      const SpeciesReference* sr = reaction->getProduct(j);
      reactionID.push_back(rid);
      speciesID.push_back(sr->getSpecies());
      role.push_back("product");
      stoichiometry.push_back(sr->isSetStoichiometry() ? sr->getStoichiometry()
                                                       : NA_REAL);
    }

    for (unsigned int j = 0; j < reaction->getNumModifiers(); j++){
      const ModifierSpeciesReference* mr = reaction->getModifier(j);
      reactionID.push_back(rid);
      speciesID.push_back(mr->getSpecies());
      role.push_back("modifier");
      stoichiometry.push_back(NA_REAL);   // modifiers have no stoichiometry
    }

  }

  Rcpp::DataFrame stoichTable = Rcpp::DataFrame::create(_("Reaction") = reactionID,
                                                        _("Species") = speciesID,
                                                        _("Role") = role,
                                                        _("Stoichiometry") = stoichiometry,
                                                        _["stringsAsFactors"] = false);

  return stoichTable;

}

//'Local parameters of each reaction
//'
//'Returns every reaction's local (kinetic-law) parameters as a long table. The
//'parameter name carries the reaction id as a prefix, `<reaction>_<parameter>`,
//'which is the global name `convertReactions()` gives it when it promotes local
//'parameters, so the names here match the `parameters` in generated simulation
//'code (e.g. a local `kon` in reaction `veq` is reported as `veq_kon`).
//'@param input_model input should be an SBML Model
//'@return a data frame with columns `Reaction` (the reaction id), `Parameter`
//'  (the prefixed name `<reaction>_<parameter>`), `Local` (the parameter id as
//'  written inside the kinetic law) and `Value` (`NA` when the parameter leaves
//'  its value unset). A model whose reactions have no local parameters yields a
//'  zero-row data frame.
//'@seealso [getReactionTable()] and [getReactionStoichiometry()].
//'@examples
//'sbml_file <- system.file("examples", "sbmlsimple.xml", package = "r2sbml")
//'model <- getModel(sbml_file)
//'getReactionParameters(model)
// [[Rcpp::export]]
Rcpp::DataFrame getReactionParameters (SEXP input_model) {

  Model* model = Rcpp::XPtr<Model>(input_model);

  if (model == 0)
  {
    Rcpp::stop("No model present.");
  }

  int numReactions = model->getNumReactions();
  if (numReactions == 0){
    Rcpp::stop("No reactions present in the model.");
  }

  Rcpp::StringVector  reactionID;
  Rcpp::StringVector  parameterName;
  Rcpp::StringVector  localID;
  Rcpp::NumericVector value;

  for (int i = 0; i < numReactions; i++){

    Reaction* reaction = model->getReaction(i);
    if (!reaction->isSetKineticLaw()) continue;

    const std::string  rid = reaction->getIdAttribute();
    const KineticLaw*  kl  = reaction->getKineticLaw();

    for (unsigned int j = 0; j < kl->getNumLocalParameters(); j++){
      const LocalParameter* lp = kl->getLocalParameter(j);
      const std::string lid = lp->getIdAttribute();
      reactionID.push_back(rid);
      parameterName.push_back(rid + "_" + lid);
      localID.push_back(lid);
      value.push_back(lp->isSetValue() ? lp->getValue() : NA_REAL);
    }

  }

  Rcpp::DataFrame paramTable = Rcpp::DataFrame::create(_("Reaction") = reactionID,
                                                       _("Parameter") = parameterName,
                                                       _("Local") = localID,
                                                       _("Value") = value,
                                                       _["stringsAsFactors"] = false);

  return paramTable;

}
