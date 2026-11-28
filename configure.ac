# DISCLAIMER: This software is provided "as is", without warranty of any
# kind, express or implied, including but not limited to the warranties of
# merchantability, fitness for a particular purpose and non-infringement. In
# no event shall the authors or copyright holders be liable for any claim,
# damages or other liability, whether in an action of contract, tort or
# otherwise, arising from, out of or in connection with this software or its
# use.

##
##  r2sbml configure.ac
##
##  r2sbml -- R interface to SBML
##
##  Copyright (C) 2020  Satyaprakash Nayak
##
##  r2sbml is free software: you can redistribute it and/or modify
##  it under the terms of the GNU General Public License as published by
##  the Free Software Foundation, either version 2 of the License, or
##  (at your option) any later version.
##
##  r2sbml is distributed in the hope that it will be useful,
##  but WITHOUT ANY WARRANTY; without even the implied warranty of
##  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
##  GNU General Public License for more details.
##
##  You should have received a copy of the GNU General Public License
##  along with r2sbml.  If not, see <http://www.gnu.org/licenses/>.

# require at least autoconf 2.69
AC_PREREQ([2.69])

# Process this file with autoconf to produce a configure script
AC_INIT([r2sbml],[0.2.0.9000])

# Ensure C++ is set up as R expects
: ${R_HOME=`R RHOME`}
if test -z "${R_HOME}"; then
    AC_MSG_ERROR([Could not determine R_HOME.])
fi
CXX=`"${R_HOME}/bin/R" CMD config CXX`
if test -z "${CXX}"; then
    AC_MSG_ERROR([No C++ compiler available])
fi
CXXFLAGS=`"${R_HOME}/bin/R" CMD config CXXFLAGS`
CPPFLAGS=`"${R_HOME}/bin/R" CMD config CPPFLAGS`
AC_LANG(C++)
AC_REQUIRE_CPP
AC_PROG_CXX

## Detect libxml2 include path via pkg-config (needed to compile against
## libsbml headers, which include libxml headers from the install tree)
AC_DEFUN([AC_PROG_PKGCONFIG], [AC_CHECK_PROG(PKGCONFIG,pkg-config,yes)])
AC_PROG_PKGCONFIG

LIBXML2_CPPFLAGS=""
if test x"${PKGCONFIG}" = x"yes"; then
    if pkg-config --exists libxml2; then
        LIBXML2_CPPFLAGS=`pkg-config --cflags libxml2`
    fi
fi
if test -z "${LIBXML2_CPPFLAGS}"; then
    if test -d "/usr/include/libxml2"; then
        LIBXML2_CPPFLAGS="-I/usr/include/libxml2"
    fi
fi

## Always build libsbml from source using cmake
need_to_build="yes"
if test x"${need_to_build}" != x"no"; then
    AC_PATH_PROG(have_cmake, cmake, no)
    # CRAN fix: use POSIX-compliant single = in test; == is a bashism
    if test x"${have_cmake}" = x"no"; then
        . src/scripts/cmake_config.sh
    fi
    tools/cmake_call.sh || AC_MSG_ERROR([Building libsbml failed; see the compiler output above.])
    SBML_ABS_SRC=$(cd src && pwd)
    SBML_INCLUDE="-I${SBML_ABS_SRC}/libsbml-install/include/ ${LIBXML2_CPPFLAGS}"
    ## Link the archive by path, not -L/-l: R puts FLIBS (-L/usr/lib/x86_64-linux-gnu
    ## among others) ahead of PKG_LIBS, so -lsbml-static found a system libsbml5-dev
    ## archive first on CRAN's clang-san check (undefined unzGoToFirstFile).
    SBML_LIBS="${SBML_ABS_SRC}/libsbml-install/lib/libsbml-static.a -lxml2"
fi

# Now substitute these variables in src/Makevars.in to create src/Makevars
AC_SUBST([SBML_INCLUDE],["$SBML_INCLUDE"])
AC_SUBST([SBML_LIBS],["$SBML_LIBS"])

AC_CONFIG_FILES([src/Makevars])
AC_OUTPUT
echo
echo "Final src/Makevars"
cat src/Makevars
