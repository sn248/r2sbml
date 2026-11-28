# DISCLAIMER: This software is provided "as is", without warranty of any
# kind, express or implied, including but not limited to the warranties of
# merchantability, fitness for a particular purpose and non-infringement. In
# no event shall the authors or copyright holders be liable for any claim,
# damages or other liability, whether in an action of contract, tort or
# otherwise, arising from, out of or in connection with this software or its
# use.

test_that("Conversion works on SBML test suite cases", {
  # Get all the L3V2 XML files in the test suite
  test_suite_dir <- system.file("examples", package = "r2sbml")
  if (test_suite_dir == "") test_suite_dir <- "../../inst/examples"
  if (dir.exists(test_suite_dir)) {
    xml_files <- list.files(test_suite_dir, pattern = "\\.xml$", full.names = TRUE)

    for (xml_file in xml_files) {
        out_r <- tempfile(fileext = ".R")
        out_mrg <- tempfile(fileext = ".cpp")
        out_rx <- tempfile(fileext = ".R")
        out_m <- tempfile(fileext = ".m")
        out_jl <- tempfile(fileext = ".jl")
        out_ub <- tempfile(fileext = ".txt")

        # Test R/deSolve
        expect_invisible(convertReactions(xml_file, out_r, format = "R"))
        expect_true(file.exists(out_r))

        # Test mrgsolve.  These three targets integrate ODEs only, so a model
        # with algebraic rules warns by design; the warning is asserted in
        # test-convert.R rather than here.
        suppressWarnings(
            expect_invisible(convertReactions(xml_file, out_mrg, format = "mrgsolve")))
        expect_true(file.exists(out_mrg))

        # Test nlmixr2/rxode2
        suppressWarnings(
            expect_invisible(convertReactions(xml_file, out_rx, format = "nlmixr2")))
        expect_true(file.exists(out_rx))

        # Test MATLAB
        expect_invisible(convertReactions(xml_file, out_m, format = "MATLAB"))
        expect_true(file.exists(out_m))

        # Test Julia
        expect_invisible(convertReactions(xml_file, out_jl, format = "Julia"))
        expect_true(file.exists(out_jl))

        # Test ubiquity.  Models using constructs ubiquity cannot express warn
        # by design, as above.
        suppressWarnings(
            expect_invisible(convertReactions(xml_file, out_ub, format = "ubiquity")))
        expect_true(file.exists(out_ub))
    }
  }
})
