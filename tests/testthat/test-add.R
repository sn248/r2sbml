# DISCLAIMER: This software is provided "as is", without warranty of any
# kind, express or implied, including but not limited to the warranties of
# merchantability, fitness for a particular purpose and non-infringement. In
# no event shall the authors or copyright holders be liable for any claim,
# damages or other liability, whether in an action of contract, tort or
# otherwise, arising from, out of or in connection with this software or its
# use.

# --- Adding and removing model components ------------------------------------
#
# The adders build a component and hand libSBML a copy, validating first so a
# rejected edit leaves the model unchanged; the removers refuse while anything
# that stays behind still references the component. The real proof is the
# round trip: add, writeSBML(), read back, and the component is there.

example_model <- function(name = "sbmlsimple.xml") {
    f <- system.file("examples", name, package = "r2sbml")
    if (f == "") f <- file.path("../../inst/examples", name)
    getModel(f)
}

has_id <- function(tbl, id) id %in% as.character(unlist(tbl))

test_that("addParameter adds, and refuses a clashing or invalid id", {
    model <- example_model()
    expect_invisible(addParameter(model, "kx", 2.5))
    expect_true(has_id(getParameterTable(model), "kx"))

    expect_error(addParameter(model, "comp", 1), "already in use")   # a compartment
    expect_error(addParameter(model, "1bad", 1), "not a valid SBML id")
})

test_that("addCompartment and addSpecies add, with validation", {
    model <- example_model()
    addCompartment(model, "cell", 3)
    expect_true("cell" %in% getCmtNames(model))

    addSpecies(model, "Snew", "comp", 0.5, as = "concentration")
    expect_true("Snew" %in% getSpeciesNames(model))

    expect_error(addSpecies(model, "Sx", "nowhere", 1), "No compartment")
    expect_error(addSpecies(model, "Sy", "comp", 1, as = "stuff"), "amount.*concentration")
    expect_error(addCompartment(model, "comp", 1), "already in use")
})

test_that("addReaction adds reactants, products and a rate law", {
    model <- example_model()
    addParameter(model, "kdeg", 0.1)
    expect_invisible(
        addReaction(model, "deg", reactants = c(P = 1),
                    rateLaw = "comp * kdeg * P"))

    rt <- getReactionTable(model)
    expect_true("deg" %in% rt$ID)
    st <- getReactionStoichiometry(model)
    deg <- st[st$Reaction == "deg", ]
    expect_identical(deg$Species, "P")
    expect_identical(deg$Role, "reactant")
    expect_identical(deg$Stoichiometry, 1)
})

test_that("addReaction refuses unknown species and bad rate laws, unchanged", {
    model <- example_model()
    n0 <- nrow(getReactionTable(model))

    expect_error(addReaction(model, "r1", reactants = c(Ghost = 1)),
                 "not in the model")
    expect_error(addReaction(model, "r2", reactants = c(P = 1),
                             rateLaw = "nosuchparam * P"),
                 "undefined id")
    # neither reaction was added
    expect_identical(nrow(getReactionTable(model)), n0)
})

test_that("a reversible reaction with a modifier round-trips the structure", {
    model <- example_model()
    addParameter(model, "kf", 1)
    addSpecies(model, "Z", "comp", 0)
    addReaction(model, "rz", reactants = c(S = 2), products = c(Z = 1),
                modifiers = "E", rateLaw = "comp * kf * S * E", reversible = TRUE)
    st <- getReactionStoichiometry(model)
    rz <- st[st$Reaction == "rz", ]
    expect_identical(rz$Species, c("S", "Z", "E"))
    expect_identical(rz$Role, c("reactant", "product", "modifier"))
    expect_identical(rz$Stoichiometry, c(2, 1, NA_real_))
    expect_true(getReactionTable(model)$Reversible[getReactionTable(model)$ID == "rz"])
})

test_that("addAssignmentRule and addRateRule add rules, with validation", {
    model <- example_model()
    addParameter(model, "Etot", constant = FALSE)
    expect_invisible(addAssignmentRule(model, "Etot", "E + ES"))
    expect_match(paste(capture.output(getRuleMath(model)), collapse = "\n"), "Etot")

    addParameter(model, "acc", 0, constant = FALSE)
    addRateRule(model, "acc", "comp * ES")
    expect_match(paste(capture.output(getRuleMath(model)), collapse = "\n"), "acc")

    # a constant target, an unknown target, and a second rule are all refused
    addParameter(model, "kconst", 1)   # constant by default
    expect_error(addAssignmentRule(model, "kconst", "1"), "constant")
    expect_error(addAssignmentRule(model, "nope", "1"), "No species, compartment")
    expect_error(addAssignmentRule(model, "Etot", "E"), "already set by a rule")
})

test_that("remove refuses while something references the component", {
    model <- example_model()
    expect_error(removeSpecies(model, "E"), "Cannot remove species 'E'")   # in veq
    expect_error(removeCompartment(model, "comp"), "Cannot remove compartment")

    addParameter(model, "kk", 1)
    addReaction(model, "rk", reactants = c(P = 1), rateLaw = "comp * kk * P")
    expect_error(removeParameter(model, "kk"), "Cannot remove parameter 'kk'")
})

test_that("remove deletes an unreferenced component", {
    model <- example_model()
    addParameter(model, "tmp", 1)
    addParameter(model, "keep", 2)   # so the table is never empty after removal
    expect_true(has_id(getParameterTable(model), "tmp"))
    expect_invisible(removeParameter(model, "tmp"))
    expect_false(has_id(getParameterTable(model), "tmp"))
    expect_true(has_id(getParameterTable(model), "keep"))

    addSpecies(model, "iso", "comp", 0)
    removeSpecies(model, "iso")
    expect_false("iso" %in% getSpeciesNames(model))

    addParameter(model, "r", constant = FALSE)
    addAssignmentRule(model, "r", "E + S")
    removeRule(model, "r")
    expect_error(removeRule(model, "r"), "No assignment or rate rule")
})

test_that("added components round-trip through writeSBML and convertReactions", {
    model <- example_model()
    addParameter(model, "kdeg", 0.1)
    addReaction(model, "deg", reactants = c(P = 1), rateLaw = "comp * kdeg * P")

    out <- tempfile(fileext = ".xml")
    on.exit(unlink(out), add = TRUE)
    suppressWarnings(writeSBML(model, out))
    reread <- getModel(out)
    expect_true("deg" %in% getReactionTable(reread)$ID)
    expect_true(has_id(getParameterTable(reread), "kdeg"))

    rout <- tempfile(fileext = ".R")
    on.exit(unlink(rout), add = TRUE)
    expect_invisible(convertReactions(model, rout, format = "R"))
    expect_true(file.exists(rout))
})
