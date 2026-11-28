// DISCLAIMER: This software is provided "as is", without warranty of any
// kind, express or implied, including but not limited to the warranties of
// merchantability, fitness for a particular purpose and non-infringement. In
// no event shall the authors or copyright holders be liable for any claim,
// damages or other liability, whether in an action of contract, tort or
// otherwise, arising from, out of or in connection with this software or its
// use.

/* Editing a loaded model in place: parameter values, compartment sizes,
 * species initial values and rate laws; adding parameters, compartments,
 * species, reactions and rules; and removing reactions and other components.
 * Each function returns the model pointer invisibly, so calls chain, and
 * mutates the document the pointer owns -- every R variable holding the same
 * pointer sees the change.
 */

#include <Rcpp.h>
#include <algorithm>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>
#include <sbml/SBMLTypes.h>

using namespace Rcpp;

LIBSBML_CPP_NAMESPACE_USE

static Model* editableModel(SEXP input_model) {
  Model* model = Rcpp::XPtr<Model>(input_model);
  if (model == NULL) Rcpp::stop("No model present.");
  return model;
}

// A single number.  NA -- logical, integer or double -- means "unset the
// attribute", and is reported through `unset`; NaN and the infinities are
// values SBML can hold, so they are set like any other.
static double editValue(SEXP value, bool& unset) {
  unset = false;
  if (Rf_length(value) != 1 || Rf_isFactor(value))
    Rcpp::stop("`value` must be a single number, or NA to unset it.");
  if (Rf_isLogical(value)) {
    if (LOGICAL(value)[0] == NA_LOGICAL) { unset = true; return NA_REAL; }
    Rcpp::stop("`value` must be a single number, or NA to unset it.");
  }
  if (!Rf_isNumeric(value))
    Rcpp::stop("`value` must be a single number, or NA to unset it.");
  const double v = Rcpp::as<double>(value);
  if (R_IsNA(v)) unset = true;
  return v;
}

// What, if anything, overrides the declared value of `id`.  An initial
// assignment or an assignment rule replaces it, so a new value has no effect;
// a rate rule integrates from it, so it does.  Math-less rules and initial
// assignments are ignored, as Level 3 Version 2 specifies and as
// convertReactions() does.
static std::string overriddenBy(const Model* model, const std::string& id) {
  const InitialAssignment* ia = model->getInitialAssignment(id);
  if (ia != NULL && ia->isSetMath()) return "an initial assignment";
  const Rule* rule = model->getRule(id);
  if (rule != NULL && rule->isAssignment() && rule->isSetMath())
    return "an assignment rule";
  return "";
}

static void warnIfOverridden(const Model* model, const std::string& what,
                             const std::string& id) {
  const std::string by = overriddenBy(model, id);
  if (by != "")
    Rcpp::warning("The new value of " + what + " '" + id +
                  "' has no effect: " + by + " sets it.");
}

//'Edit a model's values
//'
//'Set the value of a parameter, the size of a compartment, or the initial
//'value of a species, in place.
//'
//'The model is changed in place, unlike an ordinary R object: every variable
//'that holds the same pointer sees the edit. Use `copyModel()` first to keep
//'the original. The query functions show the edit straight away, and
//'`convertReactions()` and `writeSBML()` use it.
//'
//'A species carries an initial amount or an initial concentration, never
//'both, so `setSpeciesIC()` needs to be told which `value` is: it sets that
//'attribute and unsets the other.
//'
//'An unknown `id` is an error. When an initial assignment or an assignment
//'rule sets the component, the new value is stored but has no effect, and a
//'warning says so; a rate rule starts from the new value, so it does have
//'one.
//'@param input_model a model pointer from `getModel()`
//'@param id the id of the parameter, compartment or species
//'@param value the new value, a single number; `NA` unsets it
//'@param as for `setSpeciesIC()`, whether `value` is an `"amount"` or a
//'  `"concentration"`
//'@return the model pointer, invisibly, so calls can be chained
//'@examples
//'sbml_file <- system.file("examples", "sbmlmutlicompartment.xml", package = "r2sbml")
//'model <- getModel(sbml_file)
//'setParameterValue(model, "k1", 1000)
//'setCompartmentSize(model, "nucleus", 2)
//'setSpeciesIC(model, "X", 0.5, as = "concentration")
//'getParameterTable(model)
//'getSpeciesTable(model)
//'@name editModel
//'@rdname editModel
// [[Rcpp::export(invisible = true)]]
SEXP setParameterValue(SEXP input_model, std::string id, SEXP value) {
  Model* model = editableModel(input_model);
  Parameter* p = model->getParameter(id);
  if (p == NULL) Rcpp::stop("No parameter '" + id + "' in the model.");

  bool unset;
  const double v = editValue(value, unset);
  if (unset) p->unsetValue(); else p->setValue(v);

  warnIfOverridden(model, "parameter", id);
  return input_model;
}

//'@rdname editModel
// [[Rcpp::export(invisible = true)]]
SEXP setCompartmentSize(SEXP input_model, std::string id, SEXP value) {
  Model* model = editableModel(input_model);
  Compartment* c = model->getCompartment(id);
  if (c == NULL) Rcpp::stop("No compartment '" + id + "' in the model.");

  bool unset;
  const double v = editValue(value, unset);
  if (unset) c->unsetSize(); else c->setSize(v);

  warnIfOverridden(model, "compartment", id);
  return input_model;
}

//'@rdname editModel
// [[Rcpp::export(invisible = true)]]
SEXP setSpeciesIC(SEXP input_model, std::string id, SEXP value, std::string as) {
  Model* model = editableModel(input_model);
  if (as != "amount" && as != "concentration")
    Rcpp::stop("`as` must be \"amount\" or \"concentration\".");
  Species* s = model->getSpecies(id);
  if (s == NULL) Rcpp::stop("No species '" + id + "' in the model.");

  bool unset;
  const double v = editValue(value, unset);
  if (as == "amount") {
    s->unsetInitialConcentration();
    if (unset) s->unsetInitialAmount(); else s->setInitialAmount(v);
  } else {
    s->unsetInitialAmount();
    if (unset) s->unsetInitialConcentration(); else s->setInitialConcentration(v);
  }

  warnIfOverridden(model, "species", id);
  return input_model;
}

// Names in `math` that kinetic-law math cannot resolve.  A plain name may be a
// compartment, species, global parameter, reaction or species reference
// (Level 3) of the model, or one of the law's own local parameters; a call
// must name a function definition.  csymbols (time, avogadro, delay, rateOf)
// and constants have their own node types, so they never reach here.
static void unresolvedNames(const ASTNode* math, const Model* model,
                            const KineticLaw* kl,
                            std::vector<std::string>& bad) {
  if (math == NULL) return;
  const ASTNodeType_t type = math->getType();
  if (type == AST_NAME && math->getName() != NULL) {
    const std::string name = math->getName();
    const bool ok =
      model->getCompartment(name) != NULL || model->getSpecies(name) != NULL ||
      model->getParameter(name) != NULL || model->getReaction(name) != NULL ||
      model->getSpeciesReference(name) != NULL ||
      model->getModifierSpeciesReference(name) != NULL ||
      (kl != NULL && (kl->getLocalParameter(name) != NULL ||
                      kl->getParameter(name) != NULL));
    if (!ok && std::find(bad.begin(), bad.end(), name) == bad.end())
      bad.push_back(name);
  } else if (type == AST_FUNCTION && math->getName() != NULL) {
    const std::string name = math->getName();
    if (model->getFunctionDefinition(name) == NULL &&
        std::find(bad.begin(), bad.end(), name + "()") == bad.end())
      bad.push_back(name + "()");
  }
  for (unsigned int i = 0; i < math->getNumChildren(); i++)
    unresolvedNames(math->getChild(i), model, kl, bad);
}

//'Replace a reaction's rate law
//'
//'Parse an infix formula and make it the kinetic law of a reaction, in place.
//'
//'`formula` uses libSBML's Level 3 infix syntax, the same syntax
//'`getReactionMath()` prints: `k1 * S`, `Vmax * S / (Km + S)`, `S^2`,
//'`exp(-k * time)`, and calls to the model's function definitions. Every name
//'in it must be a compartment, species, parameter, reaction or species
//'reference of the model, one of the reaction's local parameters, or a
//'function definition; anything else is an error and the model is left
//'unchanged.
//'
//'The reaction's local parameters are kept, whether or not the new formula
//'uses them. A reaction without a kinetic law gets one. As with the other
//'setters the model changes in place; see [editModel]. `writeSBML()` runs the
//'full consistency checks, so it reports units that do not add up as warnings.
//'@param input_model a model pointer from `getModel()`
//'@param id the id of the reaction
//'@param formula the new rate law, a single string
//'@return the model pointer, invisibly, so calls can be chained
//'@examples
//'sbml_file <- system.file("examples", "sbmlsimple.xml", package = "r2sbml")
//'model <- getModel(sbml_file)
//'# vcat's local parameter kcat is kept, so the new law can still use it
//'setRateLaw(model, "vcat", "comp * kcat * ES / (1 + P)")
//'getReactionMath(model)
// [[Rcpp::export(invisible = true)]]
SEXP setRateLaw(SEXP input_model, std::string id, SEXP formula) {
  Model* model = editableModel(input_model);
  Reaction* r = model->getReaction(id);
  if (r == NULL) Rcpp::stop("No reaction '" + id + "' in the model.");

  if (TYPEOF(formula) != STRSXP || Rf_length(formula) != 1 ||
      STRING_ELT(formula, 0) == NA_STRING)
    Rcpp::stop("`formula` must be a single string.");
  const std::string text = CHAR(STRING_ELT(formula, 0));

  std::unique_ptr<ASTNode> math(
    SBML_parseL3FormulaWithModel(text.c_str(), model));
  if (math.get() == NULL) {
    char* err = SBML_getLastParseL3Error();
    const std::string msg = err != NULL ? err : "unknown parse error";
    free(err);
    Rcpp::stop("Cannot parse the rate law of reaction '" + id + "': " + msg);
  }

  std::vector<std::string> bad;
  unresolvedNames(math.get(), model, r->getKineticLaw(), bad);
  if (!bad.empty()) {
    std::string names;
    for (size_t i = 0; i < bad.size(); i++)
      names += (i ? ", '" : "'") + bad[i] + "'";
    Rcpp::stop("The rate law of reaction '" + id + "' names " +
               (bad.size() == 1 ? "an undefined id: " : "undefined ids: ") +
               names + ". The model was not changed.");
  }

  KineticLaw* kl = r->isSetKineticLaw() ? r->getKineticLaw()
                                        : r->createKineticLaw();
  // setMath() deep-copies; `math` frees the parsed tree
  if (kl == NULL || kl->setMath(math.get()) != LIBSBML_OPERATION_SUCCESS)
    Rcpp::stop("Could not set the rate law of reaction '" + id + "'.");
  return input_model;
}

// Does `math` read any of `ids` as a plain name?  `shadow` holds ids a
// kinetic law's local parameters hide.
static bool readsAny(const ASTNode* math, const std::vector<std::string>& ids,
                     const KineticLaw* shadow = NULL) {
  if (math == NULL) return false;
  if (math->getType() == AST_NAME && math->getName() != NULL) {
    const std::string name = math->getName();
    if (std::find(ids.begin(), ids.end(), name) != ids.end() &&
        (shadow == NULL || (shadow->getLocalParameter(name) == NULL &&
                            shadow->getParameter(name) == NULL)))
      return true;
  }
  for (unsigned int i = 0; i < math->getNumChildren(); i++)
    if (readsAny(math->getChild(i), ids, shadow)) return true;
  return false;
}

static bool isOneOf(const std::string& x, const std::vector<std::string>& ids) {
  return std::find(ids.begin(), ids.end(), x) != ids.end();
}

static std::string labelOf(const SBase* x, const std::string& kind) {
  return x->isSetIdAttribute() ? kind + " '" + x->getIdAttribute() + "'" : kind;
}

static void addUse(std::vector<std::string>& uses, const std::string& use) {
  if (std::find(uses.begin(), uses.end(), use) == uses.end())
    uses.push_back(use);
}

// Everything left in the model, once reaction `skip` is gone, that reads or
// sets one of `ids`: the reaction id is its rate in Level 3 math, and a
// species reference id is its stoichiometry, which math reads and rules,
// initial assignments and event assignments can set.
static std::vector<std::string> usesOf(const Model* model,
                                       const std::vector<std::string>& ids,
                                       const Reaction* skip) {
  std::vector<std::string> uses;
  for (unsigned int i = 0; i < model->getNumRules(); i++) {
    const Rule* r = model->getRule(i);
    const std::string kind = r->isAssignment() ? "assignment rule"
                           : r->isRate() ? "rate rule" : "algebraic rule";
    if (readsAny(r->getMath(), ids) ||
        (r->isSetVariable() && isOneOf(r->getVariable(), ids)))
      addUse(uses, r->isSetVariable()
                     ? "the " + kind + " for '" + r->getVariable() + "'"
                     : "an " + kind);
  }
  for (unsigned int i = 0; i < model->getNumInitialAssignments(); i++) {
    const InitialAssignment* ia = model->getInitialAssignment(i);
    if (readsAny(ia->getMath(), ids) || isOneOf(ia->getSymbol(), ids))
      addUse(uses, "the initial assignment for '" + ia->getSymbol() + "'");
  }
  for (unsigned int i = 0; i < model->getNumReactions(); i++) {
    const Reaction* rn = model->getReaction(i);
    if (rn == skip) continue;
    const KineticLaw* kl = rn->getKineticLaw();
    bool used = kl != NULL && readsAny(kl->getMath(), ids, kl);
    // Level 2 stoichiometryMath
    const unsigned int nr = rn->getNumReactants();
    for (unsigned int j = 0; !used && j < nr + rn->getNumProducts(); j++) {
      const SpeciesReference* sr = j < nr
        ? rn->getReactant(j) : rn->getProduct(j - nr);
      used = sr->isSetStoichiometryMath() &&
             readsAny(sr->getStoichiometryMath()->getMath(), ids);
    }
    if (used) addUse(uses, labelOf(rn, "reaction"));
  }
  for (unsigned int i = 0; i < model->getNumEvents(); i++) {
    const Event* e = model->getEvent(i);
    bool used =
      (e->isSetTrigger() && readsAny(e->getTrigger()->getMath(), ids)) ||
      (e->isSetDelay() && readsAny(e->getDelay()->getMath(), ids)) ||
      (e->isSetPriority() && readsAny(e->getPriority()->getMath(), ids));
    for (unsigned int j = 0; !used && j < e->getNumEventAssignments(); j++) {
      const EventAssignment* ea = e->getEventAssignment(j);
      used = readsAny(ea->getMath(), ids) || isOneOf(ea->getVariable(), ids);
    }
    if (used) addUse(uses, labelOf(e, "event"));
  }
  for (unsigned int i = 0; i < model->getNumConstraints(); i++)
    if (readsAny(model->getConstraint(i)->getMath(), ids))
      addUse(uses, "a constraint");
  return uses;
}

//'Remove a reaction
//'
//'Delete a reaction from a model, in place, with its species references and
//'kinetic law (local parameters included).
//'
//'Removal is refused, and the model left unchanged, when something that
//'stays behind still uses the reaction: math that reads its id (in Level 3
//'that is the reaction's rate) or the id of one of its species references
//'(that is a stoichiometry), or a rule, initial assignment or event assignment
//'that sets such a stoichiometry. The error lists what uses it.
//'
//'The species stay. A species no other reaction or rule changes keeps its
//'initial value from then on. As with the other setters the model changes in
//'place; use [copyModel()] first to keep the original. To switch a reaction
//'off but keep it, set its rate law to zero with `setRateLaw(model, id, "0")`.
//'@param input_model a model pointer from `getModel()`
//'@param id the id of the reaction
//'@return the model pointer, invisibly, so calls can be chained
//'@examples
//'sbml_file <- system.file("examples", "sbmlmutlicompartment.xml", package = "r2sbml")
//'model <- getModel(sbml_file)
//'removeReaction(model, "degradation")
//'getReactionMath(model)
// [[Rcpp::export(invisible = true)]]
SEXP removeReaction(SEXP input_model, std::string id) {
  Model* model = editableModel(input_model);
  Reaction* r = model->getReaction(id);
  if (r == NULL) Rcpp::stop("No reaction '" + id + "' in the model.");

  std::vector<std::string> ids(1, id);
  for (unsigned int j = 0; j < r->getNumReactants(); j++)
    if (r->getReactant(j)->isSetId()) ids.push_back(r->getReactant(j)->getId());
  for (unsigned int j = 0; j < r->getNumProducts(); j++)
    if (r->getProduct(j)->isSetId()) ids.push_back(r->getProduct(j)->getId());
  for (unsigned int j = 0; j < r->getNumModifiers(); j++)
    if (r->getModifier(j)->isSetId()) ids.push_back(r->getModifier(j)->getId());

  const std::vector<std::string> uses = usesOf(model, ids, r);
  if (!uses.empty()) {
    std::string list;
    for (size_t i = 0; i < uses.size(); i++)
      list += (i == 0 ? "" : i + 1 == uses.size() ? " and " : ", ") + uses[i];
    Rcpp::stop("Cannot remove reaction '" + id + "': " + list +
               (uses.size() == 1 ? " uses" : " use") +
               " it. The model was not changed.");
  }

  // removeReaction() hands back the detached reaction for the caller to free
  std::unique_ptr<Reaction> removed(model->removeReaction(id));
  if (removed.get() == NULL)
    Rcpp::stop("Could not remove reaction '" + id + "'.");
  return input_model;
}

// ---------------------------------------------------------------------------
// Adding components, and removing ones other than reactions.
//
// Each add builds the component on the stack and hands a copy to libSBML's
// addX(), so a refused id or formula leaves the model untouched -- the same
// "validate first, mutate last" rule the setters follow.  Each remove reuses
// usesOf() to refuse while remaining math reads the id, and adds the
// structural references usesOf() does not cover (a species in a compartment,
// a reaction's species references).  writeSBML()'s full consistency check is
// the backstop for subtler invalidity.
// ---------------------------------------------------------------------------

// True if `id` is already an SId of a compartment, species, parameter,
// reaction, function definition, event or species reference.  (Unit
// definitions and local parameters are in separate namespaces.)
static bool idInUse(const Model* model, const std::string& id) {
  return model->getCompartment(id) != NULL || model->getSpecies(id) != NULL ||
         model->getParameter(id) != NULL || model->getReaction(id) != NULL ||
         model->getFunctionDefinition(id) != NULL ||
         model->getEvent(id) != NULL ||
         model->getSpeciesReference(id) != NULL ||
         model->getModifierSpeciesReference(id) != NULL;
}

static void requireFreshId(const Model* model, const std::string& id) {
  if (idInUse(model, id))
    Rcpp::stop("The id '" + id + "' is already in use in the model.");
}

// Parse an infix formula against the model and reject any name it cannot
// resolve, exactly as setRateLaw() does.  Returns a heap ASTNode the caller
// owns (wrap it in a unique_ptr), or stops with the model unchanged.  `kl`
// lets a reaction's local parameters resolve; pass NULL for rule math.
static ASTNode* parseFormulaOrStop(Model* model, SEXP formula,
                                   const KineticLaw* kl,
                                   const std::string& what) {
  if (TYPEOF(formula) != STRSXP || Rf_length(formula) != 1 ||
      STRING_ELT(formula, 0) == NA_STRING)
    Rcpp::stop("`formula` must be a single string.");
  const std::string text = CHAR(STRING_ELT(formula, 0));
  ASTNode* math = SBML_parseL3FormulaWithModel(text.c_str(), model);
  if (math == NULL) {
    char* err = SBML_getLastParseL3Error();
    const std::string msg = err != NULL ? err : "unknown parse error";
    free(err);
    Rcpp::stop("Cannot parse " + what + ": " + msg);
  }
  std::vector<std::string> bad;
  unresolvedNames(math, model, kl, bad);
  if (!bad.empty()) {
    delete math;
    std::string names;
    for (size_t i = 0; i < bad.size(); i++)
      names += (i ? ", '" : "'") + bad[i] + "'";
    Rcpp::stop(what + " names " +
               (bad.size() == 1 ? "an undefined id: " : "undefined ids: ") +
               names + ". The model was not changed.");
  }
  return math;
}

static void refuseIfUsed(const std::string& kind, const std::string& id,
                         const std::vector<std::string>& uses) {
  if (uses.empty()) return;
  std::string list;
  for (size_t i = 0; i < uses.size(); i++)
    list += (i == 0 ? "" : i + 1 == uses.size() ? " and " : ", ") + uses[i];
  Rcpp::stop("Cannot remove " + kind + " '" + id + "': " + list +
             (uses.size() == 1 ? " uses" : " use") +
             " it. The model was not changed.");
}

//'Add a component to a model
//'
//'Add a parameter, compartment or species to a loaded model, in place. The new
//'component needs an id that is a valid SBML id and not already used in the
//'model.
//'
//'As with the setters the model changes in place; use [copyModel()] first to
//'keep the original, and see [editModel]. A new species names the compartment
//'it lives in, which must already exist. `writeSBML()` runs the full
//'consistency checks, so a model an edit leaves inconsistent is reported there.
//'@param input_model a model pointer from `getModel()`
//'@param id the id of the new component
//'@param value a parameter's value; `NULL` (the default) or `NA` leaves it unset
//'@param size a compartment's size; `NULL` or `NA` leaves it unset
//'@param spatialDimensions a compartment's spatial dimensions (default 3)
//'@param compartment the id of the compartment a new species lives in
//'@param initial a species' initial value; `NULL` or `NA` leaves it unset
//'@param as whether a species' `initial` is an `"amount"` or a `"concentration"`
//'@param hasOnlySubstanceUnits whether the species is measured as an amount
//'@param boundaryCondition whether the species is a boundary species
//'@param constant whether the component is constant (species default `FALSE`,
//'  parameter and compartment default `TRUE`)
//'@return the model pointer, invisibly, so calls can be chained
//'@examples
//'sbml_file <- system.file("examples", "sbmlsimple.xml", package = "r2sbml")
//'model <- getModel(sbml_file)
//'addParameter(model, "kdeg", 0.1)
//'addCompartment(model, "cell", 1)
//'addSpecies(model, "P2", "comp", 0, as = "concentration")
//'getParameterTable(model)
//'@name addComponent
//'@rdname addComponent
// [[Rcpp::export(invisible = true)]]
SEXP addParameter(SEXP input_model, std::string id, SEXP value = R_NilValue,
                  bool constant = true) {
  Model* model = editableModel(input_model);
  requireFreshId(model, id);
  Parameter p(model->getSBMLNamespaces());
  if (p.setId(id) != LIBSBML_OPERATION_SUCCESS)
    Rcpp::stop("'" + id + "' is not a valid SBML id.");
  p.setConstant(constant);
  if (value != R_NilValue) {
    bool unset; const double v = editValue(value, unset);
    if (!unset) p.setValue(v);
  }
  if (model->addParameter(&p) != LIBSBML_OPERATION_SUCCESS)
    Rcpp::stop("Could not add parameter '" + id + "'.");
  return input_model;
}

//'@rdname addComponent
// [[Rcpp::export(invisible = true)]]
SEXP addCompartment(SEXP input_model, std::string id, SEXP size = R_NilValue,
                    double spatialDimensions = 3, bool constant = true) {
  Model* model = editableModel(input_model);
  requireFreshId(model, id);
  Compartment c(model->getSBMLNamespaces());
  if (c.setId(id) != LIBSBML_OPERATION_SUCCESS)
    Rcpp::stop("'" + id + "' is not a valid SBML id.");
  c.setConstant(constant);
  c.setSpatialDimensions(spatialDimensions);
  if (size != R_NilValue) {
    bool unset; const double v = editValue(size, unset);
    if (!unset) c.setSize(v);
  }
  if (model->addCompartment(&c) != LIBSBML_OPERATION_SUCCESS)
    Rcpp::stop("Could not add compartment '" + id + "'.");
  return input_model;
}

//'@rdname addComponent
// [[Rcpp::export(invisible = true)]]
SEXP addSpecies(SEXP input_model, std::string id, std::string compartment,
                SEXP initial = R_NilValue, std::string as = "amount",
                bool hasOnlySubstanceUnits = false,
                bool boundaryCondition = false, bool constant = false) {
  Model* model = editableModel(input_model);
  if (as != "amount" && as != "concentration")
    Rcpp::stop("`as` must be \"amount\" or \"concentration\".");
  requireFreshId(model, id);
  if (model->getCompartment(compartment) == NULL)
    Rcpp::stop("No compartment '" + compartment + "' in the model.");
  Species s(model->getSBMLNamespaces());
  if (s.setId(id) != LIBSBML_OPERATION_SUCCESS)
    Rcpp::stop("'" + id + "' is not a valid SBML id.");
  s.setCompartment(compartment);
  s.setHasOnlySubstanceUnits(hasOnlySubstanceUnits);
  s.setBoundaryCondition(boundaryCondition);
  s.setConstant(constant);
  if (initial != R_NilValue) {
    bool unset; const double v = editValue(initial, unset);
    if (!unset) {
      if (as == "amount") s.setInitialAmount(v);
      else                s.setInitialConcentration(v);
    }
  }
  if (model->addSpecies(&s) != LIBSBML_OPERATION_SUCCESS)
    Rcpp::stop("Could not add species '" + id + "'.");
  return input_model;
}

// A named numeric vector (species id -> stoichiometry) from R, or empty.
static std::vector<std::pair<std::string, double> >
namedStoich(Rcpp::Nullable<Rcpp::NumericVector> x, const char* arg) {
  std::vector<std::pair<std::string, double> > out;
  if (x.isNull()) return out;
  Rcpp::NumericVector v(x.get());
  if (v.size() == 0) return out;
  SEXP nm = Rf_getAttrib(v, R_NamesSymbol);
  if (nm == R_NilValue)
    Rcpp::stop(std::string("`") + arg +
               "` must be a named numeric vector, e.g. c(S = 1).");
  Rcpp::CharacterVector names(nm);
  for (int i = 0; i < v.size(); i++) {
    const std::string sp = Rcpp::as<std::string>(names[i]);
    if (sp.empty())
      Rcpp::stop(std::string("Every entry of `") + arg +
                 "` needs a species name.");
    out.push_back(std::make_pair(sp, v[i]));
  }
  return out;
}

//'Add a reaction
//'
//'Add a reaction to a loaded model, in place, with its reactants, products,
//'modifiers and (optionally) a rate law.
//'
//'`reactants` and `products` are named numeric vectors mapping a species id to
//'its stoichiometry, e.g. `c(E = 1, S = 1)`; `modifiers` is a character vector
//'of species ids. Every species named must already be in the model (add it
//'first with [addSpecies()]). `rateLaw` is an infix formula in the same Level 3
//'syntax [setRateLaw()] takes, over the model's compartments, species,
//'parameters and reactions; local parameters are not added here, so name global
//'parameters (add them with [addParameter()]). Anything unresolved, or an
//'unknown species, is an error and the model is left unchanged.
//'@param input_model a model pointer from `getModel()`
//'@param id the id of the new reaction
//'@param reactants a named numeric vector of reactant stoichiometries, or `NULL`
//'@param products a named numeric vector of product stoichiometries, or `NULL`
//'@param modifiers a character vector of modifier species ids, or `NULL`
//'@param rateLaw the rate law, a single string; `NULL` adds no kinetic law
//'@param reversible whether the reaction is reversible (default `FALSE`)
//'@return the model pointer, invisibly, so calls can be chained
//'@examples
//'sbml_file <- system.file("examples", "sbmlsimple.xml", package = "r2sbml")
//'model <- getModel(sbml_file)
//'addParameter(model, "kdeg", 0.1)
//'addReaction(model, "deg", reactants = c(P = 1), rateLaw = "comp * kdeg * P")
//'getReactionTable(model)
//'getReactionStoichiometry(model)
// [[Rcpp::export(invisible = true)]]
SEXP addReaction(SEXP input_model, std::string id,
                 Rcpp::Nullable<Rcpp::NumericVector> reactants = R_NilValue,
                 Rcpp::Nullable<Rcpp::NumericVector> products = R_NilValue,
                 Rcpp::Nullable<Rcpp::CharacterVector> modifiers = R_NilValue,
                 SEXP rateLaw = R_NilValue, bool reversible = false) {
  Model* model = editableModel(input_model);
  requireFreshId(model, id);

  const std::vector<std::pair<std::string, double> > rs =
      namedStoich(reactants, "reactants");
  const std::vector<std::pair<std::string, double> > ps =
      namedStoich(products, "products");
  std::vector<std::string> ms;
  if (modifiers.isNotNull()) {
    Rcpp::CharacterVector m(modifiers.get());
    for (int i = 0; i < m.size(); i++) ms.push_back(Rcpp::as<std::string>(m[i]));
  }

  // every named species must exist, else refuse with the model unchanged
  std::vector<std::string> missing;
  for (size_t i = 0; i < rs.size(); i++)
    if (model->getSpecies(rs[i].first) == NULL) missing.push_back(rs[i].first);
  for (size_t i = 0; i < ps.size(); i++)
    if (model->getSpecies(ps[i].first) == NULL) missing.push_back(ps[i].first);
  for (size_t i = 0; i < ms.size(); i++)
    if (model->getSpecies(ms[i]) == NULL) missing.push_back(ms[i]);
  if (!missing.empty()) {
    std::string names;
    for (size_t i = 0; i < missing.size(); i++)
      names += (i ? ", '" : "'") + missing[i] + "'";
    Rcpp::stop("Reaction '" + id + "' names " +
               (missing.size() == 1 ? "a species not in the model: "
                                    : "species not in the model: ") +
               names + ". The model was not changed.");
  }

  Reaction r(model->getSBMLNamespaces());
  if (r.setId(id) != LIBSBML_OPERATION_SUCCESS)
    Rcpp::stop("'" + id + "' is not a valid SBML id.");
  r.setReversible(reversible);
  for (size_t i = 0; i < rs.size(); i++) {
    SpeciesReference* sr = r.createReactant();
    sr->setSpecies(rs[i].first); sr->setStoichiometry(rs[i].second);
    sr->setConstant(true);
  }
  for (size_t i = 0; i < ps.size(); i++) {
    SpeciesReference* sr = r.createProduct();
    sr->setSpecies(ps[i].first); sr->setStoichiometry(ps[i].second);
    sr->setConstant(true);
  }
  for (size_t i = 0; i < ms.size(); i++)
    r.createModifier()->setSpecies(ms[i]);

  if (rateLaw != R_NilValue) {
    std::unique_ptr<ASTNode> math(parseFormulaOrStop(
        model, rateLaw, NULL, "the rate law of reaction '" + id + "'"));
    KineticLaw* kl = r.createKineticLaw();
    if (kl == NULL || kl->setMath(math.get()) != LIBSBML_OPERATION_SUCCESS)
      Rcpp::stop("Could not set the rate law of reaction '" + id + "'.");
  }

  if (model->addReaction(&r) != LIBSBML_OPERATION_SUCCESS)
    Rcpp::stop("Could not add reaction '" + id + "'.");
  return input_model;
}

// A rule's variable must be a non-constant species, compartment, parameter or
// species reference the model already has, and not already set by another rule.
static void checkRuleTarget(Model* model, const std::string& variable) {
  bool found = false, isConst = false;
  if (Species* s = model->getSpecies(variable)) {
    found = true; isConst = s->getConstant();
  } else if (Compartment* c = model->getCompartment(variable)) {
    found = true; isConst = c->getConstant();
  } else if (Parameter* p = model->getParameter(variable)) {
    found = true; isConst = p->getConstant();
  } else if (SpeciesReference* sr = model->getSpeciesReference(variable)) {
    found = true; isConst = sr->getConstant();
  }
  if (!found)
    Rcpp::stop("No species, compartment, parameter or species reference '" +
               variable + "' to attach a rule to.");
  if (isConst)
    Rcpp::stop("'" + variable + "' is constant; a rule can only set a "
               "non-constant variable.");
  if (model->getRule(variable) != NULL)
    Rcpp::stop("'" + variable +
               "' is already set by a rule; a variable can have only one.");
}

//'Add a rule
//'
//'Add an assignment rule (the variable equals the formula at all times) or a
//'rate rule (the formula is the variable's time derivative) to a loaded model,
//'in place.
//'
//'`variable` must be a non-constant species, compartment, parameter or species
//'reference the model already has, and not already set by another rule. The
//'`formula` is an infix formula in the same Level 3 syntax [setRateLaw()]
//'takes; an unresolved name is an error and the model is left unchanged. To
//'start from a fresh parameter, add it with `addParameter(model, id,
//'constant = FALSE)` first.
//'@param input_model a model pointer from `getModel()`
//'@param variable the id the rule sets
//'@param formula the rule's math, a single string
//'@return the model pointer, invisibly, so calls can be chained
//'@examples
//'sbml_file <- system.file("examples", "sbmlsimple.xml", package = "r2sbml")
//'model <- getModel(sbml_file)
//'addParameter(model, "Etot", constant = FALSE)
//'addAssignmentRule(model, "Etot", "E + ES")
//'getRuleMath(model)
//'@name addRule
//'@rdname addRule
// [[Rcpp::export(invisible = true)]]
SEXP addAssignmentRule(SEXP input_model, std::string variable, SEXP formula) {
  Model* model = editableModel(input_model);
  checkRuleTarget(model, variable);
  std::unique_ptr<ASTNode> math(parseFormulaOrStop(
      model, formula, NULL, "the assignment rule for '" + variable + "'"));
  AssignmentRule rule(model->getSBMLNamespaces());
  rule.setVariable(variable);
  if (rule.setMath(math.get()) != LIBSBML_OPERATION_SUCCESS ||
      model->addRule(&rule) != LIBSBML_OPERATION_SUCCESS)
    Rcpp::stop("Could not add the assignment rule for '" + variable + "'.");
  return input_model;
}

//'@rdname addRule
// [[Rcpp::export(invisible = true)]]
SEXP addRateRule(SEXP input_model, std::string variable, SEXP formula) {
  Model* model = editableModel(input_model);
  checkRuleTarget(model, variable);
  std::unique_ptr<ASTNode> math(parseFormulaOrStop(
      model, formula, NULL, "the rate rule for '" + variable + "'"));
  RateRule rule(model->getSBMLNamespaces());
  rule.setVariable(variable);
  if (rule.setMath(math.get()) != LIBSBML_OPERATION_SUCCESS ||
      model->addRule(&rule) != LIBSBML_OPERATION_SUCCESS)
    Rcpp::stop("Could not add the rate rule for '" + variable + "'.");
  return input_model;
}

//'Remove a component
//'
//'Remove a parameter, species, compartment or rule from a loaded model, in
//'place. To remove a reaction, use [removeReaction()].
//'
//'Removal of a parameter, species or compartment is refused, and the model left
//'unchanged, while something that stays behind still uses it: math that reads
//'the id, a conversion factor pointing at a parameter, a reaction whose species
//'references a removed species, or a species or reaction in a removed
//'compartment. The error lists what uses it. `removeRule()` takes the
//'`variable` an assignment or rate rule sets and removes that rule; the
//'variable then keeps its declared value.
//'@param input_model a model pointer from `getModel()`
//'@param id the id of the parameter, species or compartment to remove
//'@param variable the variable whose rule to remove
//'@return the model pointer, invisibly, so calls can be chained
//'@examples
//'sbml_file <- system.file("examples", "sbmlsimple.xml", package = "r2sbml")
//'model <- getModel(sbml_file)
//'addParameter(model, "tmp", 1)
//'removeParameter(model, "tmp")
//'@name removeComponent
//'@rdname removeComponent
// [[Rcpp::export(invisible = true)]]
SEXP removeParameter(SEXP input_model, std::string id) {
  Model* model = editableModel(input_model);
  if (model->getParameter(id) == NULL)
    Rcpp::stop("No parameter '" + id + "' in the model.");
  std::vector<std::string> ids(1, id);
  std::vector<std::string> uses = usesOf(model, ids, NULL);
  if (model->isSetConversionFactor() && model->getConversionFactor() == id)
    addUse(uses, "the model's conversion factor");
  for (unsigned int i = 0; i < model->getNumSpecies(); i++) {
    const Species* s = model->getSpecies(i);
    if (s->isSetConversionFactor() && s->getConversionFactor() == id)
      addUse(uses, labelOf(s, "species"));
  }
  refuseIfUsed("parameter", id, uses);
  std::unique_ptr<Parameter> removed(model->removeParameter(id));
  if (removed.get() == NULL)
    Rcpp::stop("Could not remove parameter '" + id + "'.");
  return input_model;
}

//'@rdname removeComponent
// [[Rcpp::export(invisible = true)]]
SEXP removeSpecies(SEXP input_model, std::string id) {
  Model* model = editableModel(input_model);
  if (model->getSpecies(id) == NULL)
    Rcpp::stop("No species '" + id + "' in the model.");
  std::vector<std::string> ids(1, id);
  std::vector<std::string> uses = usesOf(model, ids, NULL);
  for (unsigned int i = 0; i < model->getNumReactions(); i++) {
    const Reaction* rn = model->getReaction(i);
    bool ref = false;
    for (unsigned int j = 0; !ref && j < rn->getNumReactants(); j++)
      ref = rn->getReactant(j)->getSpecies() == id;
    for (unsigned int j = 0; !ref && j < rn->getNumProducts(); j++)
      ref = rn->getProduct(j)->getSpecies() == id;
    for (unsigned int j = 0; !ref && j < rn->getNumModifiers(); j++)
      ref = rn->getModifier(j)->getSpecies() == id;
    if (ref) addUse(uses, labelOf(rn, "reaction"));
  }
  refuseIfUsed("species", id, uses);
  std::unique_ptr<Species> removed(model->removeSpecies(id));
  if (removed.get() == NULL)
    Rcpp::stop("Could not remove species '" + id + "'.");
  return input_model;
}

//'@rdname removeComponent
// [[Rcpp::export(invisible = true)]]
SEXP removeCompartment(SEXP input_model, std::string id) {
  Model* model = editableModel(input_model);
  if (model->getCompartment(id) == NULL)
    Rcpp::stop("No compartment '" + id + "' in the model.");
  std::vector<std::string> ids(1, id);
  std::vector<std::string> uses = usesOf(model, ids, NULL);
  for (unsigned int i = 0; i < model->getNumSpecies(); i++) {
    const Species* s = model->getSpecies(i);
    if (s->getCompartment() == id) addUse(uses, labelOf(s, "species"));
  }
  for (unsigned int i = 0; i < model->getNumReactions(); i++) {
    const Reaction* rn = model->getReaction(i);
    if (rn->isSetCompartment() && rn->getCompartment() == id)
      addUse(uses, labelOf(rn, "reaction"));
  }
  for (unsigned int i = 0; i < model->getNumCompartments(); i++) {
    const Compartment* c = model->getCompartment(i);
    if (c->isSetOutside() && c->getOutside() == id)
      addUse(uses, labelOf(c, "compartment"));
  }
  refuseIfUsed("compartment", id, uses);
  std::unique_ptr<Compartment> removed(model->removeCompartment(id));
  if (removed.get() == NULL)
    Rcpp::stop("Could not remove compartment '" + id + "'.");
  return input_model;
}

//'@rdname removeComponent
// [[Rcpp::export(invisible = true)]]
SEXP removeRule(SEXP input_model, std::string variable) {
  Model* model = editableModel(input_model);
  if (model->getRule(variable) == NULL)
    Rcpp::stop("No assignment or rate rule for '" + variable +
               "' in the model.");
  std::unique_ptr<Rule> removed(model->removeRule(variable));
  if (removed.get() == NULL)
    Rcpp::stop("Could not remove the rule for '" + variable + "'.");
  return input_model;
}
