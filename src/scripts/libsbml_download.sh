#! /bin/sh
# DISCLAIMER: This software is provided "as is", without warranty of any
# kind, express or implied, including but not limited to the warranties of
# merchantability, fitness for a particular purpose and non-infringement. In
# no event shall the authors or copyright holders be liable for any claim,
# damages or other liability, whether in an action of contract, tort or
# otherwise, arising from, out of or in connection with this software or its
# use.


RSCRIPT_BIN=$1
LIBSBML_VERSION=5.21.0

## The libsbml source is bundled with the package as libsbml-mod-<version>.tar.gz
## rather than fetched at build time, so installing needs no network access.
## That archive is an official libsbml release stripped of its language
## bindings, documentation, examples and test suites;
## tools/strip_libsbml_tarball.sh regenerates it.  Do not delete it after
## extraction: unlike a downloaded copy, it is part of the package sources.
echo "Extracting bundled libsbml-${LIBSBML_VERSION} source..."
${RSCRIPT_BIN} -e "utils::untar(tarfile = 'libsbml-mod-${LIBSBML_VERSION}.tar.gz')"
if [ $? -ne 0 ]; then
    echo "Could not extract the bundled libsbml tar file"
    exit 1
fi

mv libsbml-${LIBSBML_VERSION} libsbml-src
