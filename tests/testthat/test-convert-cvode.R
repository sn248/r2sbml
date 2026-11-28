# DISCLAIMER: This software is provided "as is", without warranty of any
# kind, express or implied, including but not limited to the warranties of
# merchantability, fitness for a particular purpose and non-infringement. In
# no event shall the authors or copyright holders be liable for any claim,
# damages or other liability, whether in an action of contract, tort or
# otherwise, arising from, out of or in connection with this software or its
# use.

# --- the sundialr (cvode / ida) format (format = "cvode") --------------------
#
# The cvode output is the deSolve output with a sundialr calling convention: an
# ODE model is solved with cvode() and a DAE model (algebraic rules) with
# ida(). The right-hand side is identical to the "R" format -- the body is the
# same, only the return value (a bare vector, not a list) and the re-attached
# names differ -- so the correctness gate is that massBalances() returns the
# same derivatives/residuals as the "R" format, which it does exactly.

gen <- function(f, fmt) {
    code <- tempfile(fileext = ".R")
    on.exit(unlink(code), add = TRUE)
    invisible(capture.output(convertReactions(f, code, format = fmt)))
    e <- new.env()
    suppressWarnings(source(code, local = e))
    e
}

example_file <- function(name) {
    f <- system.file("examples", name, package = "r2sbml")
    if (f == "") f <- file.path("../../inst/examples", name)
    f
}

ode_examples <- c("sbmlsimple", "sbmlmutlicompartment", "sbmlassignmentrules",
                  "sbmlboundaryconditions", "sbmlfunctiondefinition",
                  "sbmlconversionfactor", "sbmlconversionfactor-alternative",
                  "sbmlevent")

test_that("cvode gives the same right-hand side as R, for ODE and DAE models", {
    skip_if_not_installed("sundialr")
    skip_if_not_installed("deSolve")
    set.seed(11)
    for (nm in c(ode_examples, "sbmlalgebraicrules")) {
        f <- example_file(paste0(nm, ".xml"))
        a <- gen(f, "R")
        b <- gen(f, "cvode")
        dae <- length(formals(a$massBalances)) == 4L
        n <- length(a$InitialAmounts)
        for (i in 1:15) {
            st <- stats::setNames(runif(n, 0, 2), names(a$InitialAmounts))
            tm <- runif(1, 0, 3)
            if (dae) {
                dy <- stats::setNames(runif(n, -1, 1), names(a$InitialAmounts))
                da <- a$massBalances(tm, st, dy, a$parameters)[[1]]
                db <- b$massBalances(tm, st, dy, b$parameters)
            } else {
                da <- a$massBalances(tm, st, a$parameters)[[1]]
                db <- b$massBalances(tm, st, b$parameters)
            }
            expect_equal(da, db, tolerance = 1e-8, info = paste(nm, i))
            expect_false(is.list(db), info = nm)   # bare vector, not a list
        }
    }
})

test_that("an ODE model solves with cvode(), matching deSolve", {
    skip_if_not_installed("sundialr")
    skip_if_not_installed("deSolve")
    f <- example_file("sbmlsimple.xml")
    a <- gen(f, "R")
    b <- gen(f, "cvode")
    t <- seq(0, 1e-3, length.out = 6)
    sa <- deSolve::ode(a$InitialAmounts, t, a$massBalances, a$parameters)
    sb <- sundialr::cvode(t, b$InitialAmounts, b$massBalances, b$parameters,
                          reltolerance = 1e-10, abstolerance = 1e-12)
    expect_equal(unname(sa[, -1]), unname(sb[, -1]), tolerance = 1e-6)
})

test_that("a DAE model solves with ida(), matching daspk", {
    skip_if_not_installed("sundialr")
    skip_if_not_installed("deSolve")
    f <- example_file("sbmlalgebraicrules.xml")
    a <- gen(f, "R")
    b <- gen(f, "cvode")
    expect_identical(length(formals(b$massBalances)), 4L)   # residual form
    expect_false(is.null(b$InitialDerivatives))
    t <- seq(0, 2, length.out = 5)
    sa <- deSolve::daspk(y = a$InitialAmounts, dy = a$InitialDerivatives,
                         times = t, res = a$massBalances, parms = a$parameters)
    sb <- sundialr::ida(t, b$InitialAmounts, b$InitialDerivatives,
                        b$massBalances, b$parameters,
                        reltolerance = 1e-10, abstolerance = 1e-10)
    expect_equal(unname(sa[, -1]), unname(sb[, -1]), tolerance = 1e-4)
})

test_that("convertReactions returns NULL invisibly and writes a sundialr file", {
    out <- tempfile(fileext = ".R")
    on.exit(unlink(out), add = TRUE)
    expect_invisible(convertReactions(example_file("sbmlsimple.xml"), out,
                                      format = "cvode"))
    expect_true(any(grepl("library(sundialr)", readLines(out), fixed = TRUE)))
    # "sundialr" is an accepted alias
    expect_invisible(convertReactions(example_file("sbmlsimple.xml"), out,
                                      format = "sundialr"))
})
