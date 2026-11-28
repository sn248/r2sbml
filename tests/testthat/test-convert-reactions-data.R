# DISCLAIMER: This software is provided "as is", without warranty of any
# kind, express or implied, including but not limited to the warranties of
# merchantability, fitness for a particular purpose and non-infringement. In
# no event shall the authors or copyright holders be liable for any claim,
# damages or other liability, whether in an action of contract, tort or
# otherwise, arising from, out of or in connection with this software or its
# use.

# --- the reactions-as-data format (format = "R-reactions") -------------------
#
# It writes the same deSolve model as format = "R", but keeps the reactions as
# data (r2sbml_reactions + the stoichiometry matrix r2sbml_S) and rebuilds the
# right-hand side from them. The correctness gate is that massBalances()
# returns the SAME derivatives as the "R" format at the same state: identical
# RHS means identical ODE. (Full trajectories are not compared directly because
# a stiff model like sbmlmutlicompartment makes the solver, not the model,
# the source of any difference.)

sourced <- function(f, fmt) {
    code <- tempfile(fileext = ".R")
    on.exit(unlink(code), add = TRUE)
    invisible(capture.output(convertReactions(f, code, format = fmt)))
    e <- new.env()
    suppressWarnings(source(code, local = e))
    e
}

rhs <- function(env, time, states) env$massBalances(time, states, env$parameters)[[1]]

example_file <- function(name) {
    f <- system.file("examples", name, package = "r2sbml")
    if (f == "") f <- file.path("../../inst/examples", name)
    f
}

supported <- c("sbmlsimple", "sbmlmutlicompartment", "sbmlassignmentrules",
               "sbmlboundaryconditions", "sbmlfunctiondefinition",
               "sbmlconversionfactor", "sbmlconversionfactor-alternative",
               "sbmlevent")

test_that("R-reactions gives the same right-hand side as R, for every example", {
    set.seed(7)
    for (nm in supported) {
        f <- example_file(paste0(nm, ".xml"))
        a <- sourced(f, "R")
        b <- sourced(f, "R-reactions")
        expect_identical(names(a$InitialAmounts), names(b$InitialAmounts), info = nm)
        expect_equal(unname(a$InitialAmounts), unname(b$InitialAmounts), info = nm)

        n <- length(a$InitialAmounts)
        for (i in 1:20) {
            st <- stats::setNames(runif(n, 0, 2), names(a$InitialAmounts))
            tm <- runif(1, 0, 5)
            expect_equal(rhs(a, tm, st), rhs(b, tm, st),
                         tolerance = 1e-8, info = paste(nm, i))
        }
    }
})

test_that("a growing-volume model dilutes correctly in the data format", {
    # compartment c = 1 + t (rate rule dc/dt = 1); concentration species A
    # degraded by a reaction. d[A]/dt = -k*A - A/(1+t): the reaction term and
    # the dilution term, which the data writer must assemble from S and the
    # volume rate just as the "R" writer does.
    xml <- paste0(
        '<?xml version="1.0" encoding="UTF-8"?>\n',
        '<sbml xmlns="http://www.sbml.org/sbml/level3/version2/core" level="3" version="2">\n',
        '<model id="grow">\n',
        '<listOfCompartments><compartment id="c" spatialDimensions="3" size="1" constant="false"/></listOfCompartments>\n',
        '<listOfSpecies><species id="A" compartment="c" initialConcentration="2" hasOnlySubstanceUnits="false" boundaryCondition="false" constant="false"/></listOfSpecies>\n',
        '<listOfParameters><parameter id="k" value="0.5" constant="true"/></listOfParameters>\n',
        '<listOfRules><rateRule variable="c"><math xmlns="http://www.w3.org/1998/Math/MathML"><cn>1</cn></math></rateRule></listOfRules>\n',
        '<listOfReactions><reaction id="deg" reversible="false">\n',
        '<listOfReactants><speciesReference species="A" stoichiometry="1" constant="true"/></listOfReactants>\n',
        '<kineticLaw><math xmlns="http://www.w3.org/1998/Math/MathML"><apply><times/><ci>c</ci><ci>k</ci><ci>A</ci></apply></math></kineticLaw>\n',
        '</reaction></listOfReactions>\n',
        '</model>\n</sbml>\n')
    f <- tempfile(fileext = ".xml")
    on.exit(unlink(f), add = TRUE)
    writeLines(xml, f)

    a <- sourced(f, "R")
    b <- sourced(f, "R-reactions")
    set.seed(3)
    for (i in 1:20) {
        st <- stats::setNames(runif(length(a$InitialAmounts), 0.1, 3),
                              names(a$InitialAmounts))
        tm <- runif(1, 0, 4)
        expect_equal(rhs(a, tm, st), rhs(b, tm, st), tolerance = 1e-8)
    }
})

test_that("the reactions and stoichiometry matrix are written as data", {
    e <- sourced(example_file("sbmlsimple.xml"), "R-reactions")
    expect_true(is.list(e$r2sbml_reactions))
    expect_identical(names(e$r2sbml_reactions), c("veq", "vcat"))
    expect_true(is.character(e$r2sbml_reactions$veq$eq))
    expect_true(is.call(e$r2sbml_reactions$veq$rate))        # quote()d expression

    expect_true(is.matrix(e$r2sbml_S))
    expect_identical(rownames(e$r2sbml_S), c("E", "S", "P", "ES"))  # model order
    expect_identical(colnames(e$r2sbml_S), c("veq", "vcat"))
    # veq: E + S -> ES ; vcat: ES -> E + P
    expect_equal(e$r2sbml_S[, "veq"],  c(E = -1, S = -1, P = 0, ES = 1))
    expect_equal(e$r2sbml_S[, "vcat"], c(E = 1, S = 0, P = 1, ES = -1))
})

test_that("the right-hand side is rebuilt from the data after an edit", {
    e <- sourced(example_file("sbmlsimple.xml"), "R-reactions")
    before <- rhs(e, 0, e$InitialAmounts)
    # switch the veq reaction off by editing its rate in the data
    e$r2sbml_reactions$veq$rate <- quote(0)
    after <- rhs(e, 0, e$InitialAmounts)
    expect_false(isTRUE(all.equal(before, after)))   # massBalances read the edit
})

test_that("convertReactions returns NULL invisibly and writes the file", {
    out <- tempfile(fileext = ".R")
    on.exit(unlink(out), add = TRUE)
    expect_invisible(convertReactions(example_file("sbmlsimple.xml"), out,
                                      format = "R-reactions"))
    expect_true(file.exists(out))
    # "deSolve-reactions" is an accepted alias
    expect_invisible(convertReactions(example_file("sbmlsimple.xml"), out,
                                      format = "deSolve-reactions"))
})

test_that("unsupported models are refused with a pointer to format = R", {
    # algebraic rules (a DAE)
    expect_error(
        convertReactions(example_file("sbmlalgebraicrules.xml"),
                         tempfile(fileext = ".R"), format = "R-reactions"),
        "algebraic-rule")
})
