# DISCLAIMER: This software is provided "as is", without warranty of any
# kind, express or implied, including but not limited to the warranties of
# merchantability, fitness for a particular purpose and non-infringement. In
# no event shall the authors or copyright holders be liable for any claim,
# damages or other liability, whether in an action of contract, tort or
# otherwise, arising from, out of or in connection with this software or its
# use.

# --- Reaction structure as data ----------------------------------------------
#
# getReactionTable() gives each reaction's rate law; getReactionStoichiometry()
# and getReactionParameters() give what it leaves out -- the reactants,
# products and modifiers with their stoichiometries, and the local parameters
# under the prefixed names convertReactions() promotes them to.

example_model <- function(name) {
    f <- system.file("examples", name, package = "r2sbml")
    if (f == "") f <- file.path("../../inst/examples", name)
    getModel(f)
}

test_that("getReactionTable() carries a Compartment column", {
    model <- example_model("sbmlsimple.xml")
    rt <- getReactionTable(model)
    expect_true("Compartment" %in% names(rt))
    expect_identical(rt$ID, c("veq", "vcat"))
    # sbmlsimple's reactions set no compartment attribute
    expect_identical(rt$Compartment, c("", ""))
})

test_that("getReactionStoichiometry() returns reactants and products", {
    model <- example_model("sbmlsimple.xml")
    st <- getReactionStoichiometry(model)

    expect_identical(names(st),
                     c("Reaction", "Species", "Role", "Stoichiometry"))
    # veq: E + S -> ES ; vcat: ES -> E + P
    expect_identical(st$Reaction,
                     c("veq", "veq", "veq", "vcat", "vcat", "vcat"))
    expect_identical(st$Species, c("E", "S", "ES", "ES", "E", "P"))
    expect_identical(st$Role,
                     c("reactant", "reactant", "product",
                       "reactant", "product", "product"))
    expect_identical(st$Stoichiometry, rep(1, 6))
})

test_that("getReactionParameters() uses the promoted <reaction>_<param> names", {
    model <- example_model("sbmlsimple.xml")
    pr <- getReactionParameters(model)

    expect_identical(names(pr), c("Reaction", "Parameter", "Local", "Value"))
    expect_identical(pr$Parameter, c("veq_kon", "veq_koff", "vcat_kcat"))
    expect_identical(pr$Local, c("kon", "koff", "kcat"))
    expect_identical(pr$Value, c(1e6, 0.2, 0.1))

    # The promoted names must be exactly the ones convertReactions() writes
    # into the `parameters` vector, which is the whole point of the prefix.
    out <- tempfile(fileext = ".R")
    on.exit(unlink(out), add = TRUE)
    invisible(capture.output(convertReactions(model, out, format = "R")))
    code <- readLines(out)
    for (nm in pr$Parameter)
        expect_true(any(grepl(paste0("\\b", nm, "\\b"), code)),
                    info = nm)
})

test_that("the reaction queries error on a model with no reactions", {
    model <- example_model("sbmlevent.xml")
    expect_error(getReactionStoichiometry(model), "No reactions present")
    expect_error(getReactionParameters(model),   "No reactions present")
})

test_that("modifiers and unset stoichiometries are reported", {
    # A reaction with a modifier (no stoichiometry) and a reactant whose
    # stoichiometry a rule sets (so the reaction leaves it unset).
    xml <- paste0(
        '<?xml version="1.0" encoding="UTF-8"?>\n',
        '<sbml xmlns="http://www.sbml.org/sbml/level3/version2/core" level="3" version="2">\n',
        '<model id="mod">\n',
        '<listOfCompartments>\n',
        '<compartment id="c" spatialDimensions="3" size="1" constant="true"/>\n',
        '</listOfCompartments>\n',
        '<listOfSpecies>\n',
        '<species id="A" compartment="c" initialAmount="1" hasOnlySubstanceUnits="true" boundaryCondition="false" constant="false"/>\n',
        '<species id="B" compartment="c" initialAmount="0" hasOnlySubstanceUnits="true" boundaryCondition="false" constant="false"/>\n',
        '<species id="E" compartment="c" initialAmount="1" hasOnlySubstanceUnits="true" boundaryCondition="true" constant="false"/>\n',
        '<species id="n" compartment="c" initialAmount="2" hasOnlySubstanceUnits="true" boundaryCondition="true" constant="false"/>\n',
        '</listOfSpecies>\n',
        '<listOfParameters><parameter id="k" value="1" constant="true"/></listOfParameters>\n',
        '<listOfRules>\n',
        '<rateRule variable="n"><math xmlns="http://www.w3.org/1998/Math/MathML"><cn>0</cn></math></rateRule>\n',
        '<assignmentRule variable="sref"><math xmlns="http://www.w3.org/1998/Math/MathML"><ci>n</ci></math></assignmentRule>\n',
        '</listOfRules>\n',
        '<listOfReactions>\n',
        '<reaction id="J" reversible="false">\n',
        '<listOfReactants><speciesReference id="sref" species="A" constant="false"/></listOfReactants>\n',
        '<listOfProducts><speciesReference species="B" stoichiometry="1" constant="true"/></listOfProducts>\n',
        '<listOfModifiers><modifierSpeciesReference species="E"/></listOfModifiers>\n',
        '<kineticLaw><math xmlns="http://www.w3.org/1998/Math/MathML"><apply><times/><ci>k</ci><ci>A</ci><ci>E</ci></apply></math></kineticLaw>\n',
        '</reaction>\n',
        '</listOfReactions>\n',
        '</model>\n</sbml>\n')
    f <- tempfile(fileext = ".xml")
    on.exit(unlink(f), add = TRUE)
    writeLines(xml, f)
    model <- getModel(f)

    st <- getReactionStoichiometry(model)
    expect_identical(st$Species, c("A", "B", "E"))
    expect_identical(st$Role, c("reactant", "product", "modifier"))
    # A's stoichiometry is set by a rule (unset on the reference) -> NA; the
    # modifier never has one -> NA; B is a plain 1.
    expect_identical(st$Stoichiometry, c(NA_real_, 1, NA_real_))
})
