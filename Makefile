SUITE := ghoti.io
PROJECT := regex

BUILD ?= release
# The version of this library. MINOR_VERSION carries the minor and the patch as
# one dotted string; the two are split out below for the places that need three
# separate integers. The major version is what the symbol namespace, the
# install directory, the .pc name and the soname all carry, so that two
# majors can coexist in one process; see include/ghoti.io/regex/libver.h.
MAJOR_VERSION := 0
MINOR_VERSION := 0.0
VERSION_MINOR_ONLY := $(word 1,$(subst ., ,$(MINOR_VERSION)))
VERSION_PATCH_ONLY := $(or $(word 2,$(subst ., ,$(MINOR_VERSION))),0)
# Substituted into the .pc file; an empty Version: field makes every
# pkg-config version constraint fail.
VERSION := $(MAJOR_VERSION).$(MINOR_VERSION)

# Names this build everywhere: the .pc file, the install directory, the soname
# and the symbol token. It defaults to the major version, so an ordinary build
# of 1.x is "-1" and two majors cannot be loaded into one process by mistake.
# Override it for a build that wants its own identity:  make BRANCH=-dev
BRANCH ?= -$(MAJOR_VERSION)

# What the library reports as its version. The branch is appended only when it
# is not the default, so an ordinary build says "1.2.3" and an overridden one
# says "1.2.3-dev". Computed before BUILD=debug rewrites BRANCH below.
ifeq ($(BRANCH),-$(MAJOR_VERSION))
VERSION_STRING := $(VERSION)
else
VERSION_STRING := $(VERSION)$(BRANCH)
endif

# If BUILD is debug, append -debug.
#
# "override" because BRANCH may have come from the command line, and a
# command-line variable otherwise wins over a plain assignment here: without it
# `make BRANCH=-dev BUILD=debug` produced a debug build carrying the release
# token, whose symbols collide with the release build's.
ifeq ($(BUILD),debug)
    override BRANCH := $(BRANCH)-debug
    override VERSION_STRING := $(VERSION_STRING)-debug
    OPT_CFLAGS := -O0
else
    OPT_CFLAGS := -O2
endif

BASE_NAME := lib$(SUITE)-$(PROJECT)$(BRANCH).so
# The symbol namespace token, from BRANCH, so that the token inside every
# exported symbol is the same one that names the .pc file, the install directory
# and the shared library - one token everywhere, because a symbol whose
# namespace disagreed with its .pc name would let a caller link against one
# version's header and bind to another's implementation.
LIBVER_SYMBOL := $(shell echo "ghotiio_$(PROJECT)$(BRANCH)" | sed 's/[.-]/_/g')

BASE_NAME_PREFIX := lib$(SUITE)-$(PROJECT)$(BRANCH)
SO_NAME := $(BASE_NAME).$(MAJOR_VERSION)
STATIC_TARGET := $(BASE_NAME_PREFIX).a
ENV_VARS :=

# PC_INSTALL_PATH names where this project's own .pc file is installed.
# PKG_CONFIG_PATH is the environment's and is never assigned here: make exports
# an inherited variable with whatever value the makefile last gave it, so
# overwriting it handed every sub-make a different PKG_CONFIG_PATH from the
# parent's. The sub-make then derived different flags, found the flag stamp
# changed, and rebuilt everything - which check-rebuild reports as a settled
# tree that will not settle. It showed first under MSYS2, whose login shell
# exports PKG_CONFIG_PATH, and happens on Linux whenever the exported value is
# not exactly the install location. cutil made the same change.
PKG_CONFIG_PATH_ENV := $(PKG_CONFIG_PATH)

# `override` on each of those: BUILD may arrive on the command line, and a
# command-line variable beats a plain makefile assignment, so without it
# `make BUILD=debug` skips the rewrite and builds into ./build/debug --
# outside the platform tree, and a different tree from the one plain `make`
# uses. The platform segment exists to keep linux/mac/win builds apart.

# Detect OS
UNAME_S := $(shell uname -s)

ifeq ($(UNAME_S), Linux)
	OS_NAME := Linux
	LIB_EXTENSION := so
	OS_SPECIFIC_CXX_FLAGS := -shared
	OS_SPECIFIC_LIBRARY_NAME_FLAG := -Wl,-soname,$(SO_NAME)
	TARGET := $(SO_NAME).$(MINOR_VERSION)
	EXE_EXTENSION :=
	# Additional Linux-specific variables
	PC_INSTALL_PATH := /usr/local/share/pkgconfig
	INCLUDE_INSTALL_PATH := /usr/local/include
	LIB_INSTALL_PATH := /usr/local/lib
	PC_INCLUDE_DIR := $(INCLUDE_INSTALL_PATH)/$(SUITE)/$(PROJECT)$(BRANCH)
	PC_LIB_DIR := $(LIB_INSTALL_PATH)/$(SUITE)
	override BUILD := linux/$(BUILD)

else ifeq ($(UNAME_S), Darwin)
	OS_NAME := Mac
	LIB_EXTENSION := dylib
	OS_SPECIFIC_CXX_FLAGS := -shared
	OS_SPECIFIC_LIBRARY_NAME_FLAG := -Wl,-install_name,$(BASE_NAME_PREFIX).dylib
	TARGET := $(BASE_NAME_PREFIX).dylib
	EXE_EXTENSION :=
	# Additional macOS-specific variables
	PC_INSTALL_PATH := /usr/local/share/pkgconfig
	INCLUDE_INSTALL_PATH := /usr/local/include
	LIB_INSTALL_PATH := /usr/local/lib
	PC_INCLUDE_DIR := $(INCLUDE_INSTALL_PATH)/$(SUITE)/$(PROJECT)$(BRANCH)
	PC_LIB_DIR := $(LIB_INSTALL_PATH)/$(SUITE)
	override BUILD := mac/$(BUILD)

else ifeq ($(findstring MINGW32_NT,$(UNAME_S)),MINGW32_NT)  # 32-bit Windows
	OS_NAME := Windows
	LIB_EXTENSION := dll
	OS_SPECIFIC_CXX_FLAGS := -shared
	OS_SPECIFIC_LIBRARY_NAME_FLAG = -Wl,--out-implib,$(APP_DIR)/$(BASE_NAME_PREFIX).dll.a
	TARGET := $(BASE_NAME_PREFIX).dll
	EXE_EXTENSION := .exe
	# Additional Windows-specific variables
	# This is the path to the pkg-config files on MSYS2
	PC_INSTALL_PATH := /mingw32/lib/pkgconfig
	INCLUDE_INSTALL_PATH := /mingw32/include
	LIB_INSTALL_PATH := /mingw32/lib
	BIN_INSTALL_PATH := /mingw32/bin
	# Windows paths for .pc so gcc invoked by mingw can resolve -I/-L (cygpath for MSYS2)
	PC_INCLUDE_DIR = $(shell cygpath -m $(INCLUDE_INSTALL_PATH)/$(SUITE)/$(PROJECT)$(BRANCH))
	PC_LIB_DIR = $(shell cygpath -m $(LIB_INSTALL_PATH)/$(SUITE))
	override BUILD := win32/$(BUILD)

# TODO(windows): the Windows branches in this file were adapted from model's,
# which were adapted from image's, and have never been run, nor has GRX_API's
# dllexport/dllimport switching.
else ifeq ($(findstring MINGW64_NT,$(UNAME_S)),MINGW64_NT)  # 64-bit Windows
	OS_NAME := Windows
	LIB_EXTENSION := dll
	OS_SPECIFIC_CXX_FLAGS := -shared
	OS_SPECIFIC_LIBRARY_NAME_FLAG = -Wl,--out-implib,$(APP_DIR)/$(BASE_NAME_PREFIX).dll.a
	TARGET := $(BASE_NAME_PREFIX).dll
	EXE_EXTENSION := .exe
	# Additional Windows-specific variables
	# This is the path to the pkg-config files on MSYS2
	PC_INSTALL_PATH := /mingw64/lib/pkgconfig
	INCLUDE_INSTALL_PATH := /mingw64/include
	LIB_INSTALL_PATH := /mingw64/lib
	BIN_INSTALL_PATH := /mingw64/bin
	# Windows paths for .pc so gcc invoked by mingw can resolve -I/-L (cygpath for MSYS2)
	PC_INCLUDE_DIR = $(shell cygpath -m $(INCLUDE_INSTALL_PATH)/$(SUITE)/$(PROJECT)$(BRANCH))
	PC_LIB_DIR = $(shell cygpath -m $(LIB_INSTALL_PATH)/$(SUITE))
	override BUILD := win64/$(BUILD)

else
    $(error Unsupported OS: $(UNAME_S))

endif

# ---------------------------------------------------------------------------
# Installation prefix
#
# Defaults to the system location chosen above. Override it to install
# somewhere else - the suite's bootstrap installs every library into a local
# prefix so that each build resolves its dependencies through pkg-config,
# exactly as a consumer would, rather than through a second code path that
# only in-tree builds exercise. pkg-config is the single way a library in
# this suite finds another, and a dependency it cannot find is a hard error
# naming the fix rather than a fallback.
#
#     make install PREFIX=/path/to/prefix
# ---------------------------------------------------------------------------
ifdef PREFIX
INCLUDE_INSTALL_PATH := $(PREFIX)/include
LIB_INSTALL_PATH := $(PREFIX)/lib
BIN_INSTALL_PATH := $(PREFIX)/bin
PC_INSTALL_PATH := $(PREFIX)/share/pkgconfig
ifeq ($(OS_NAME), Windows)
PC_INCLUDE_DIR = $(shell cygpath -m $(INCLUDE_INSTALL_PATH)/$(SUITE)/$(PROJECT)$(BRANCH))
PC_LIB_DIR = $(shell cygpath -m $(LIB_INSTALL_PATH)/$(SUITE))
else
PC_INCLUDE_DIR := $(INCLUDE_INSTALL_PATH)/$(SUITE)/$(PROJECT)$(BRANCH)
PC_LIB_DIR := $(LIB_INSTALL_PATH)/$(SUITE)
endif
# A non-system prefix has no /etc/ld.so.conf.d, and writing to it would need
# root anyway. Everything built here carries an rpath to the prefix instead.
LDCONF_INSTALL_PATH :=
endif

# Dependencies are looked up along the inherited PKG_CONFIG_PATH as well as the
# install location chosen above, so that exporting PKG_CONFIG_PATH works as the
# errors below say it does. The inherited value comes first: it is an explicit
# request for this build, where the install location may be only a default.
PKG_CONFIG_LOOKUP_PATH := $(if $(PKG_CONFIG_PATH_ENV),$(PKG_CONFIG_PATH_ENV):)$(PC_INSTALL_PATH)


CXX := g++
# The C++ side is the tests and the two link steps, and it does *not* follow
# OPT_CFLAGS: it stays at -O1 whatever BUILD says. That is deliberate only in
# the sense that it is not this library's call - every library in the suite
# compiles its C++ tests at a fixed -O1, so `make BUILD=debug` gives a
# steppable library and tests that are still optimised. Left as it is, and
# written down, rather than settled here alone.
CXXFLAGS := -pedantic-errors -Wall -Wextra -Werror -Wno-error=unused-function -Wfatal-errors -std=c++20 -O1 -g $(EXTRA_CXXFLAGS)
CC := cc
# $(OPT_CFLAGS), set beside the BUILD=debug rename above: -O2 for a release
# build and -O0 for a debug one. It is set there rather than here because
# `BUILD` still holds the caller's raw value at that point; by this line the
# platform prefix has been added and it reads `linux/debug`, so a test for
# `debug` here would be false.
#
# It used also to be true that a command-line `BUILD` escaped that prefix
# entirely, because a plain assignment loses to a command-line variable. The
# four platform assignments carry `override` now, so `make BUILD=release` and
# a bare `make` are the same tree - they were not, and that is worth knowing
# when reading anything in this file written before that change.
#
# This was a literal -O0 for both builds until 2026-09-23, and nobody chose
# it: early repos in this suite were written when the production build doubled
# as the debugging build, and newer ones copied what already existed. The
# release build was therefore unoptimised and the debug build was correct by
# accident. Measured cost of the -O0: 2.32x-2.53x on tools/bench, median
# 2.38x, over regex's own code - the timed loop allocates nothing, so no part
# of that figure is cutil's.
#
# Strict aliasing, in two halves, because they travel to different places.
#
# This is the one undefined-behaviour class in the suite with no runtime gate
# at all, so `make test-asan` and every fuzzer are blind to it however they
# are compiled. Measured here rather than assumed, with a program that writes
# 7 through an int32_t *, writes 1.0f through a float * aliasing the same
# object, and reads the int back:
#
#   -O0, no sanitizers                        prints 1065353216
#   -O2, no sanitizers                        prints 7
#   -O1 and -O2, ASan+UBSan, gcc and clang    prints 7, exits 0, says nothing
#
# So the optimiser's answer already differs from the unoptimised one - the
# violation is live at the level this library ships at - and four sanitizer
# runs report no error at all. text measured the same blindness against
# checks its sanitizers DO catch (heap-use-after-free, stack overflow, signed
# overflow, float-cast overflow, all caught at -O1 and -O2), which is what
# makes it a gap in the instrument rather than a quiet run.
#
# A static warning is therefore the only instrument there is, and it is
# partial: it does not follow a violation laundered through a function
# boundary, and no level catches punning through a void *.
#
# The ASSUME half names the optimiser assumption. It belongs in every tree
# that compiles the library, including the ones where it is already on,
# because the default differs by compiler and optimisation level and appeared
# on no command line. Measured here by diffing emitted code against
# -fno-strict-aliasing for a minimal pair, not read off a manual page:
#
#              -O0   -O1   -O2
#   gcc 14.2   off   off   ON
#   clang 19.1 off   ON    ON
#
# So the assumption this library ships under is one gcc picked at -O2 and
# nobody wrote down, and the fuzz tree's clang had it from -O1 for a
# different reason. Naming it changes nothing here today:
# compiling all 38 library TUs with and without it, at -O2 and at -O0,
# with -g0 so that the flag string in DW_AT_producer cannot masquerade as
# codegen, gives 38 identical objects at both levels. At -O2 because the flag
# was already on; at -O0 because -O0 does no alias-based optimisation to
# change. So this is a statement of intent that the -O0 debug build compiles
# under the same assumption as the shipped one, not a change to either.
ALIASING_ASSUME_CFLAGS := -fstrict-aliasing
#
# The WARN half is the guard, and its LEVEL is named because -Wall already
# sets one. `gcc -Q --help=warnings -Wall` reports -Wstrict-aliasing=3, and
# level 3 is silent on shapes level 1 rejects - so -Wall at -O2 gives
# -fstrict-aliasing the optimisation with no warning behind it: the
# assumption armed and the guard absent. That was this library's state until
# now.
#
# Precedence is not positional against -Wall. An explicit level beats -Wall's
# implicit 3 from either side, so where $(ALIASING_CFLAGS) sits in the line
# does not matter; "last one wins" holds only between two EXPLICIT levels.
# The disarm vector is therefore a later explicit level, and CFLAGS ends with
# $(EXTRA_CFLAGS): `make EXTRA_CFLAGS=-Wstrict-aliasing=3` builds at level 3
# with every flag still present and every sentence here still true.
# check-aliasing catches exactly that, because it compiles its control with
# the real $(CFLAGS) and so sees the resolved level rather than the spelling.
#
# Level 1 rather than 3 costs this library nothing: all 38 TUs compile clean
# at level 1 under -Werror, measured, 0 diagnostics. That is a property of
# the code rather than a general truth. Measured next door for contrast:
# libs/ctang's 61 source TUs give 588 diagnostics across 47 of them at the
# same level, every one a downcast to a struct's initial member that C17
# 6.7.2.1p15 makes well defined. Where that is the architecture this gate
# cannot be coverage, only a statement that gcc's level 1 still works.
ALIASING_WARN_CFLAGS := -Wstrict-aliasing=1
ALIASING_CFLAGS := $(ALIASING_ASSUME_CFLAGS) $(ALIASING_WARN_CFLAGS)
CFLAGS := -pedantic-errors -Wall -Wextra -Werror -Wno-error=unused-function -Wfatal-errors -std=c17 $(OPT_CFLAGS) $(ALIASING_CFLAGS) -g $(EXTRA_CFLAGS)
# Library-specific compile flags (export symbols on Windows, PIC on Linux)
# GRX_BUILD enables DLL export on Windows (checked by GRX_API macro)
# GRX_TEST_BUILD enables export of internal functions for testing (checked by GRX_INTERNAL_API macro)
# No -DGRX_TEST_BUILD: the shipped library exports its public API and nothing
# else. Tests reach the internals by linking the static archive, which a static
# link can do even for hidden symbols.
ifeq ($(OS_NAME), Windows)
# Everything built here but the library itself links the static archive, so
# the headers must not say dllimport to it: an archive has no __imp_ thunks.
# The library's own objects also get GRX_BUILD, which the header tests first.
# See GRX_API in macros.h.
CFLAGS += -DGRX_STATIC
CXXFLAGS += -DGRX_STATIC
endif
# Large files on a 32-bit build: without this glibc's off_t and ino_t are 32
# bits wide, and readdir() fails with EOVERFLOW on a directory whose entries
# carry 64-bit cookies. On a 64-bit build it changes nothing.
CFLAGS += -D_FILE_OFFSET_BITS=64
CXXFLAGS += -D_FILE_OFFSET_BITS=64

# The s390x ABI gives every frame a 160-byte register save area, which the
# matcher pays at each level of assertion nesting and which alone put it over
# its stack budget. A packed stack keeps only what is used, and calls to and
# from code built without it are unaffected while no back chain is read.
ifneq ($(findstring s390x,$(shell $(CC) -dumpmachine)),)
CFLAGS += -mpacked-stack
endif

LIB_CFLAGS := $(CFLAGS) -fvisibility=hidden -DGRX_BUILD $(EXTRA_CFLAGS)
LDFLAGS := -L /usr/lib -lstdc++ -lm $(EXTRA_LDFLAGS)
ifdef PREFIX
# So that a library, a test or an example finds its Ghoti.io dependencies in the
# prefix at run time without LD_LIBRARY_PATH.
LDFLAGS += -Wl,-rpath,$(LIB_INSTALL_PATH)/$(SUITE)
ifeq ($(OS_NAME), Windows)
# Windows has no rpath: a program finds its DLLs through PATH. Putting the
# prefix's bin/ on it for everything make runs is the equivalent, so that a
# test, a tool or a Python oracle driving one finds cutil without the caller
# arranging it. Without this they die before main() with 0xC0000135.
export PATH := $(BIN_INSTALL_PATH):$(PATH)
endif
endif

BUILD_DIR := ./build/$(BUILD)
OBJ_DIR := $(BUILD_DIR)/objects
FLAGS_STAMP := $(OBJ_DIR)/.flags
GEN_DIR := $(BUILD_DIR)/generated
APP_DIR := $(BUILD_DIR)/apps


# Add OS-specific flags
ifeq ($(UNAME_S), Linux)
	LIB_CFLAGS += -fPIC

else ifeq ($(UNAME_S), Darwin)

else ifeq ($(findstring MINGW32_NT,$(UNAME_S)),MINGW32_NT)  # 32-bit Windows

else ifeq ($(findstring MINGW64_NT,$(UNAME_S)),MINGW64_NT)  # 64-bit Windows

else
	$(error Unsupported OS: $(UNAME_S))

endif

# The standard include directories for the project.
INCLUDE := -I include/ -I $(GEN_DIR)/

# Goals that compile and link nothing.  A missing sibling library must not stop
# them: `make docs` needs doxygen and the tracked sources, not cutil, and it
# was failing at parse time - before doxygen was ever reached - on any machine
# where the suite is not installed.  Every other goal still gets the hard
# error below, which is the point of having no fallback.
DEPLESS_GOALS := docs docs-pdf clean fuzz-clean cloc help
ifeq ($(filter-out $(DEPLESS_GOALS),$(or $(MAKECMDGOALS),all)),)
SKIP_DEP_CHECK := 1
endif

# ghoti.io-cutil, for the allocator vtable, and - once the parser exists - the
# growable array and the overflow-checked size math. Prefer pkg-config; fall back to a sibling
# checkout. The name must carry $(BRANCH): cutil installs its .pc as
# ghoti.io-cutil-dev.pc, so asking for "ghoti.io-cutil" never matches.
CUTIL_PC ?= ghoti.io-cutil$(BRANCH)
CUTIL_CFLAGS := $(shell PKG_CONFIG_PATH=$(PKG_CONFIG_LOOKUP_PATH) pkg-config --cflags $(CUTIL_PC) 2>/dev/null)
CUTIL_LIBS := $(shell PKG_CONFIG_PATH=$(PKG_CONFIG_LOOKUP_PATH) pkg-config --libs $(CUTIL_PC) 2>/dev/null)
# Use the sibling path when pkg-config failed (empty) or returned an
# unsubstituted placeholder from the .pc template.
ifeq ($(strip $(CUTIL_CFLAGS)),)
ifndef SKIP_DEP_CHECK
$(error ghoti.io-cutil was not found by pkg-config. Build and install that library, then pass the same PREFIX to this make - or point PKG_CONFIG_PATH at the directory holding its .pc file. There is deliberately no sibling-checkout fallback: a second resolution path that only in-tree builds exercise is one that silently rots.)
endif
endif
INCLUDE += $(CUTIL_CFLAGS)

# ghoti.io-unicode, for the Unicode Character Database and the algorithms
# over it: `\p{...}`, `\N{...}`, `\b{...}`, `(*sr:...)` and case folding all
# read it. Required, exactly as cutil is, and for the same reason - a
# dependency that can be absent is a feature that can silently vanish.
#
# This library generated its own tables until 2026-09-25 and `text` generated
# a second set and `ctang` linked ICU for a third. One Unicode, one UCD pin:
# tools/unicode/UCD_VERSION and unicode's tools/ucd/UCD_VERSION must agree.
UNICODE_PC ?= ghoti.io-unicode$(BRANCH)
UNICODE_CFLAGS := $(shell PKG_CONFIG_PATH=$(PKG_CONFIG_LOOKUP_PATH) pkg-config --cflags $(UNICODE_PC) 2>/dev/null)
UNICODE_LIBS := $(shell PKG_CONFIG_PATH=$(PKG_CONFIG_LOOKUP_PATH) pkg-config --libs $(UNICODE_PC) 2>/dev/null)
ifeq ($(strip $(UNICODE_CFLAGS)),)
ifndef SKIP_DEP_CHECK
$(error ghoti.io-unicode was not found by pkg-config. Build and install that library, then pass the same PREFIX to this make, then pass the same PREFIX here - or point PKG_CONFIG_PATH at the directory holding its .pc file. There is deliberately no sibling-checkout fallback: a second resolution path that only in-tree builds exercise is one that silently rots.)
endif
endif
INCLUDE += $(UNICODE_CFLAGS)

# ghoti.io-text, for WP-11's JSON Schema seam. Nothing that ships links it:
# it is needed by examples/json_schema_provider.c, which is the adapter, and
# by tools/jsonschema, which runs JSON-Schema-Test-Suite through that
# adapter.
#
# So `make all` and `make install` do not need it, and `make examples`
# without it builds the rest and names the one it left out. `make test` does
# need it, because check-json-schema-suite is one of TEST_GATES and a gate
# that can decline to run is not a gate - this seam went unverified for as
# long as it did precisely because its absence printed "skipped" and exited
# 0. `text` stays an optional dependency of this library and that is not in
# tension with the gate: installing it is one thing, testing through it is
# another.
TEXT_PC ?= ghoti.io-text$(BRANCH)
TEXT_CFLAGS := $(shell PKG_CONFIG_PATH=$(PKG_CONFIG_LOOKUP_PATH) pkg-config --cflags $(TEXT_PC) 2>/dev/null)
TEXT_LIBS := $(shell PKG_CONFIG_PATH=$(PKG_CONFIG_LOOKUP_PATH) pkg-config --libs $(TEXT_PC) 2>/dev/null)
HAVE_TEXT := $(if $(strip $(TEXT_LIBS)),1,)

# Automatically collect all .c source files under the src directory.
SOURCES := $(shell find src -type f -name '*.c')

# Convert each source file path to an object file path.
LIBOBJECTS := $(patsubst src/%.c,$(OBJ_DIR)/%.o,$(SOURCES))

TESTFLAGS := `PKG_CONFIG_PATH=$(PKG_CONFIG_LOOKUP_PATH) pkg-config --libs --cflags gtest` -pthread

# The checks `make test` runs besides the tests themselves. Named in a
# variable so that a build which cannot satisfy them can clear it: the
# coverage target does, because --coverage links the gcov runtime, whose
# mangle_path check-symbols is right to reject in a shipping library and
# wrong to reject in an instrumented one. Spelled as text's TEST_GATES is.
#
# check-engine-equivalence is here rather than only in check-oracles because
# it is not an oracle check. It compares this library against itself - the
# same rows through every engine that can run them - which is design.md
# section 9 invariant 2, and nothing else enforces it. It was reachable only
# through check-oracles, a target a routine build does not type, which is the
# shape of hole a gate goes unnoticed in. It needs python3 and this library's
# own driver, no reference implementation, and costs about a second and a
# half.
# check-json-schema-suite is here for the same reason: it is the only thing
# that asks whether WP-11's seam is right - this library's matcher driving
# `text`'s JSON Schema engine over the corpus every other implementation is
# measured with - and it was reachable only by typing its name. Both of its
# preconditions are hard failures rather than skips, and the runner is given
# the count it must reach, because all three of "text is not installed", "the
# suite was never fetched" and "the corpus is there but answered nothing"
# used to exit 0.
# check-aliasing is here because strict aliasing is the one undefined-
# behaviour class nothing else in this library can see: the sanitizers do
# not detect it at any optimisation level, so `make test-asan` and the
# fuzzers are not covering it and never were. The static warning is the
# only instrument, it now rides every C compile line, and this gate is what
# says it is still armed. It costs one -fsyntax-only invocation.
# Spelled as two variables so that dropping one gate is a thing you can say
# on a command line. `TEST_GATES='$$(filter-out <gate>,$$(TEST_GATES))'` is
# not: a command-line assignment is recursively expanded, so a TEST_GATES
# that names itself is a recursion error rather than a subtraction.
#
# `test-asan` is in the list and is not spelled `check-`, which is the point:
# it is the whole suite again under ASan and UBSan, and it was reachable only
# by typing its name. That is how it came to be unbuildable for a day - four
# link lines missed $(UNICODE_LIBS) when the dependency landed, and nothing
# said so, because a target `make test` does not reach fails silently for as
# long as nobody types it. A sanitizer gate outside the default run is a gate
# nobody runs.
#
# The cost, measured on 2026-09-26 at -j8 rather than guessed, because "it
# roughly doubles the run" was the standing reason for leaving it out:
#
#   make test  before   cold 24s, warm  7s
#   make test-asan alone cold 55s, warm 23s
#   make test  after     cold 78s, warm 32s
#
# The third line is measured too, not added up from the first two. So the
# feared 2x is real - it is nearer 3x - and 78 seconds is what it buys heap,
# leak and UB coverage over 51 suites and 45,904 conformance vectors with
# (37,396 when the figure was taken; the Python and Vim corpora landed since,
# and re-deriving a count beside a timing is cheaper than wondering).
# The ratio was the reason to leave it out and the absolute figure is why
# that reason does not hold.
ALL_TEST_GATES := check-symbols check-layering check-aliasing check-oracle-exclusions \
	check-oracle-driver-results \
	check-unicode-tables check-dump-names check-readme-example \
	check-diagnostics check-engine-equivalence check-json-schema-suite \
	check-tables check-status-line check-corpus-seeds check-makefile-hash \
	check-generated-header-deps \
	check-java-syntax-diff check-java-match-diff check-java-search-diff check-java-replace-diff check-java-split-diff \
	check-oracle-env check-unicode-agreement check-scan-portable test-asan \
	check-programs check-layout-page check-work-packages check-citations check-sanitizer-build
TEST_GATES ?= $(ALL_TEST_GATES)

# What a gate that IS a python3 script does when there is no python3.
#
# It used to print "<gate>: skipped" and exit 0, in seven places. That is the
# failure check-json-schema-suite already names in its own recipe: a gate
# without its precondition is not running weaker, it is not running at all,
# and a green `make test` that means "seven gates never executed" is worse
# than a red one, because nothing in the output says so. None of the seven is
# an oracle differential - every one needs only the interpreter, and the
# scripts are milliseconds - so "the reference engine might be absent" is not
# the trade here.
#
# The opt-out is per-gate and goes in the command line rather than in a
# boolean, which is what ALL_TEST_GATES/TEST_GATES are spelled as two
# variables for: the machine without python3 can still run the suite, but the
# choice to drop a gate is visible in what was typed rather than buried in
# the output of a run that looked like it passed.
#
# Used as the first command of a recipe, so $@ is the gate being guarded.
# The `#` in the banner is escaped as `\#`: this is a variable assignment,
# where make lexes `#` as the start of a comment and silently truncates the
# rest of the value. The identical text is safe in a recipe line, which is
# where it lived before, so moving it here changed how it was read.
# What the sanitizer gate does when the runtime is not there.
#
# `$(CC) -print-file-name=libasan.so` answers with the bare name when it
# cannot find the file, so LD_PRELOAD gets `libasan.so`, every sanitized
# binary refuses to start, and 32 suites fail at once for a reason that reads
# as a broken machine rather than as a missing package. That was survivable
# while `test-asan` was typed by hand and is not now that it is in every
# `make test`, so the condition is tested rather than discovered.
#
# `command -v $(CC)` is not the question and neither is "does the flag
# exist": the question is whether the file the compiler names is a file. A
# guard that answered the easier question would exit 0 on exactly the machine
# this is for.
REQUIRE_ASAN_RUNTIME = if [ ! -f "$(ASAN_RUNTIME)" ]; then \
		printf "\033[0;31m\n\#\#\# $@: the ASan runtime is missing \#\#\#\033[0m\n" >&2; \
		printf "\n%s -print-file-name=libasan.so answered:\n\n  %s\n\n" \
			"$(CC)" "$(ASAN_RUNTIME)" >&2; \
		printf "which is not a file, so the compiler could not find it. Every\n" >&2; \
		printf "sanitized binary would refuse to start and all 32 suites would\n" >&2; \
		printf "fail at once, which reads as a broken machine.\n\n" >&2; \
		printf "Install the sanitizer runtime for this compiler (libasan on\n" >&2; \
		printf "Debian), or drop the gate for the run so that the choice is\n" >&2; \
		printf "visible in the command rather than in the output:\n\n" >&2; \
		printf "  make test TEST_GATES='\$$(filter-out test-asan,\$$(ALL_TEST_GATES))'\n\n" >&2; \
		exit 1; \
	fi

REQUIRE_PYTHON3 = if ! command -v python3 >/dev/null 2>&1; then \
		printf "\033[0;31m\n\#\#\# $@: python3 is missing \#\#\#\033[0m\n" >&2; \
		printf "\nThis gate is a python3 script. Without an interpreter it does\n" >&2; \
		printf "not check less - it checks nothing, and used to say so only by\n" >&2; \
		printf "printing \"skipped\" and exiting 0.\n\n" >&2; \
		printf "If this machine genuinely has no python3, drop the gate for the\n" >&2; \
		printf "run, so that the choice is visible in the command rather than in\n" >&2; \
		printf "the output of one that looked like it passed:\n\n" >&2; \
		printf "  make test TEST_GATES='\$$(filter-out $@,\$$(ALL_TEST_GATES))'\n\n" >&2; \
		exit 1; \
	fi

# Every target that runs the suites carries them - `test`, `test-quiet`,
# `test-valgrind`, `test-valgrind-quiet` - because a gate that hangs off one
# spelling of "run the tests" is a gate for whoever types that spelling. It
# was on `test` alone, and `test-quiet` is the readable one; `image` had the
# same hole and this is that fix swept here. `test-debug` and
# `test-valgrind-debug` re-enter through those, so they inherit it.
#
# The relation runs one way for two of them, deliberately: `test-asan` and
# `coverage` build a *different* library - the sanitizer runtime and gcov's
# `mangle_path` are symbols check-symbols is right to reject in a shipping
# library and wrong to reject there - so neither carries the gates. coverage
# clears TEST_GATES on its sub-make; test-asan simply does not name them.
#
# `test-asan` is now itself one of the gates, which is not a contradiction:
# the gates do not apply *to* it, and it applies to everything that runs the
# suites. It has no TEST_GATES prerequisite, so there is no cycle.

# How much of the pattern space `make check-oracle-syntax` walks. The default
# is a few seconds; a soak before a milestone raises the count and varies the
# seed (documentation/testing.md).
ORACLE_SEED ?= 1
ORACLE_COUNT ?= 120000
# The `v`-class diff makes sixteen match rows per accepted class, so its count
# is its own.
ORACLE_VSET_COUNT ?= 20000
ORACLE_PATTERNS ?= 600

# Valgrind flags (exclude "still reachable" as it's not a leak)
VALGRIND_FLAGS := --leak-check=full --show-leak-kinds=definite,indirect,possible --track-origins=yes --error-exitcode=1

####################################################################
# Test discovery
####################################################################

# Shared test code that is not itself a test: the helper, and the conformance
# vector reader, which every conformance binary links and which has its own
# tests rather than being trusted.
# The exclusion is by *basename*, because `filter-out` allows one `%` per
# pattern and `%/test_%.cpp` has two - make reads the second one literally and
# the filter silently matches nothing, which linked every conformance test
# into every other one.
TEST_HELPER_CANDIDATES := $(wildcard tests/test_helpers.cpp) \
	$(wildcard tests/conformance/*.cpp)
TEST_HELPER_SRC := $(foreach candidate,$(TEST_HELPER_CANDIDATES),\
	$(if $(filter test_%,$(notdir $(candidate))),,$(candidate)))
TEST_HELPER_OBJ := $(patsubst tests/%.cpp,$(OBJ_DIR)/tests/%.o,$(TEST_HELPER_SRC))

# The static archive, not -l: a static link resolves hidden symbols, so the
# tests can exercise internals the shared library does not export.
# --whole-archive because anything registering itself from a constructor is
# otherwise dropped - a plain archive link only pulls in object files that
# something references by name.
REGEXLIBRARY := -Wl,--whole-archive $(APP_DIR)/$(STATIC_TARGET) -Wl,--no-whole-archive $(CUTIL_LIBS) $(UNICODE_LIBS)

# Discover test sources and compute an executable name for each, as
# "path|name" pairs. test_foo.cpp -> testFoo.
TEST_PAIRS := $(shell find tests -type f -name 'test_*.cpp' 2>/dev/null | sort | grep -v test_helpers | while read f; do \
	echo "$$f|$$(basename "$$f" .cpp | sed 's/test_/test/; s/^test\([a-z]\)/test\U\1/')"; done)
TEST_SOURCES := $(foreach pair,$(TEST_PAIRS),$(word 1,$(subst |, ,$(pair))))
TEST_NAMES := $(foreach pair,$(TEST_PAIRS),$(word 2,$(subst |, ,$(pair))))
TEST_EXECUTABLES := $(addprefix $(APP_DIR)/,$(addsuffix $(EXE_EXTENSION),$(TEST_NAMES)))

# Automatically collect all example .c files. The one that links `text` is
# held out of the glob and added back only when pkg-config found it, so that
# `make examples` on a machine without `text` builds the rest instead of
# stopping at the first missing header.
TEXT_EXAMPLE_SOURCES := examples/json_schema_provider.c
EXAMPLE_SOURCES := $(filter-out $(TEXT_EXAMPLE_SOURCES),\
	$(shell find examples -type f -name '*.c' 2>/dev/null))
EXAMPLES := $(patsubst examples/%.c,$(APP_DIR)/examples/%$(EXE_EXTENSION),$(EXAMPLE_SOURCES))
ifdef HAVE_TEXT
EXAMPLES += $(patsubst examples/%.c,$(APP_DIR)/examples/%$(EXE_EXTENSION),$(TEXT_EXAMPLE_SOURCES))
endif

# The musl oracle. Its two translation units are fetched rather than
# committed, so it is not in TOOL_SOURCES and is built only when they are
# there - `tools/corpus/fetch.sh musl`. tools/corpus/VERSIONS says what a
# second POSIX implementation is for and what this hosted build of it can be
# asked; the ref is read from the same file so there is one place to raise.
MUSL_REF := $(shell awk '$$1 == "musl" { print $$2; exit }' tools/corpus/VERSIONS)
MUSL_SRC := third_party/musl/$(MUSL_REF)/src/regex
MUSL_UNITS := $(MUSL_SRC)/regcomp.c $(MUSL_SRC)/regexec.c $(MUSL_SRC)/tre-mem.c
# Strict ISO C, because under a GNU dialect glibc's <limits.h> would define
# RE_DUP_MAX as 0x7fff over musl's 255; tools/oracle/musl-include/regex.h
# refuses to compile without it rather than let that pass silently. -w
# because this is somebody else's code and its warnings are not ours to fix.
# The renames keep musl's entry points from colliding with glibc's, and the
# two limits are musl's own, from its include/limits.h.
MUSL_CFLAGS := -std=c11 -O2 -w -Itools/oracle/musl-include \
	-Dhidden='__attribute__((__visibility__("hidden")))' \
	-DCHARCLASS_NAME_MAX=14 -DRE_DUP_MAX=255 \
	-Dregcomp=musl_regcomp -Dregexec=musl_regexec -Dregfree=musl_regfree

# pcre2 is not built here at all any more, and three workarounds went with it.
#
# Debian ships libpcre2-8.so.0 without the -dev package, so reaching pcre2 on
# this machine used to need: a `pcre2.h` manufactured out of the pinned
# release's `pcre2.h.in` by substituting four version macros; an
# `ldconfig -p` scrape with a multiarch wildcard behind it, because the `.so`
# symlink `-l` wants belongs to that same -dev package; and a `vectors-pcre`
# that skipped for want of `pcre2test`. All three were this laptop's shape
# written into the build.
#
# tools/oracle/pcre2_match.c is now compiled *inside* the pinned image, at run
# time, against that image's own libpcre2-dev - so the header is upstream's,
# the link is `-lpcre2-8`, and pcre2test is present. See
# tools/oracle/pcre2_runner.py and tools/oracle/containers/pcre2/Dockerfile.
#
# PCRE2_REF stays because the *corpus* pin is still read here.
PCRE2_REF := $(shell awk '$$1 == "pcre2" { print $$2; exit }' tools/corpus/VERSIONS)
PCRE2_SRC := third_party/pcre2/$(PCRE2_REF)

# The oracle drivers: this library wrapped so that a conformance harness can
# ask it the same question it asks a reference implementation. Built on
# demand rather than by `all`, because they are development tools and are not
# installed.
# The three oracle drivers are excluded: each is compiled *inside* the image
# that pins its reference (tools/oracle/{pcre2,posix}_runner.py), because an
# oracle answers for somebody else's implementation and must not be able to
# reach this one. posix_match.c was the one that fell through to the generic
# rule below and so linked $(REGEXLIBRARY) - 29 grx_* symbols and 2.7 MB,
# against 16 KB and none when built the way its two siblings already were.
#
# tools/bench is excluded too, and was not: regex_bench.c matches neither of
# the two patsubst rules below, so it stayed in $(TOOLS) as its own source
# path - a prerequisite that every oracle gate carried and that was satisfied
# by the source file already being there, so `make tools` built no benchmark
# and said nothing. It has three rules of its own under `bench`, one per
# library it is timed against, and two of those link somebody else's regex.
# Found by check-programs, whose denominator is this list.
TOOL_SOURCES := $(shell find tools -type f -name '*.c' -not -path 'tools/jsonschema/*' \
	-not -path 'tools/bench/*' \
	-not -name 'musl_match.c' -not -name 'pcre2_match.c' \
	-not -name 'pcre2_classes.c' \
	-not -name 'posix_match.c' 2>/dev/null)
TOOLS := $(patsubst tools/%.c,$(APP_DIR)/tools/%$(EXE_EXTENSION),$(notdir $(TOOL_SOURCES)))
TOOLS := $(patsubst tools/oracle/%.c,$(APP_DIR)/tools/%$(EXE_EXTENSION),$(TOOL_SOURCES))
TOOLS := $(patsubst tools/limits/%.c,$(APP_DIR)/tools/%$(EXE_EXTENSION),$(TOOLS))
# The JSON Schema suite runner links `text`, so it joins the list only when
# pkg-config found it.
JSONSCHEMA_TOOL_SOURCES := $(shell find tools/jsonschema -type f -name '*.c' 2>/dev/null)
ifdef HAVE_TEXT
TOOLS += $(patsubst tools/jsonschema/%.c,$(APP_DIR)/tools/%$(EXE_EXTENSION),$(JSONSCHEMA_TOOL_SOURCES))
endif

# Test-only versions of the actual drivers, with a portable compile-entry
# fault fixture. These are not tools and are never installed.
ORACLE_RESULT_TESTS := $(APP_DIR)/tests/oracle_result_match$(EXE_EXTENSION) \
	$(APP_DIR)/tests/oracle_result_replace$(EXE_EXTENSION)

# Where the test fixtures live. Tests run from build/.../apps, so the path is
# baked in at compile time.
REGEX_ROOT := $(CURDIR)
TEST_DATA := $(CURDIR)/tests/data

all: $(APP_DIR)/$(TARGET) $(APP_DIR)/$(STATIC_TARGET) ## Build shared + static libraries

####################################################################
# Dependency Inclusion
####################################################################

TEST_DEPFILES := $(foreach pair,$(TEST_PAIRS),$(OBJ_DIR)/tests/$(basename $(notdir $(word 1,$(subst |, ,$(pair))))).d)
DEPFILES := $(LIBOBJECTS:.o=.d) $(TEST_HELPER_OBJ:.o=.d) $(TEST_DEPFILES) \
	$(addsuffix .d,$(ORACLE_RESULT_TESTS))
-include $(DEPFILES)

# The sanitizer and fuzz trees get theirs at the end of this file, where the
# variables naming their object directories have been defined. They were
# getting none at all, which meant a header change did not rebuild them and
# `make test-asan` reported on whatever had been compiled last.

####################################################################
# Object Files
####################################################################

####################################################################
# Generated version header
####################################################################

LIBVER_GEN := $(GEN_DIR)/ghoti.io/$(PROJECT)/libver_gen.h

# libver_gen.h is regenerated on every build and rewritten only when its content
# changes, so a variable given on the command line - make MAJOR_VERSION=2, or
# make BRANCH=-dev - takes effect. Keying the rule on the Makefile's timestamp
# alone left the previous token and version baked into the build, and nothing
# said so.
.PHONY: force-libver
force-libver:

$(LIBVER_GEN): force-libver
	@if [ -z "$(LIBVER_SYMBOL)" ]; then \
		printf "### LIBVER_SYMBOL is empty ###\n" >&2; \
		printf "Every exported symbol would lose its version namespace.\n" >&2; \
		exit 1; \
	fi
	@mkdir -p $(@D)
	@printf '%s\n' \
		'// Generated by the Makefile from MAJOR_VERSION and MINOR_VERSION.' \
		'// Do not edit: the version token here must match the .pc name, the' \
		'// install directory and the soname.' \
		'#ifndef GHOTI_IO_GRX_LIBVER_GEN_H' \
		'#define GHOTI_IO_GRX_LIBVER_GEN_H' \
		'' \
		'/** The symbol namespace for this build, from the Makefile'"'"'s BRANCH. */' \
		'#define GHOTIIO_REGEX_NAME $(LIBVER_SYMBOL)' \
		'' \
		'/** Human-readable version of this build. */' \
		'#define GHOTIIO_REGEX_VERSION "$(VERSION_STRING)"' \
		'' \
		'/** The same version as three integers. */' \
		'#define GHOTIIO_REGEX_VERSION_MAJOR $(MAJOR_VERSION)' \
		'#define GHOTIIO_REGEX_VERSION_MINOR $(VERSION_MINOR_ONLY)' \
		'#define GHOTIIO_REGEX_VERSION_PATCH $(VERSION_PATCH_ONLY)' \
		'' \
		'#endif // GHOTI_IO_GRX_LIBVER_GEN_H' > $@.tmp
	@if cmp -s $@.tmp $@; then rm -f $@.tmp; else mv $@.tmp $@; fi

# `Makefile` is a prerequisite of every object rule in this file, all nine of
# them. make does not record the flags an object was built with, so editing
# CFLAGS or CXXFLAGS otherwise recompiles nothing and the next link mixes
# objects from two flag sets - which looks exactly like a successful build.
#
# All nine or none. Covering only the `src/%.c` rules would leave a CXXFLAGS
# edit rebuilding the library and not the tests, so the suite would run C++
# objects from the old flags against a library from the new ones. A partial
# rebuild is indistinguishable from a complete one, which makes it worse
# than no coverage at all. The invariant, which is worth re-running after
# any rule is added:
#
#     grep -cE '^\$\([A-Z_]*DIR\)[^:]*%\.[o]:' Makefile           # rules
#     grep -cE '^\$\([A-Z_]*DIR\)[^:]*%\.[o]:.*Makefile' Makefile # covered
#
# What it does *not* cover is a flag given on the command line -
# `make EXTRA_CFLAGS=-O3` changes no file's timestamp, so nothing rebuilds.
# That half has no structural fix and needs a BUILD tree of its own; see the
# note above the `bench` target.
$(OBJ_DIR)/%.o: src/%.c $(FLAGS_STAMP) | $(LIBVER_GEN)
	@printf "\n### Compiling $@ ###\n"
	@mkdir -p $(@D)
	$(CC) $(LIB_CFLAGS) $(INCLUDE) -c $< -MMD -MP -MF $(@:.o=.d) -o $@

####################################################################
# Shared Library
####################################################################

$(APP_DIR)/$(TARGET): $(LIBOBJECTS)
	@printf "\n### Compiling Regex Library ###\n"
	@mkdir -p $(@D)
	$(CXX) $(CXXFLAGS) -shared -o $@ $^ $(LDFLAGS) $(CUTIL_LIBS) $(UNICODE_LIBS) $(OS_SPECIFIC_LIBRARY_NAME_FLAG)

ifeq ($(OS_NAME), Linux)
	@ln -f -s $(TARGET) $(APP_DIR)/$(SO_NAME)
	@ln -f -s $(SO_NAME) $(APP_DIR)/$(BASE_NAME)
endif

####################################################################
# Static Library
####################################################################

$(APP_DIR)/$(STATIC_TARGET): $(LIBOBJECTS)
	@printf "\n### Archiving Static Regex Library ###\n"
	@mkdir -p $(@D)
	@rm -f $@
	ar rcs $@ $^

####################################################################
# Unit Tests
####################################################################

ifneq ($(TEST_HELPER_SRC),)
$(TEST_HELPER_OBJ): $(TEST_HELPER_SRC)
	@printf "\n### Compiling Test Helper ###\n"
	@mkdir -p $(@D)
	$(CXX) $(CXXFLAGS) $(INCLUDE) -c $< -MMD -MP -MF $(@:.o=.d) -o $@
endif

# Test sources live in tests/ and tests/unit/; the object name comes from the
# basename either way, so the executable name matches.
$(OBJ_DIR)/tests/%.o: tests/%.cpp $(FLAGS_STAMP) | $(LIBVER_GEN)
	@printf "\n### Compiling Test: $* ###\n"
	@mkdir -p $(@D)
	$(CXX) $(CXXFLAGS) $(INCLUDE) -Itests -DGRX_TEST_DATA=\"$(TEST_DATA)\" -DGRX_REPO_ROOT=\"$(REGEX_ROOT)\" -c $< -MMD -MP -MF $(@:.o=.d) -o $@

$(OBJ_DIR)/tests/%.o: tests/conformance/%.cpp $(FLAGS_STAMP) | $(LIBVER_GEN)
	@printf "\n### Compiling Test: $* ###\n"
	@mkdir -p $(@D)
	$(CXX) $(CXXFLAGS) $(INCLUDE) -Itests -DGRX_TEST_DATA=\"$(TEST_DATA)\" -DGRX_REPO_ROOT=\"$(REGEX_ROOT)\" -c $< -MMD -MP -MF $(@:.o=.d) -o $@

$(OBJ_DIR)/tests/%.o: tests/unit/%.cpp $(FLAGS_STAMP) | $(LIBVER_GEN)
	@printf "\n### Compiling Test: $* ###\n"
	@mkdir -p $(@D)
	$(CXX) $(CXXFLAGS) $(INCLUDE) -Itests -DGRX_TEST_DATA=\"$(TEST_DATA)\" -DGRX_REPO_ROOT=\"$(REGEX_ROOT)\" -c $< -MMD -MP -MF $(@:.o=.d) -o $@

# Build rule for one test executable. $1 = source path, $2 = executable name.
# Tests compile to .o first and link separately, so a library change relinks
# without recompiling every test.
#
# The prerequisite is the static archive, because that is what the link line
# uses. Naming the shared library here instead - which is what this rule was
# copied from - makes `make test` fail on a clean tree, since nothing in that
# chain builds the archive, and makes a parallel build race when something
# does.
define test-executable-rule
TEST_OBJ_$1 := $(OBJ_DIR)/tests/$(basename $(notdir $1)).o

$(APP_DIR)/$2$(EXE_EXTENSION): $$(TEST_OBJ_$1) $(TEST_HELPER_OBJ) \
		$(APP_DIR)/$(STATIC_TARGET) | $(APP_DIR)/$(TARGET)
	@printf "\n### Linking Test: $2 ###\n"
	@mkdir -p $$(@D)
	$(CXX) $(CXXFLAGS) -o $$@ $$(TEST_OBJ_$1) $(TEST_HELPER_OBJ) $(LDFLAGS) $(REGEXLIBRARY) $(CUTIL_LIBS) $(TESTFLAGS)
endef

$(foreach pair,$(TEST_PAIRS),\
	$(eval $(call test-executable-rule,$(word 1,$(subst |, ,$(pair))),$(word 2,$(subst |, ,$(pair))))))

####################################################################
# Examples
####################################################################

# Links the archive, so it depends on the archive; see test-executable-rule.
$(APP_DIR)/examples/%$(EXE_EXTENSION): examples/%.c $(APP_DIR)/$(STATIC_TARGET) \
		| $(APP_DIR)/$(TARGET)
	@printf "\n### Compiling Example: $* ###\n"
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $(INCLUDE) -o $@ $< $(LDFLAGS) $(REGEXLIBRARY) $(CUTIL_LIBS)

$(APP_DIR)/tools/%$(EXE_EXTENSION): tools/oracle/%.c $(APP_DIR)/$(STATIC_TARGET) \
		| $(APP_DIR)/$(TARGET)
	@printf "\n### Compiling Tool: $* ###\n"
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $(INCLUDE) -o $@ $< $(LDFLAGS) $(REGEXLIBRARY) $(CUTIL_LIBS)

# Include the real driver through the fixture; no GNU --wrap requirement.
$(APP_DIR)/tests/oracle_result_match$(EXE_EXTENSION): \
		tests/oracle/driver_compile_result.c tools/oracle/grx_match.c \
		tools/oracle/grx_flags.h $(APP_DIR)/$(STATIC_TARGET) $(FLAGS_STAMP) \
		| $(APP_DIR)/$(TARGET)
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $(INCLUDE) -MMD -MP -MF $@.d -o $@ $< $(LDFLAGS) $(REGEXLIBRARY) $(CUTIL_LIBS)

$(APP_DIR)/tests/oracle_result_replace$(EXE_EXTENSION): \
		tests/oracle/driver_compile_result.c tools/oracle/grx_replace.c \
		tools/oracle/grx_flags.h $(APP_DIR)/$(STATIC_TARGET) $(FLAGS_STAMP) \
		| $(APP_DIR)/$(TARGET)
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $(INCLUDE) -DGRX_ORACLE_REPLACE_DRIVER=1 -MMD -MP -MF $@.d -o $@ $< $(LDFLAGS) $(REGEXLIBRARY) $(CUTIL_LIBS)

$(APP_DIR)/tools/%$(EXE_EXTENSION): tools/limits/%.c $(APP_DIR)/$(STATIC_TARGET) \
		| $(APP_DIR)/$(TARGET)
	@printf "\n### Compiling Tool: $* ###\n"
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $(INCLUDE) -o $@ $< $(LDFLAGS) $(REGEXLIBRARY) $(CUTIL_LIBS)

# The two targets that link `text`. Specific rules, so they take precedence
# over the pattern rules above and add the flags pkg-config gave for it.
$(APP_DIR)/examples/json_schema_provider$(EXE_EXTENSION): \
		examples/json_schema_provider.c $(APP_DIR)/$(STATIC_TARGET) \
		| $(APP_DIR)/$(TARGET)
	@printf "\n### Compiling Example: json_schema_provider ###\n"
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $(INCLUDE) $(TEXT_CFLAGS) -o $@ $< $(LDFLAGS) \
		$(REGEXLIBRARY) $(CUTIL_LIBS) $(TEXT_LIBS)

$(APP_DIR)/tools/%$(EXE_EXTENSION): tools/jsonschema/%.c \
		$(APP_DIR)/$(STATIC_TARGET) | $(APP_DIR)/$(TARGET)
	@printf "\n### Compiling Tool: $* ###\n"
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $(INCLUDE) $(TEXT_CFLAGS) -o $@ $< $(LDFLAGS) \
		$(REGEXLIBRARY) $(CUTIL_LIBS) $(TEXT_LIBS)

####################################################################
# Commands
####################################################################

# General commands
.PHONY: check-oracle-soak
.PHONY: check-oracle-dotnet check-oracle-dotnet-driver check-oracle-dotnet-probe check-dotnet-syntax-diff check-dotnet-match-diff check-dotnet-replace-diff check-dotnet-split-diff check-dotnet-flags-diff check-dotnet-search-diff check-dotnet-coverage check-dotnet-names-diff check-dotnet-wtf8-diff
.PHONY: check-oracle-java check-java-jdk-corpus check-java-syntax-diff check-java-match-diff check-java-search-diff check-java-replace-diff check-java-split-diff check-oracle-java-properties
.PHONY: check-oracle-exclusions clean cloc docs docs-pdf examples tools coverage check-layout-page check-work-packages check-citations check-symbols check-layering check-aliasing check-diagnostics check-unicode-tables check-unicode-agreement check-dump-names check-readme-example check-tables check-status-line check-corpus-seeds check-makefile-hash check-generated-header-deps check-oracle-env check-oracle-ecmascript-gaps check-oracle-units check-oracle-syntax check-oracle-vset check-oracle-match check-oracle-soak check-engine-equivalence check-oracle-perl check-oracle-vim check-oracle-linear check-oracle-perl-syntax check-oracle-script-runs check-doc-claims check-wide-classes check-oracle-newlines check-oracle-replace check-oracle-split check-oracle-window check-oracle-iterate check-sanitizer-build \
	check-programs \
	check-oracle-properties check-oracle-numeric-properties \
	check-oracle-folds check-oracle-backref-folds check-oracle-literal-folds check-oracle-caseless-properties \
	check-vim-widths check-vim-classes check-vim-sets \
	check-oracle-string-properties check-oracle-posix check-oracle-sed \
	check-oracle-exclusions check-oracle-determinism \
	check-oracles oracle-version oracle-images oracle-clean \
	check-limits check-json-schema-suite vectors vectors-ecmascript \
	vectors-pcre vectors-perl vectors-posix vectors-python vectors-vim vectors-java \
	vectors-linear
# Release build commands
.PHONY: all install test test-quiet test-asan test-valgrind test-valgrind-quiet test-watch uninstall watch
# Debug build commands
.PHONY: all-debug install-debug test-debug test-valgrind-debug test-watch-debug uninstall-debug watch-debug
# Fuzz commands
.PHONY: fuzz fuzz-long fuzz-clean

watch: ## Watch the file directory for changes and compile the target
	@while true; do \
		make --no-print-directory all; \
		printf "\033[0;32m\n"; \
		printf "#########################\n"; \
		printf "# Waiting for changes.. #\n"; \
		printf "#########################\n"; \
		printf "\033[0m\n"; \
		inotifywait -qr -e modify -e create -e delete -e move src include tests Makefile --exclude '/\.'; \
		done

test-watch: ## Watch the file directory for changes and run the unit tests
	@while true; do \
		make --no-print-directory all; \
		make --no-print-directory test; \
		printf "\033[0;32m\n"; \
		printf "#########################\n"; \
		printf "# Waiting for changes.. #\n"; \
		printf "#########################\n"; \
		printf "\033[0m\n"; \
		inotifywait -qr -e modify -e create -e delete -e move src include tests Makefile --exclude '/\.'; \
		done

tools: ## Build the oracle drivers used by the conformance harnesses
tools: $(APP_DIR)/$(TARGET) $(TOOLS)
	@printf "\nOracle drivers are in: $(APP_DIR)/tools/\n"

BENCH_DIR := $(APP_DIR)/bench
ifneq ($(wildcard $(MUSL_SRC)/regcomp.c),)
BENCH_MUSL_BIN := $(BENCH_DIR)/musl
$(BENCH_DIR)/musl: tools/bench/regex_bench.c $(MUSL_UNITS)
	@printf "\n### Compiling Benchmark: musl ###\n"
	@mkdir -p $(BENCH_DIR)
	$(CC) $(MUSL_CFLAGS) -DBENCH_MUSL -o $@ $< $(MUSL_UNITS)
else
BENCH_MUSL_BIN :=
endif

BENCH_BINS := $(BENCH_DIR)/ours $(BENCH_DIR)/glibc

bench: ## Time this library against glibc and musl on the same workload
# A number about this library needs something beside it, and the one this
# replaced was whole-process wall clock over a CLI run - so start-up, stdin
# and compiling a thousand patterns were all in the denominator, and it read
# as a statement about matching. This compiles once and times the searches.
#
# Built at whatever CFLAGS say, which today is -O0 for the C sources, so the
# absolute figures are not this library's and only the ratios are worth
# reading. For what an optimised build does, build into a directory of its
# own rather than over the release one:
#
#     make bench BUILD=o3 EXTRA_CFLAGS=-O3 CUTIL_PC=ghoti.io-cutil-0
#
# BUILD, because make does not track the flags an object was built with: -O3
# objects left in the release tree are invisible to a later `make test`,
# which will link them and report on a library nobody asked for. CUTIL_PC,
# because a non-default BUILD renames the .pc this looks for.
bench: $(BENCH_BINS) $(BENCH_MUSL_BIN)
	@printf "\n"
	@for load in a p n; do \
		$(BENCH_DIR)/ours 400 $$load posix-ere; \
		$(BENCH_DIR)/ours 400 $$load gnu-ere; \
		$(BENCH_DIR)/ours 400 $$load ecmascript; \
		$(BENCH_DIR)/ours 400 $$load ecmascript-latin1; \
		$(BENCH_DIR)/ours 400 $$load ecmascript-utf16; \
		$(BENCH_DIR)/glibc 400 $$load; \
		if [ -x $(BENCH_DIR)/musl ]; then \
			$(BENCH_DIR)/musl 400 $$load; \
		fi; \
		printf "\n"; \
	done

$(BENCH_DIR)/ours: tools/bench/regex_bench.c $(APP_DIR)/$(STATIC_TARGET)
	@printf "\n### Compiling Benchmark: ours ###\n"
	@mkdir -p $(BENCH_DIR)
	$(CC) $(CFLAGS) -DBENCH_OURS $(INCLUDE) -o $@ $< $(LDFLAGS) $(REGEXLIBRARY)

$(BENCH_DIR)/glibc: tools/bench/regex_bench.c
	@printf "\n### Compiling Benchmark: glibc ###\n"
	@mkdir -p $(BENCH_DIR)
	$(CC) $(CFLAGS) -DBENCH_GLIBC -o $@ $<


####################################################################
# Oracles: how a reference is reached, and which one
####################################################################
#
# Every differential here used to reach for
# whatever this machine had installed, guarded by `command -v`, and exited 0
# when it found nothing - thirty-two sites across twenty-nine targets, so a
# machine without perl got the same green as one that compared 177,580 rows.
# `command -v vim` also answers the wrong question: it says whether something
# called vim is on PATH, not whether the vim about to answer will read UTF-8
# as written, and that cost 1,855 wrong rows.
#
# The references now run in images pinned in tools/oracle/containers/IMAGES,
# and every gate goes through tools/oracle/oracle_run.py, which resolves the
# reference and asks its version *before* the gate runs and prints what
# answered on the line above the gate's numbers.
#
# ORACLE_MODE decides where a reference runs.
#
#   container  (default) the pinned image
#   host                 this machine's own tools, printed as `host, unpinned`
#                        and with the pin it is not named beside it
#
# There is deliberately no fallback between the two. A gate that quietly drops
# from the pinned reference to whatever is installed prints the same green
# line for a weaker claim, which is the failure this whole directory exists to
# prevent.
#
# ORACLE_REQUIRED is the fail-closed half, and it defaults to 1 here rather
# than to 0 as it does in `chron`. None of these gates is in `make test`, so
# `make check-oracle-perl` is a command somebody typed on purpose. Softening
# it is one word:
#
#   make check-oracles ORACLE_REQUIRED=0    decline loudly, exit 0
#   make check-oracles ORACLE_MODE=host     this machine's tools, unpinned
ORACLE_MODE ?= container
ORACLE_REQUIRED ?= 1
GHOTI_CONTAINER_ENGINE ?= docker
ORACLE_ENV := GHOTI_ORACLE_MODE=$(ORACLE_MODE) \
	GHOTI_ORACLE_REQUIRED=$(ORACLE_REQUIRED) \
	GHOTI_CONTAINER_ENGINE=$(GHOTI_CONTAINER_ENGINE)

# $(call) splits its arguments on commas in the raw text, so a gate naming two
# references spells the separator this way: $(call run-oracle,node$(comma)perl,...)
comma := ,

define run-oracle
	@$(ORACLE_ENV) python3 tools/oracle/oracle_run.py $(1) -- $(2)
endef

oracle-version: ## Resolve every pin and print which reference would answer
oracle-version:
	@$(ORACLE_ENV) python3 tools/oracle/oracle_env.py

# The naming convention:
#
#   ghoti-<library>-oracle-<reference>:<version>   a library's oracle images
#   ghoti-<purpose>:<base-or-version>              suite-wide toolchains
#
# Derived from $(PROJECT) rather than written out, so that the tag a build
# applies and the prefix `oracle-clean` removes cannot drift apart. This
# machine also carries home-assistant, espressif/idf, node-red and mosquitto
# images; the prefix is how a reader of `docker images` tells which ones the
# libraries put there, and more importantly which ones are not theirs.
ORACLE_IMAGE_PREFIX := ghoti-$(PROJECT)-oracle-

oracle-images: ## Build the oracle images that are built here rather than pulled
# Two of the references have no official image. The tag comes out of IMAGES
# rather than being repeated here, so the thing built and the thing looked for
# cannot drift.
#
# The prefix is enforced where a violation is *created*. An image named
# outside it is one `oracle-clean` would silently decline to remove, so the
# two constraints have to agree or the cleanup quietly does nothing.
# The set comes from the directories that exist rather than from a list here,
# so that adding a reference is adding a directory and an IMAGES line and
# nothing else - a list in two places is a list that will disagree with
# itself.
#
# The tag is found by the *image name* rather than by the pin name, because
# the two are not one-to-one: `containers/posix/` builds one image that four
# pins name - glibc, musl, sed and grep - which is `compress`'s shape and for
# its reason, that they are four faces of one Debian userland. Keying on the
# pin name looked right while every directory happened to have a pin of the
# same name, and failed the moment one did not.
oracle-images:
	@for dir in tools/oracle/containers/*/; do \
		[ -d "$$dir" ] || continue; \
		name=$$(basename "$$dir"); \
		tag=$$(awk -F'\t' -v want="$(ORACLE_IMAGE_PREFIX)$$name:" \
			'$$0 !~ /^#/ && index($$2, want) {print $$2; exit}' \
			tools/oracle/containers/IMAGES); \
		if [ -z "$$tag" ]; then \
			stray=$$(awk -F'\t' -v n="$$name" \
				'$$0 !~ /^#/ && $$1 == n {print $$2; exit}' \
				tools/oracle/containers/IMAGES); \
			if [ -n "$$stray" ]; then \
				printf "\033[0;31m### oracle-images: %s is outside the prefix ###\033[0m\n" "$$stray" >&2; \
				printf "\nIMAGES names it %s, which does not carry the\n" "$$stray" >&2; \
				printf "convention's prefix %s. A library\n" "$(ORACLE_IMAGE_PREFIX)" >&2; \
				printf "that names its image outside the prefix is one\n" >&2; \
				printf "oracle-clean will decline to remove, so this is refused\n" >&2; \
				printf "here rather than discovered later by a cleanup that\n" >&2; \
				printf "does nothing.\n\n" >&2; \
			else \
				printf "\033[0;31m### oracle-images: no pin names %s%s ###\033[0m\n" "$(ORACLE_IMAGE_PREFIX)" "$$name" >&2; \
				printf "\ntools/oracle/containers/%s/ builds an image no line of\n" "$$name" >&2; \
				printf "IMAGES refers to, so nothing would ever run it. Add the\n" >&2; \
				printf "reference there, or delete the directory.\n\n" >&2; \
			fi; \
			exit 1; \
		fi; \
		printf "\n### Building the %s oracle image ###\n" "$$name"; \
		$(GHOTI_CONTAINER_ENGINE) build -t "$$tag" "$$dir" || exit 1; \
	done

# Only this library's own built-here images, and the guard enforces the
# prefix rather than trusting the pattern: ORACLE_CLEAN_MATCH exists so a test
# can *narrow* the selection, and widening it reaches nothing because the
# recipe greps the convention's prefix regardless.
ORACLE_CLEAN_MATCH ?= $(ORACLE_IMAGE_PREFIX)
oracle-clean: ## Remove the oracle images built here for this library
oracle-clean:
	@found=$$($(GHOTI_CONTAINER_ENGINE) images --format '{{.Repository}}:{{.Tag}}' 2>/dev/null \
		| grep -F '$(ORACLE_CLEAN_MATCH)' \
		| grep -E '^(localhost/)?$(ORACLE_IMAGE_PREFIX)' || true); \
	if [ -z "$$found" ]; then \
		printf "No %s* images are present.\n" "$(ORACLE_IMAGE_PREFIX)"; \
	else \
		for image in $$found; do \
			printf "  removing %s\n" "$$image"; \
			$(GHOTI_CONTAINER_ENGINE) rmi "$$image" >/dev/null || exit 1; \
		done; \
	fi; \
	printf "\nThe stock images are left, deliberately: they are pinned by\n"; \
	printf "digest in tools/oracle/containers/IMAGES, that digest is the whole\n"; \
	printf "guarantee, and another project on this machine may be pinned to the\n"; \
	printf "same bytes. Rebuild what this removed with \"make oracle-images\".\n"

check-oracles: ## Run every differential check against the reference implementation
check-oracles: check-oracle-ecmascript-gaps check-oracle-units check-oracle-syntax check-oracle-vset check-oracle-match check-oracle-properties \
	check-oracle-numeric-properties check-oracle-string-properties \
	check-oracle-folds check-oracle-backref-folds check-oracle-literal-folds check-oracle-caseless-properties \
	check-vim-widths check-vim-classes check-vim-sets \
	check-oracle-posix check-oracle-submatch \
	check-oracle-perl check-oracle-perl-syntax check-oracle-python \
	check-oracle-vim check-oracle-linear \
	check-oracle-script-runs check-doc-claims check-wide-classes \
	check-oracle-newlines check-oracle-callouts \
	check-oracle-sed \
	check-oracle-replace check-oracle-split check-oracle-window check-oracle-iterate \
	check-oracle-java \
	check-oracle-dotnet \
	check-java-search-diff \
	check-oracle-java-properties \
	check-oracle-exclusions check-oracle-determinism \
	check-oracle-iregexp \
	check-engine-equivalence

check-oracle-soak: ## Run the generating differentials over many seeds
# `make check-oracles` asks each generating differential one seed's worth of
# questions, which is what keeps it a few seconds. The seed is fixed, so
# every run asks the *same* questions: a pattern shape the generator can
# reach but seed 1 never spells is a shape the gate never sees.
#
# That is not hypothetical. Twenty seeds, run once by hand, turned up four
# things seed 1 does not reach - a defect of this library's (a subroutine
# call into a lookbehind's group), a defect of glibc's, a classification the
# Vim replacement gate was missing, and an exclusion in the iteration gate
# that could not recognise its own case. This target is the shell loop that
# found them, so that "a soak before a milestone" is a command rather than
# something to reconstruct.
#
#   make check-oracle-soak SOAK_SEEDS=50
#
# The thirteen generating differentials, which are the ones a seed means
# anything to. `submatch_diff`, `newline_diff`, `callout_diff`, `sed_diff`
# and `perl_syntax_diff` put a fixed list of cases and answer the same
# question every time, so a seed would be a flag they ignore.
#
# Three of them are run in a second loop because they take no `--patterns`:
# `syntax_diff` generates its own count, `units_diff` counts rows, and
# `script_run_diff` generates subjects rather than patterns. That is the whole
# reason the first and last were missing from this list, which is the same
# hole one level down - the list was written from what the first loop could
# spell, and a tool left out of a soak is a tool that only ever answers
# seed 1. `syntax_diff` is
# ten seconds a seed and `script_run_diff` is a third of one.
SOAK_SEEDS ?= 20
SOAK_FROM ?= 1

check-oracle-soak: $(TOOLS)
	@$(REQUIRE_PYTHON3); \
	status=0; \
	out=$$(mktemp); \
	last=$$(( $(SOAK_FROM) + $(SOAK_SEEDS) - 1 )); \
	for seed in $$(seq $(SOAK_FROM) $$last); do \
		for tool in match_diff perl_diff python_diff posix_diff \
				iterate_diff replace_diff split_diff window_diff \
				engine_diff; do \
			if ! python3 tools/oracle/$$tool.py --seed $$seed \
					--patterns $(ORACLE_PATTERNS) > $$out 2>&1; then \
				printf "\033[0;31m### %s disagreed at seed %d ###\033[0m\n" \
					"$$tool" "$$seed" >&2; \
				cat $$out >&2; \
				status=1; \
			fi; \
		done; \
		for syntax in vim-backtrack vim-nfa; do \
			if ! python3 tools/oracle/vim_diff.py --syntax $$syntax --strict \
					--seed $$seed --patterns $(ORACLE_PATTERNS) > $$out 2>&1; then \
				printf "\033[0;31m### %s disagreed at seed %d ###\033[0m\n" \
					"$$syntax" "$$seed" >&2; \
				cat $$out >&2; \
				status=1; \
			fi; \
		done; \
		for tool in syntax_diff script_run_diff units_diff; do \
			if ! python3 tools/oracle/$$tool.py --seed $$seed \
					> $$out 2>&1; then \
				printf "\033[0;31m### %s disagreed at seed %d ###\033[0m\n" \
					"$$tool" "$$seed" >&2; \
				cat $$out >&2; \
				status=1; \
			fi; \
		done; \
	done; \
	rm -f $$out; \
	if [ $$status -eq 0 ]; then \
		printf "The generating differentials agree over %d seeds.\n" \
			"$(SOAK_SEEDS)"; \
	fi; \
	exit $$status

check-oracle-ecmascript-gaps: ## Ask V8, JavaScriptCore and SpiderMonkey for every gap row's required answer
# Needs no build: it reads tests/data/ecmascript_gaps/gaps.tsv and asks the
# references. testEcmascript_gaps, in `make test`, is the half that asks this
# library.
check-oracle-ecmascript-gaps:
	$(call run-oracle,node$(comma)jsc$(comma)spidermonkey,python3 tools/oracle/ecmascript_gap_diff.py)

# Rows and not patterns: each has a pattern of its own, and three engines answer
# sixty thousand of them in a few seconds.
UNITS_ROWS ?= 60000
check-oracle-units: ## Compare run.h with V8, JavaScriptCore and SpiderMonkey in code units
check-oracle-units: $(APP_DIR)/tools/grx_units$(EXE_EXTENSION)
	@$(REQUIRE_PYTHON3)
	$(call run-oracle,node$(comma)jsc$(comma)spidermonkey,python3 tools/oracle/units_diff.py \
		--seed $(ORACLE_SEED) --rows $(UNITS_ROWS) \
		--driver $(APP_DIR)/tools/grx_units$(EXE_EXTENSION))

check-oracle-properties: ## Compare every Unicode property table against the reference
check-oracle-properties: $(TOOLS)
	@$(REQUIRE_PYTHON3)
	$(call run-oracle,node,python3 tools/oracle/property_diff.py \
		--driver $(APP_DIR)/tools/grx_properties$(EXE_EXTENSION))

check-oracle-folds: ## Compare the case-fold orbits against perl
check-oracle-folds: $(TOOLS)
	@$(REQUIRE_PYTHON3)
	$(call run-oracle,perl,python3 tools/oracle/fold_diff.py \
		--driver $(APP_DIR)/tools/grx_folds$(EXE_EXTENSION))

check-oracle-backref-folds: ## Compare what a caseless backreference relates
check-oracle-backref-folds: $(TOOLS)
	@$(REQUIRE_PYTHON3)
	$(call run-oracle,node$(comma)perl$(comma)python$(comma)pcre2$(comma)glibc,python3 tools/oracle/backref_fold_diff.py \
		--driver $(APP_DIR)/tools/grx_match$(EXE_EXTENSION))

check-oracle-literal-folds: ## Compare each dialect's whole caseless relation
# Every cased character against every other, as a literal, a literal in a run,
# a class, a range, a negated class and a backreference, against the reference
# of each dialect. Minutes, mostly Vim's.
check-oracle-literal-folds: $(TOOLS)
	@$(REQUIRE_PYTHON3)
	$(call run-oracle,node$(comma)perl$(comma)python$(comma)pcre2$(comma)glibc$(comma)java25$(comma)dotnet$(comma)vim$(comma)go$(comma)rust,python3 tools/oracle/literal_fold_diff.py \
		--driver $(APP_DIR)/tools/grx_match$(EXE_EXTENSION) \
		--orbits $(APP_DIR)/tools/grx_folds$(EXE_EXTENSION))

check-oracle-caseless-properties: ## Compare Java's and .NET's caseless properties
# Every property either dialect can name, with and without the caseless flag,
# over every scalar value. Several minutes, nearly all of them this library's.
check-oracle-caseless-properties: $(APP_DIR)/tools/grx_properties$(EXE_EXTENSION)
	@$(REQUIRE_PYTHON3)
	$(call run-oracle,java25$(comma)java27$(comma)dotnet,python3 tools/oracle/caseless_property_diff.py \
		--driver $(APP_DIR)/tools/grx_properties$(EXE_EXTENSION))

check-oracle-numeric-properties: ## Compare the Numeric_Value tables against perl
check-oracle-numeric-properties: $(TOOLS)
	@$(REQUIRE_PYTHON3)
	$(call run-oracle,perl,python3 tools/oracle/numeric_property_diff.py \
		--driver $(APP_DIR)/tools/grx_properties$(EXE_EXTENSION))

check-oracle-perl: ## Compare the Perl-family front ends against perl and pcre2
# WP-20's missing half. The rates were measured against two imported corpora;
# this generates the patterns instead, which is what found `(?^i:...)`
# dropping the letter after the reset, a backreference to a duplicated name
# resolving to a group that was never set, and perl's rule for quantifying a
# control verb.
check-oracle-perl: $(TOOLS)
	@$(REQUIRE_PYTHON3)
	$(call run-oracle,perl$(comma)pcre2,python3 tools/oracle/perl_diff.py \
		--seed $(ORACLE_SEED) --patterns $(ORACLE_PATTERNS))

check-oracle-perl-syntax: ## Ask perl and this library whether each Perl-family construct compiles
# A list rather than a generator, and that is the point: perl_diff.py
# generates from the grammar *this library* implements, so a construct this
# library has and perl has not is never generated as a disagreement. Four
# families were accepted here and "not recognized" in perl until this
# existed, each of them silently.
check-oracle-perl-syntax: $(TOOLS)
	@$(REQUIRE_PYTHON3)
	$(call run-oracle,perl,python3 tools/oracle/perl_syntax_diff.py)

check-oracle-script-runs: ## Compare `(*script_run:...)` against pcre2 and perl
# A table rule needs a table of cases: every pair and triple over an
# alphabet chosen to hit each clause of UTS #39 section 5.1, plus random
# longer strings. Both references must agree before either decides, which
# is what turned pcre2 10.46's Han defect from a disagreement into a
# finding - pcre2 accepts the three-way mixture its own manual names as
# not a script run, and perl refuses it.
check-oracle-script-runs: $(TOOLS)
	@$(REQUIRE_PYTHON3)
	$(call run-oracle,perl$(comma)pcre2,python3 tools/oracle/script_run_diff.py \
		--seed $(ORACLE_SEED))

check-wide-classes: ## Sweep every POSIX class and `\w` against perl and pcre2
# A table rule is not tested by examples, and these fourteen were swept by hand
# once - on 2026-09-24, which found three of them wrong by 7,766, 164 and 236
# code points, none of it visible from the conformance corpus. This is that
# sweep as a gate.
#
# It also re-takes the figures dialects.md section 5.9 quotes for how far the
# two references are apart, which were measured against perl 5.40.1 over an
# intersection that release defined and which that page itself says to re-take
# before quoting. Each dialect is held to *its own* reference, which is the
# assertion the shared figures cannot make: the two disagree about `\w` and
# `[[:graph:]]`, and this library carries that as a profile axis.
#
# 1,112,065 code points x 15 classes x three implementations, so it is slower
# than the other gates and is not in `make test`.
check-wide-classes: $(TOOLS)
	@$(REQUIRE_PYTHON3)
	$(call run-oracle,perl$(comma)pcre2,python3 tools/oracle/wide_class_diff.py \
		--driver $(APP_DIR)/tools/grx_classes$(EXE_EXTENSION))

check-doc-claims: ## Re-ask the references every hand-probed claim the docs state
# The claims a generator cannot make. Most of what dialects.md says about a
# reference is asserted by a differential; a handful are sentences probed once
# by hand and written down with the version they were taken against, and those
# had no gate at all. Seven of them still named perl 5.40.1 a day after the
# pin moved to 5.44.0 and the only reason nobody was misled is that all seven
# happened to carry.
#
# Needs no build of ours: every claim here is a claim about a reference, and
# where a sentence also states this library's answer that half has a unit test.
check-doc-claims:
	@$(REQUIRE_PYTHON3)
	$(call run-oracle,perl$(comma)pcre2$(comma)node$(comma)dotnet,python3 tools/oracle/doc_claims_diff.py)

check-oracle-newlines: ## Compare PCRE2's newline conventions against pcre2
# Six conventions, each deciding four things at once - what `.` refuses,
# where `^` and `$` hold, where they hold *between* the two characters of a
# CR LF pair, and where an unanchored search may begin. pcre2 alone
# decides: Perl has no newline conventions, so there is no second opinion
# and none is pretended.
check-oracle-newlines: $(TOOLS)
	@$(REQUIRE_PYTHON3)
	$(call run-oracle,pcre2,python3 tools/oracle/newline_diff.py)

check-oracle-callouts: ## Compare the `(?C...)` trace against pcre2
# The one construct whose answer is not "did it match" but "where were you,
# and when" - so every other gate here is blind to it, and `a(?C1)b` and
# `ab` would report agreement about a feature that had not been built.
# pcre2 is compiled with NO_START_OPTIMIZE and NO_AUTO_POSSESS for this,
# because both change which paths it takes and this library has neither.
check-oracle-callouts: $(TOOLS)
	@$(REQUIRE_PYTHON3)
	$(call run-oracle,pcre2,python3 tools/oracle/callout_diff.py)

check-oracle-posix: ## Compare the POSIX and GNU front ends against glibc
check-oracle-posix: $(TOOLS)
	@$(REQUIRE_PYTHON3)
	$(call run-oracle,glibc$(comma)musl,python3 tools/oracle/posix_diff.py)

check-oracle-submatch: ## Compare which spans the groups get, against glibc and musl
# posix_diff.py asks whether the same text matched; this asks which group got
# which part of it when more than one answer fits. Nothing asked that before:
# Spencer's vectors contain no case where two assignments share one extent,
# and posix_diff's patterns reach one only by accident. Built on purpose out
# of ambiguous pieces it found 1,050 cases across three dialects at once, all
# of one rule, and it is now WP-26's gate as well - including the six rows
# where both references agree and POSIX says otherwise. See
# documentation/dialects.md sections 5.1 and 6.
check-oracle-submatch: $(TOOLS)
	@$(REQUIRE_PYTHON3)
	$(call run-oracle,glibc$(comma)musl,python3 tools/oracle/submatch_diff.py \
		--strict)

check-oracle-python: ## Compare the Python front end against CPython's `re`
# This used to be the one oracle that ran in-process - `re` is importable by
# the tool that generates the cases - and that was defended here on speed:
# 600,000 rows in under four seconds against the tens of thousands the
# subprocess differentials manage. What that measured was a process per
# *case*. Behind a batch protocol the same 111,000 rows cost 0.53s
# in-process, 0.63s as a host subprocess and 1.12s in the pinned image, so
# the argument bought six tenths of a second and cost the only pin that
# decides what a property answer means. See tools/oracle/python_match.py.
#
# What the old shape did earn is worth keeping: every defect WP-30 found
# after the first build came out of scaling the run up rather than out of
# reading the `re` documentation more carefully.
#
# Two of those defects were in code this dialect does not own: the prescan
# lost its group count after any class containing an escape, which made
# `[\d](a)\1` an invalid backreference in perl and pcre as well, and
# GRX_LOOKBEHIND_FIXED was in the profile and read by nothing.
check-oracle-python: $(TOOLS)
	@$(REQUIRE_PYTHON3)
	$(call run-oracle,python,python3 tools/oracle/python_diff.py --strict)

check-oracle-linear: ## Compare the RE2 and Rust front ends against Go and the crate
# One target for two dialects because they are one front end: src/syntax/re2.c
# reads both, deny-by-default, with a two-valued flavour(). A gate that asked
# only one of them would leave every flavour() branch with a side nobody
# checks - and twelve constructs belong to exactly one of the two.
#
# **Most of what it generates is what the dialects do NOT have**, which is the
# opposite balance from every other differential here and is what the subject
# demands. These two are defined by subtraction, so a corpus made of what they
# accept would leave the larger half of the front end with no gate on it.
#
# What it found while WP-34 and WP-35 were being built, none of it reachable
# by reading either project's documentation: `\S` building a class that
# matched nothing, `U` silently ignored by this directory's own grx_match,
# the empty-loop cell being POSIX's rather than Perl's or ECMAScript's, a
# counted repeat not being a loop at all, Go widening `\w` under caseless
# while leaving `\b` alone, and both dialects folding a POSIX class before
# negating it - which the comment in src/ir/lower.c said no dialect here did.
check-oracle-linear: $(TOOLS)
	@$(REQUIRE_PYTHON3)
	$(call run-oracle,go,python3 tools/oracle/linear_diff.py --dialect re2 --strict)
	$(call run-oracle,rust,python3 tools/oracle/linear_diff.py --dialect rust --strict)

check-oracle-vim: ## Compare the Vim front end against vim itself
# Each reference operation uses a fresh bounded process. Span and group
# queries are joined only after agreement. Two calls for one input can inherit
# NFA state; the reference controls below prove that history trap is caught.
#
# It found a defect in code this dialect does not own, which is the second
# time a new front end has: a lookaround restored the live capture slots when
# its body's path was abandoned and left the *shadow* spans - the ones a
# backreference reads - where the body had written them. `(?=(a))$|(a)\1`
# matched "aa" here and "a" in node, and pcre2test refused it outright.
check-oracle-vim: $(TOOLS)
	@$(REQUIRE_PYTHON3)
	$(call run-oracle,vim,python3 tools/oracle/check_vim_coherent.py)
	$(call run-oracle,vim,python3 tools/oracle/vim_diff.py --syntax vim-backtrack --strict)
	$(call run-oracle,vim,python3 tools/oracle/vim_diff.py --syntax vim-nfa --strict)

check-oracle-replace: ## Compare every built template grammar against its reference
# WP-16 and WP-22's missing generator. sed_diff.py did this for the POSIX and
# GNU rows; nothing did it for the two largest template grammars, and it
# found six defects in the pcre row alone.
# Five dialects now: `--dialect all` covers ecmascript, pcre, perl, python and
# vim. The perl arm arrived last and needed a driver of its own - perl's
# replacement is an interpolated string rather than a template grammar, so
# tools/corpus/perl_subst.pl splices the template into an `s{}{}` and lets
# perl interpolate it while the pattern still arrives as data.
# Python's arm earned its place at once. Its template grammar had twelve
# hand-written tests that all passed, and the generator found six rules they
# had missed - `\u`, `\U`, `\N{...}` and `\x` are pattern escapes there and
# errors in a template, a backslash before a non-alphanumeric keeps *both*
# characters, three octal digits outrank a group reference, and `\12` against
# two groups is an error rather than group 1 followed by "2".
#
# Vim's arm earned its place the same way. It is the only grammar here whose
# template can emit *nothing* and still change the answer - `\u`, `\U` and
# their four relatives - and asking it over generated rows found two rules
# that are not the template's at all: `\<` and `\>` are defined from
# 'iskeyword' rather than from `\w`, and vim's search-all loop advances
# after an empty match and stops at a match reaching the end.
#
# It drives `substitute()` rather than `:s`, for the reason vim_diff.py
# drives `matchstrpos()`: the subject here is a string. Each Vim profile
# uses its corresponding forced reference engine throughout the comparison.
check-oracle-replace: $(TOOLS)
	@$(REQUIRE_PYTHON3)
	$(call run-oracle,node$(comma)pcre2$(comma)perl$(comma)python$(comma)vim,\
		python3 tools/oracle/replace_diff.py --seed $(ORACLE_SEED))
	@# The two linear dialects, whose sigil is PCRE2's and whose grammar is
	@# not: `$$&`, `$$`` `, `$$'` and `$$_` are all literal text in both, a
	@# bare name is read as one greedy run rather than a number and then a
	@# name, and the four spellings where Go and the crate disagree with each
	@# other are in DIALECT_FORMS on purpose.
	$(call run-oracle,go,python3 tools/oracle/replace_diff.py \
		--dialect re2 --seed $(ORACLE_SEED))
	$(call run-oracle,rust,python3 tools/oracle/replace_diff.py \
		--dialect rust --seed $(ORACLE_SEED))

check-oracle-split: ## Compare grx_regex_split() against all six split rules
# The last documented surface of the substitution API with no generator
# behind it. Its six hand-written tests each assert a rule the author had
# already decided was right; deleting any one of ECMA-262 22.2.6.14's four
# rules from src/subst/subst.c makes this report hundreds of disagreements
# and makes none of those six fail.
#
# Both dialects, since splitting became a profile axis. The perl side earned
# its place immediately: twenty-four hand-written probe cases agreed with
# perl exactly and the generator still found two rules they had missed - a
# zero-width match at the very end of the subject is a separator in perl and
# not in ECMAScript, and perl's trailing-empty drop removes *elements* rather
# than fields, an unset capture among them.
check-oracle-split: $(TOOLS)
# One run-oracle per arm, each naming the reference that answers it, rather
# than one line naming all three: a provenance line printed over an arm that
# a different reference answered is the thing these lines exist to prevent.
# The perl half also used to `exit 0` when perl was missing, which meant the
# python half below it never ran either - a skip in the middle of a recipe
# stops the recipe.
	@$(REQUIRE_PYTHON3)
	$(call run-oracle,node,python3 tools/oracle/split_diff.py \
		--seed $(ORACLE_SEED))
	$(call run-oracle,perl,python3 tools/oracle/split_diff.py --dialect perl \
		--seed $(ORACLE_SEED))
	@# Python's is a third rule and not a blend of the other two, so it needs
	@# its own arm: the empty-subject and trailing-field halves are
	@# ECMAScript's, `maxsplit` is perl's, and every match separates - which
	@# neither of the others does. Six hand-written cases in tests/unit
	@# agreed with `re` while 1,848 generated rows did not.
	$(call run-oracle,python,python3 tools/oracle/split_diff.py \
		--dialect python --seed $(ORACLE_SEED))
	@# And a fourth and fifth rule, which are each other's closest neighbour
	@# and still differ: `Regexp.Split` drops an empty match at either end of
	@# the subject and `Regex::split` keeps both, so `a*` over "baac" is two
	@# pieces there and four here. Both drop what the groups captured, which
	@# no other row does. Two arms because one shared "linear" rule would be
	@# wrong for six of fifteen probes.
	$(call run-oracle,go,python3 tools/oracle/split_diff.py \
		--dialect re2 --seed $(ORACLE_SEED))
	$(call run-oracle,rust,python3 tools/oracle/split_diff.py \
		--dialect rust --seed $(ORACLE_SEED))

check-oracle-window: ## Compare the search window and its flags against pcre2
# The six fields of GRX_SearchOptions that decide an answer - begin, end and
# the four subject-side flags - sat at one value in every other differential
# this suite runs. Varying them found that NOTBOL and NOTEOL suppressed the
# subject anchors as well as the line anchors, which neither PCRE2 nor glibc
# does.
check-oracle-window: $(TOOLS)
	@$(REQUIRE_PYTHON3)
	$(call run-oracle,pcre2,python3 tools/oracle/window_diff.py \
		--seed $(ORACLE_SEED))

check-oracle-determinism: ## Fail if the ECMAScript oracle answers a row two ways
# V8 runs a regular expression in an interpreter and compiles it after a few
# executions, and the two paths do not always agree. Without
# `--regexp-interpret-all` the oracle's answer to a row therefore depends on
# how many rows ran before it, so the same case can pass or fail according
# to where it lands in a batch - and every gate goes on printing "0
# disagreements" either way. The flag is applied in
# tools/oracle/node_runner.py; this asserts that it is doing what it is
# there for, on the row that found it, and that the answer it produces is
# the one pcre2test and perl agree with. One node process.
check-oracle-determinism:
	@$(REQUIRE_PYTHON3)
	$(call run-oracle,node,python3 tools/oracle/node_runner.py)

check-oracle-env: ## Fail if the oracle pin table or its reader has rotted
# In TEST_GATES while every gate that consults an oracle is not, and the
# difference is what the gate needs: no container engine, no reference, no
# build, milliseconds. tools/oracle/containers/IMAGES is machine-read, so a
# line that parses into the wrong fields or a pin nothing can ask its version
# is a defect that no differential reports - a differential that cannot reach
# its reference declines, which is the loud direction.
# The build container records this gate and does not run it. install.sh runs
# the recorded line on the host, which is where `oracle pins:` is printed.
check-oracle-env:
	@set -e; \
	if [ -n "$$GHOTI_BUILD_CONTAINER" ]; then \
		printf '%s\n' 'regex check-oracle-env' >> "$$GHOTI_ORACLE_GATES"; \
	else \
		$(REQUIRE_PYTHON3); \
		python3 tools/oracle/check_oracle_env.py; \
	fi

check-oracle-dotnet: ## Compare the .NET driver against the pinned .NET
# The driver's own controls are in check_dotnet_driver.py and each was seen to
# fail by mutating the driver - including two that first passed against a
# broken driver, which is why the ECMAScript control is a *pair* of rows and
# why the mid-character refusal is checked at both of its two sites. Ten
# differentials run on top of them, and check-dotnet-coverage is the one that
# keeps the other nine honest: it fails unless every row of the pinned
# inventory is claimed by the gate whose predicate matches it, or named with a
# reason. Its first run said 107 of 445 rows were asked by nothing, which five
# gates had been reporting clean scores against. What it still cannot see is
# an axis the inventory never exercises at all - a denominator over the rows
# you have says nothing about the rows you should have.
check-oracle-dotnet: check-oracle-dotnet-driver check-oracle-dotnet-probe check-dotnet-syntax-diff check-dotnet-match-diff \
	check-dotnet-replace-diff check-dotnet-split-diff check-dotnet-flags-diff \
	check-dotnet-search-diff check-dotnet-coverage check-dotnet-names-diff check-dotnet-wtf8-diff

check-oracle-dotnet-driver:
	$(call run-oracle,dotnet,python3 tools/oracle/check_dotnet_driver.py)

# The semantic matrix, compared against its committed answers. It asks only
# .NET, so it runs before the dialect exists - which is the point: every
# answer it pins is a fact the parser is then built against, where the eight
# differentials that will follow cannot say anything until there is one.
check-oracle-dotnet-probe:
	$(call run-oracle,dotnet,python3 tools/oracle/dotnet_probe.py)

# The accept-or-reject differential. It re-runs no reference: the generated
# inventory's answers are pinned in tests/data/probe/dotnet.json, so a
# disagreement here is this library's until somebody re-records.
check-dotnet-syntax-diff: $(APP_DIR)/tools/grx_syntax$(EXE_EXTENSION)
	@$(REQUIRE_PYTHON3)
	python3 tools/oracle/dotnet_syntax_diff.py --driver $(APP_DIR)/tools/grx_syntax$(EXE_EXTENSION)

# Spans, on every engine. Eligibility is read from the answer rather than
# declared in a table: `grx_match` says `unsupported` for a pattern the named
# engine cannot run, so a pattern becoming runnable on one more engine
# changes the counts and not this file. The floor in the driver is what
# replaces the table - `auto` must run every case, and no engine but the DFA
# may run none.
check-dotnet-match-diff: $(APP_DIR)/tools/grx_match$(EXE_EXTENSION)
	@$(REQUIRE_PYTHON3)
	python3 tools/oracle/dotnet_match_diff.py --driver $(APP_DIR)/tools/grx_match$(EXE_EXTENSION)

check-dotnet-wtf8-diff: $(APP_DIR)/tools/grx_match$(EXE_EXTENSION)
	@$(REQUIRE_PYTHON3)
	python3 tools/oracle/dotnet_wtf8_diff.py --driver $(APP_DIR)/tools/grx_match$(EXE_EXTENSION)

check-dotnet-names-diff: $(APP_DIR)/tools/grx_match$(EXE_EXTENSION)
	@$(REQUIRE_PYTHON3)
	python3 tools/oracle/dotnet_names_diff.py --driver $(APP_DIR)/tools/grx_match$(EXE_EXTENSION)

check-dotnet-search-diff: $(APP_DIR)/tools/grx_match$(EXE_EXTENSION)
	@$(REQUIRE_PYTHON3)
	python3 tools/oracle/dotnet_search_diff.py --driver $(APP_DIR)/tools/grx_match$(EXE_EXTENSION)

# The denominator for the five gates above it. A pinned row no gate asks
# looks exactly like coverage in the inventory and is not, which is how 107
# of 445 rows came to be unasked.
check-dotnet-coverage:
	@$(REQUIRE_PYTHON3)
	python3 tools/oracle/dotnet_coverage.py

check-dotnet-flags-diff: $(APP_DIR)/tools/grx_match$(EXE_EXTENSION)
	@$(REQUIRE_PYTHON3)
	python3 tools/oracle/dotnet_flags_diff.py --driver $(APP_DIR)/tools/grx_match$(EXE_EXTENSION)

check-dotnet-replace-diff: $(APP_DIR)/tools/grx_replace$(EXE_EXTENSION)
	@$(REQUIRE_PYTHON3)
	python3 tools/oracle/dotnet_replace_diff.py --driver $(APP_DIR)/tools/grx_replace$(EXE_EXTENSION)

check-dotnet-split-diff: $(APP_DIR)/tools/grx_split$(EXE_EXTENSION)
	@$(REQUIRE_PYTHON3)
	python3 tools/oracle/dotnet_split_diff.py --driver $(APP_DIR)/tools/grx_split$(EXE_EXTENSION)

check-oracle-java: check-java-syntax-diff check-java-match-diff check-java-search-diff check-java-replace-diff check-java-split-diff check-oracle-java-properties check-java-jdk-corpus ## Compare the Java driver and operations against JDK pins
	$(call run-oracle,java25,python3 tools/oracle/java_probe.py --pin java25)
	$(call run-oracle,java27,python3 tools/oracle/java_probe.py --pin java27)
	$(call run-oracle,java25$(comma)java27,python3 tools/oracle/check_java_driver.py)

check-java-jdk-corpus: ## Run the JDK's own regex corpus against this library
# The JDK's three test-case data files - 860 cases that RegExTest.java reads
# - asked of the pinned oracle and of this library, and compared. Java's
# committed corpus is 136 rows this project chose for itself, and a corpus
# grown from cases we picked measures our picking; every other implemented
# dialect reads its reference's suite instead.
#
# Live rather than committed, and that is a licence decision rather than a
# preference: those files are GPL-2.0-only with no Classpath exception, and
# this library is LGPL-3.0-only. Every other corpus in tools/corpus/VERSIONS
# is permissive or upgrade-compatible and appears here as vectors. This one
# cannot, so the gate reads it where it lies and commits nothing. The
# importer writes vectors only when `--out` asks.
#
# What it found on its first run: twelve of Java's POSIX class names were
# refused outright, and three more - Digit, Punct and Cntrl - compiled and
# then matched U+0660, U+2010 and U+0085, where the JDK matches none of
# them. A wrong answer rather than a refusal, invisible to a compile-only
# differential and to the 136 rows.
check-java-jdk-corpus: $(APP_DIR)/tools/grx_match$(EXE_EXTENSION)
	@$(REQUIRE_PYTHON3)
	$(call run-oracle,java25,python3 tools/corpus/import_jdk_tests.py \
		--driver $(APP_DIR)/tools/grx_match$(EXE_EXTENSION))

check-java-match-diff: $(APP_DIR)/tools/grx_match$(EXE_EXTENSION)
	@$(REQUIRE_PYTHON3)
	python3 tools/oracle/java_match_diff.py --driver $(APP_DIR)/tools/grx_match$(EXE_EXTENSION)

check-java-syntax-diff: $(APP_DIR)/tools/grx_syntax$(EXE_EXTENSION)
	@$(REQUIRE_PYTHON3)
	python3 tools/oracle/java_syntax_diff.py --driver $(APP_DIR)/tools/grx_syntax$(EXE_EXTENSION)

check-java-search-diff: $(APP_DIR)/tools/grx_match$(EXE_EXTENSION)
	@$(REQUIRE_PYTHON3)
	python3 tools/oracle/java_search_diff.py --driver $(APP_DIR)/tools/grx_match$(EXE_EXTENSION)

check-java-replace-diff: $(APP_DIR)/tools/grx_replace$(EXE_EXTENSION)
	@$(REQUIRE_PYTHON3)
	python3 tools/oracle/java_replace_diff.py --driver $(APP_DIR)/tools/grx_replace$(EXE_EXTENSION)

check-java-split-diff: $(APP_DIR)/tools/grx_split$(EXE_EXTENSION)
	@$(REQUIRE_PYTHON3)
	python3 tools/oracle/java_split_diff.py --driver $(APP_DIR)/tools/grx_split$(EXE_EXTENSION)

check-oracle-java-properties: $(APP_DIR)/tools/grx_properties$(EXE_EXTENSION)
	@$(REQUIRE_PYTHON3)
	$(call run-oracle,java25$(comma)java27,python3 tools/oracle/java_property_diff.py \
		--driver $(APP_DIR)/tools/grx_properties$(EXE_EXTENSION))

.PHONY: check-oracle-driver-results
check-oracle-driver-results: $(ORACLE_RESULT_TESTS) ## Keep compile errors distinct from syntax refusals
	@$(REQUIRE_PYTHON3)
	python3 tools/oracle/check_driver_compile_results.py \
		--match-driver $(word 1,$(ORACLE_RESULT_TESTS)) \
		--replace-driver $(word 2,$(ORACLE_RESULT_TESTS))

check-oracle-exclusions: ## Check exclusions and injected Vim comparison answers
# Every exclusion in this directory narrows a gate, and a gate narrowed too
# far is green for the same reason a working one is. The generators cannot
# tell the two apart: they only produce rows the exclusions were written
# for, so widening one quietly buys a clean run. This puts each predicate a
# table of rows it must recognise and rows a hand's breadth away it must
# refuse - no reference implementation, no build, a few milliseconds - so
# that the narrowing is a thing that can fail rather than a thing that was
# once argued for in a comment.
check-oracle-exclusions:
	@$(REQUIRE_PYTHON3); \
	python3 tools/oracle/check_exclusions.py

check-oracle-iterate: ## Compare the search-all loop against node, perl, Go and the crate
# grx_regex_search_next() is the one entry point whose answer is a sequence,
# and nothing generated asked it anything: match_diff.py stops at the first
# match, and replacement and splitting report text and pieces, so a different
# set of matches producing the same output is invisible to them. Both oracles
# run their own loop - matchAll and `while (/$re/g)` - which is why not pcre2,
# whose loop its caller writes.
check-oracle-iterate: $(TOOLS)
	@$(REQUIRE_PYTHON3)
	$(call run-oracle,node$(comma)perl$(comma)go$(comma)rust,\
		python3 tools/oracle/iterate_diff.py --seed $(ORACLE_SEED))

check-oracle-sed: ## Compare the POSIX and GNU replacement templates against sed
check-oracle-sed: $(TOOLS)
	@$(REQUIRE_PYTHON3)
	$(call run-oracle,sed,python3 tools/oracle/sed_diff.py)

check-oracle-string-properties: ## Compare the properties of strings against the reference
check-oracle-string-properties: $(TOOLS)
	@$(REQUIRE_PYTHON3)
	$(call run-oracle,node,python3 tools/oracle/string_property_diff.py)

vectors: ## Regenerate every dialect's conformance vectors
# Eight regeneration targets cover the committed dialect corpora.
# `vectors-posix` writes both POSIX and GNU corpora; `vectors-iregexp`
# combines its two pinned references.
vectors: vectors-ecmascript vectors-pcre vectors-perl vectors-posix \
	vectors-python vectors-vim vectors-iregexp vectors-java

vectors-java: ## Regenerate the Java syntax and match corpus from pinned JDK 25
	$(call run-oracle,java25,python3 tools/oracle/make_java_vectors.py)

vectors-iregexp: ## Regenerate the I-Regexp vectors from its two references
# Two references write two kinds of record: a pattern iregexp-check refuses
# becomes `expect: error syntax`, and a pattern it accepts becomes one record
# per subject carrying libxml2's whole-string answer. Every record is anchored
# at both ends, because a pattern facet has no unanchored form - JSONPath's
# `search()` has no reference at all and is not in the corpus.
vectors-iregexp:
	@$(REQUIRE_PYTHON3)
	$(call run-oracle,iregexp$(comma)libxml2,python3 tools/oracle/make_iregexp_vectors.py)

vectors-ecmascript: ## Regenerate the ECMAScript vectors from the pinned node
# Three generators, three provenance lines, deliberately: each writes its own
# artifact and the header of each records the node that answered it, so a
# reader of one file is not relying on a line printed over a different one.
	$(call run-oracle,node,python3 tools/oracle/make_vectors.py)
	$(call run-oracle,node,python3 tools/oracle/make_long_vectors.py)
	@if [ ! -d third_party/test262 ]; then \
		printf "test262 not fetched: run tools/corpus/fetch.sh test262\n"; \
		exit 0; \
	fi
	$(call run-oracle,node,python3 tools/corpus/import_test262.py)

vectors-pcre: ## Re-import PCRE2's testinput corpus, answered by the pinned pcre2test
# No `command -v pcre2test`: it is a separate Debian package, so this target
# used to skip on any machine that had the library and not the CLI. The image
# has both.
	@if [ ! -d third_party/pcre2 ]; then \
		printf "vectors-pcre: skipped (run tools/corpus/fetch.sh pcre2)\n"; \
		exit 0; \
	fi
	$(call run-oracle,pcre2,python3 tools/corpus/import_pcre2test.py)

vectors-posix: ## Re-import Spencer's test set, answered by glibc and by musl
vectors-posix: $(TOOLS)
	@if [ ! -d third_party/glibc ]; then \
		printf "vectors-posix: skipped (run tools/corpus/fetch.sh glibc)\n"; \
		exit 0; \
	fi
	$(call run-oracle,glibc$(comma)musl,python3 tools/corpus/import_rxspencer.py)

vectors-python: ## Regenerate the Python vectors from the pinned CPython
# No corpus to import: the plan named `Lib/test/re_tests.py` and CPython
# removed it, which is why dialects.md section 2.1 said this dialect had
# none. That is an argument about an *upstream* corpus and was standing in
# for the generated one as well.
vectors-python:
	@$(REQUIRE_PYTHON3)
	$(call run-oracle,python,python3 tools/oracle/make_python_vectors.py)

vectors-linear: ## Regenerate the RE2 and Rust vectors from their engines
# Neither dialect has an upstream corpus to import. Go's `regexp` tests are
# Go source rather than data, and the crate's are TOML fixtures naming the
# crate's own API; both would be a port rather than an import, and a ported
# corpus measures the port.
vectors-linear:
	@$(REQUIRE_PYTHON3)
	$(call run-oracle,go,python3 tools/oracle/make_linear_vectors.py)

vectors-vim: ## Regenerate the Vim vectors from the pinned vim
# Each profile is generated against its forced pinned reference engine.
# Divergent reference answers are retained in independent profile corpora.
vectors-vim:
	@$(REQUIRE_PYTHON3)
	$(call run-oracle,vim,python3 tools/oracle/make_vim_vectors.py)

vectors-perl: ## Re-import Perl's re_tests corpus, answered by the pinned perl
# The corpus and the perl that answers it are two pins and they move
# together: tools/corpus/VERSIONS names the re_tests release and
# tools/oracle/containers/IMAGES names the interpreter. Importing from one
# release and answering with another measures the gap between them.
	@if [ ! -d third_party/perl ]; then \
		printf "vectors-perl: skipped (run tools/corpus/fetch.sh perl)\n"; \
		exit 0; \
	fi
	$(call run-oracle,perl,python3 tools/corpus/import_re_tests.py)
# The other three files in that directory are *generated* from perl rather
# than imported from a corpus, and until this line existed **no target ran
# them at all**: the pin raise of 2026-09-25 regenerated `re_tests.rxt` and
# left `folding.rxt`, `names.rxt` and `boundaries.rxt` to be regenerated by
# hand, which meant their provenance headers still named Perl 5.40 a day
# later. Each resolves the pin for its own header, and takes `--out`
# rather than a redirect because oracle_run.py's provenance line goes to
# stdout and would otherwise land inside the corpus - the same way
# vectors-ecmascript's three generators each record the node that
# answered them.
	$(call run-oracle,perl,python3 tools/corpus/make_fold_vectors.py \
		--out tests/data/vectors/perl/folding.rxt)
	$(call run-oracle,perl,python3 tools/corpus/make_name_vectors.py \
		--out tests/data/vectors/perl/names.rxt)
	$(call run-oracle,perl,python3 tools/corpus/make_boundary_vectors.py \
		--out tests/data/vectors/perl/boundaries.rxt)

# Only the one tool, not $(TOOLS): this is a gate, and a gate that first
# builds every oracle in the tree is one people learn to skip. It is also a
# conditional prerequisite, because the runner links `text` and a build
# without `text` cannot make it - the recipe is then reached with nothing
# built, and says why instead of letting a link error explain it.
ifdef HAVE_TEXT
check-json-schema-suite: $(APP_DIR)/tools/grx_json_schema$(EXE_EXTENSION)
endif

check-json-schema-suite: ## Run JSON-Schema-Test-Suite's pattern files through `text`
check-json-schema-suite:
	@if [ -z "$(HAVE_TEXT)" ]; then \
		printf "\033[0;31m\n### check-json-schema-suite: ghoti.io-text is not installed ###\033[0m\n" >&2; \
		printf "\npkg-config cannot find $(TEXT_PC), so the adapter WP-11 is about\n" >&2; \
		printf "cannot be built, and nothing checks that this library's matcher\n" >&2; \
		printf "answers correctly through it. This used to print \"skipped\" and\n" >&2; \
		printf "exit 0, which is how the seam stayed unverified.\n\n" >&2; \
		printf "  # build and install ghoti.io-text into a prefix, then:\n" >&2; \
		printf "  make test PREFIX=<prefix>             # ...and test against it\n\n" >&2; \
		printf "If this machine genuinely has no \`text\`, clear the gate for the\n" >&2; \
		printf "run, so that the choice is visible in the command rather than\n" >&2; \
		printf "in the output of one that looked like it passed:\n\n" >&2; \
		printf "  make test TEST_GATES='\$$(filter-out check-json-schema-suite,\$$(ALL_TEST_GATES))'\n\n" >&2; \
		exit 1; \
	fi; \
	dir="$(JSON_SCHEMA_SUITE)/tests/$(JSON_SCHEMA_DRAFT)"; \
	if [ ! -d "$$dir" ]; then \
		printf "\033[0;31m\n### check-json-schema-suite: the suite is not here ###\033[0m\n" >&2; \
		printf "\n%s\n" "$$dir" >&2; \
		printf "\nThe corpus is not committed - it is somebody else's, and a copy\n" >&2; \
		printf "here would stop being what everyone else is measured against.\n" >&2; \
		printf "The commit is pinned instead, so fetching is reproducible:\n\n" >&2; \
		printf "  tools/jsonschema/fetch.sh\n\n" >&2; \
		exit 1; \
	fi; \
	files=""; \
	for f in $(JSON_SCHEMA_FILES); do files="$$files $$dir/$$f.json"; done; \
	$(APP_DIR)/tools/grx_json_schema$(EXE_EXTENSION) --expect-passed $(JSON_SCHEMA_EXPECT) $$files

# Where tools/jsonschema/fetch.sh puts the corpus, and which draft's files are
# run. The suite is not committed - it is somebody else's, and a copy here
# would be a snapshot that stops being what everyone else is measured against -
# so the commit is pinned instead, and a published pass rate names it.
# 2020-12 is the draft `text`'s keyword set is written against; draft7 is
# fetched too and differs here only in `items`.
JSON_SCHEMA_COMMIT := $(shell cat tools/jsonschema/SUITE_COMMIT 2>/dev/null)
JSON_SCHEMA_SUITE ?= third_party/json-schema-test-suite/$(JSON_SCHEMA_COMMIT)
JSON_SCHEMA_DRAFT ?= draft2020-12

# Which of the suite's files to run. The two WP-11 is about, plus the two
# other keywords that measure a string: the first version of this check ran
# only the pattern files, and so could not have caught a defect in the pair it
# exists to validate - which is exactly what maxLength.json then found.
JSON_SCHEMA_FILES ?= pattern patternProperties maxLength minLength

# How many assertions those files make. Named because the exit status alone
# only says that nothing answered *wrongly*, and an empty file, an unfetched
# corpus and a group skipped for a keyword `text` stopped implementing all
# satisfy that. The suite commit is pinned, so this is a constant; it moves
# in the same commit that moves tools/jsonschema/SUITE_COMMIT. It counts the
# files above, and on the draft - `JSON_SCHEMA_DRAFT=draft7` is a documented
# way to run this, so both counts are here and neither goes stale unnoticed.
# Overriding JSON_SCHEMA_FILES means overriding this too, and the check says
# so rather than quietly measuring something else.
JSON_SCHEMA_EXPECT ?= $(if $(filter draft7,$(JSON_SCHEMA_DRAFT)),46,51)

check-limits: ## Report what real patterns cost against grx_limits_default()
check-limits: $(TOOLS)
	@$(REQUIRE_PYTHON3); \
	python3 tools/limits/measure.py \
		--driver $(APP_DIR)/tools/grx_limits$(EXE_EXTENSION) \
		--matcher $(APP_DIR)/tools/grx_match$(EXE_EXTENSION)

check-oracle-iregexp: ## Compare the I-Regexp front end against its two references
# The only dialect here whose references are not implementations of it. RFC 9485
# is a *format* defined by an ABNF, so the syntax half is answered by a second
# reading of that ABNF - iregexp-check, a Rust parser - and the matching half by
# XSD's own semantics, which section 4 adopts and section 5.2 makes reachable
# through any XSD engine. Both live in one image; IMAGES has why.
#
# It earned itself on its first run. `a{3,1}` conforms to Figure 1 - the
# range-quantifier production puts no condition on the two numbers - and both
# references accept it, where this library refused it because the shared
# parser's default does and nothing had asked whether the default was right for
# this dialect. Two reference defects came out of the same run and are excluded
# by name: iregexp-check accepts a quantifier of one digit only, and libxml2's
# general-category tables are older than this library's. The second is
# *measured* rather than listed - the two references are asked which of the 36
# categories each subject is in - so it empties itself if either moves.
check-oracle-iregexp: $(TOOLS)
	@$(REQUIRE_PYTHON3)
	$(call run-oracle,iregexp$(comma)libxml2,python3 tools/oracle/iregexp_diff.py)

check-engine-equivalence: ## Fail if two engines disagree about one program
# Only the one driver, not $(TOOLS): this check consults no reference
# implementation, and `make test` should not have to build the tools that do.
check-engine-equivalence: $(APP_DIR)/tools/grx_match$(EXE_EXTENSION)
	@$(REQUIRE_PYTHON3); \
	python3 tools/oracle/engine_diff.py --seed $(ORACLE_SEED) \
		--patterns $(ORACLE_PATTERNS) --driver $(APP_DIR)/tools/grx_match$(EXE_EXTENSION)

check-oracle-match: ## Compare what patterns match against the reference implementation
check-oracle-match: $(TOOLS)
	@$(REQUIRE_PYTHON3)
	$(call run-oracle,node,python3 tools/oracle/match_diff.py --seed $(ORACLE_SEED) \
		--patterns $(ORACLE_PATTERNS) --driver $(APP_DIR)/tools/grx_match$(EXE_EXTENSION))

check-oracle-vset: ## Compare generated v-mode classes against the reference implementation
check-oracle-vset: $(TOOLS)
	@$(REQUIRE_PYTHON3)
	$(call run-oracle,node,python3 tools/oracle/vset_diff.py --seed $(ORACLE_SEED) \
		--count $(ORACLE_VSET_COUNT))

check-oracle-syntax: ## Compare accept/reject against the reference implementation
check-oracle-syntax: $(TOOLS)
	@$(REQUIRE_PYTHON3)
	$(call run-oracle,node,python3 tools/oracle/syntax_diff.py --seed $(ORACLE_SEED) \
		--count $(ORACLE_COUNT) --driver $(APP_DIR)/tools/grx_syntax$(EXE_EXTENSION))

examples: ## Build all examples
examples: $(APP_DIR)/$(TARGET) $(EXAMPLES)
	@printf "\033[0;32m\n"
	@printf "############################\n"
	@printf "### Examples built       ###\n"
	@printf "############################\n"
	@printf "\033[0m\n"
	@printf "Examples are available in: $(APP_DIR)/examples/\n"
ifndef HAVE_TEXT
	@printf "\n"
	@printf "  json_schema_provider was skipped: ghoti.io-text is not\n"
	@printf "  installed, and it is the library that example plugs into.\n"
endif
	@printf "\n"
	@printf "\033[0;33mTo run examples:\033[0m\n"
ifeq ($(OS_NAME), Linux)
	@printf "  Linux: Set LD_LIBRARY_PATH to include the library directory:\n"
	@printf "    export LD_LIBRARY_PATH=\"$(TEST_LD_PATH)\"\n"
	@printf "    $(APP_DIR)/examples/<example>\n"
else ifeq ($(OS_NAME), Mac)
	@printf "  macOS: Set DYLD_LIBRARY_PATH to include the library directory:\n"
	@printf "    export DYLD_LIBRARY_PATH=\"$(TEST_LD_PATH)\"\n"
	@printf "    $(APP_DIR)/examples/<example>\n"
else ifeq ($(OS_NAME), Windows)
	@printf "  Windows (MSYS2): The DLL must be in the same directory or in PATH.\n"
	@printf "    cd $(APP_DIR) && ./examples/<example>$(EXE_EXTENSION)\n"
endif
	@printf "\n"

# So the tests can load the regex library and its dependency on cutil. cutil's
# build tree has no release/debug component, so only the leading OS component
# of BUILD applies to it.
TEST_LD_PATH := $(APP_DIR):$(LIB_INSTALL_PATH)/$(SUITE)

####################################################################
# Symbol namespace check
####################################################################

# The files that are *below* the IR, and so may not consult a dialect. Named
# one by one rather than globbed, because three files in these directories
# are legitimately above the line:
#
#   src/compile/compile.c holds the public accessors, and
#   grx_regex_syntax() reporting which dialect a regex came from is
#   reporting rather than branching.
#
#   src/compile/compile_internal.h declares `GRX_Regex::syntax`, the field
#   that reporting reads. Declaring it is not consulting it - which is why
#   the pattern below also catches `->syntax`, so that a file that *is* on
#   this list cannot read the field through the header either.
#
#   src/ir/lower.c is where the dialect is spent, and consulting the profile
#   is its whole job.
BELOW_THE_IR := src/exec/*.c src/exec/*.h src/compile/codegen.c \
	src/compile/program.c

check-diagnostics: ## Fail if a diagnostic exists that no code path produces
	@$(REQUIRE_PYTHON3); \
	python3 tools/check_diagnostics.py

check-scan-portable: $(APP_DIR)/$(STATIC_TARGET) $(OBJ_DIR)/tests/test_scan.o $(TEST_HELPER_OBJ)
check-scan-portable: ## Build and run the byte scan with no vector path
# src/exec/exec_scan.c has an SSE2 path and a scalar one, chosen by an `#if`.
# The arms of an `#if` that is never taken are never compiled, so a library
# that ships a fallback and only ever builds the fast path does not know
# whether the fallback still works - it rots silently and is discovered by
# whoever ports first. This rebuilds that one translation unit with
# GRX_SCAN_PORTABLE, swaps it into a copy of the archive, and runs the same
# assertions against the scalar code.
#
# The object is checked for vector instructions BEFORE the tests run, because
# a switch that quietly did nothing would leave this gate passing while
# testing the SSE2 path twice - which is the failure it exists to prevent.
	@set -e; \
	work=$(BUILD_DIR)/scan-portable; \
	mkdir -p $$work; \
	$(CC) $(CFLAGS) $(INCLUDE) -DGRX_SCAN_PORTABLE -fPIC \
		-c src/exec/exec_scan.c -o $$work/exec_scan.o; \
	if command -v objdump >/dev/null 2>&1; then \
		n=$$(objdump -d $$work/exec_scan.o | grep -cE 'pcmpgt|pmovmskb|movdqu' || true); \
		if [ "$$n" != "0" ]; then \
			printf "\033[0;31m\n### GRX_SCAN_PORTABLE did not remove the vector path ###\033[0m\n" >&2; \
			printf "%s vector instructions remain in the portable object, so this\n" "$$n" >&2; \
			printf "gate would be running the SSE2 path twice and testing the\n" >&2; \
			printf "fallback not at all. See src/exec/exec_scan.c.\n" >&2; \
			exit 1; \
		fi; \
	fi; \
	cp $(APP_DIR)/$(STATIC_TARGET) $$work/lib.a; \
	ar d $$work/lib.a exec_scan.o; \
	ar r $$work/lib.a $$work/exec_scan.o; \
	$(CXX) $(CXXFLAGS) -o $$work/testScanPortable \
		$(OBJ_DIR)/tests/test_scan.o $(TEST_HELPER_OBJ) $(LDFLAGS) \
		-Wl,--whole-archive $$work/lib.a -Wl,--no-whole-archive \
		$(CUTIL_LIBS) $(UNICODE_LIBS) $(CUTIL_LIBS) $(TESTFLAGS); \
	LD_LIBRARY_PATH="$(TEST_LD_PATH)" $$work/testScanPortable --gtest_brief=1
	@printf "\033[0;32mThe byte scan's fallback builds and agrees.\033[0m\n"

check-layering: ## Fail if an engine knows which dialect it is running
	@leaked=$$(grep -lnE 'GRX_SYNTAX_|GRX_Syntax|grx_syntax_|->syntax|regex/syntax\.h|syntax_internal\.h' \
		$(BELOW_THE_IR) 2>/dev/null || true); \
	if [ -n "$$leaked" ]; then \
		printf "\033[0;31m\n### An engine names a dialect ###\033[0m\n" >&2; \
		printf "%s\n" "$$leaked" >&2; \
		printf "\nThe dialect is resolved away by lowering: every dialect-dependent\n" >&2; \
		printf "decision reaches an engine as an explicit opcode, mode or class index.\n" >&2; \
		printf "An engine that consults GRX_Syntax has moved a dialect decision below\n" >&2; \
		printf "the IR, where every dialect shares it. The construct it needs is\n" >&2; \
		printf "missing from the IR; add it there.\n" >&2; \
		printf "See documentation/design.md section 3 and section 9 invariant 1.\n" >&2; \
		exit 1; \
	fi
	@printf "\033[0;32mNo engine names a dialect.\033[0m\n"

####################################################################
# Unicode table check
####################################################################

# Where the UCD lands and where the generator's output is committed. Both are
# named here rather than inside the recipe so that a reader can see what the
# check compares without reading the shell.
UCD_VERSION := $(shell cat tools/unicode/UCD_VERSION 2>/dev/null)
UCD_DIR := third_party/ucd/$(UCD_VERSION)
UNICODE_TABLES := src/unicode/tables

check-tables: ## Fail if a markdown table has a row of the wrong width
# Most of what this library knows about its dialects is written as a table,
# and a row with one cell too few or too many still renders - the extra
# falls off the end, or the last column goes blank - so a wrong row reads as
# a claim rather than as damage. The way it happens here is edits made by
# script: a section 6 row is one line of prose with four cells in it, and a
# program splicing a new one in, or rewriting a cell that has a `|` in it,
# gets the count wrong in a way no build step notices. Milliseconds, and no
# reference implementation.
check-tables:
	@$(REQUIRE_PYTHON3); \
	python3 tools/check_tables.py

check-layout-page: ## Fail if development.md's layout block disagrees with the tree
# That page's whole job is to say where the code is, and a directory that
# arrives after it was written does not disturb it: the block still renders
# and every path in it still resolves, so the page goes stale in the one way
# that reads as correct. It had: examples/, pkgconfig/, four directories under
# tools/, two under tests/data/, tests/test_helpers.h and twelve gate scripts
# were all missing by the time anybody compared the two, and src/exec/ was
# described as three engines where it now holds five files' worth of them.
#
# Both directions, since each catches a different mistake: a directory the
# block does not reach is work the page has stopped describing, and a path in
# the block that is not in the tree is worse, because a reader follows it.
# Milliseconds, and no reference implementation.
check-layout-page:
	@$(REQUIRE_PYTHON3); \
	python3 tools/check_layout_page.py

check-citations: ## Fail if a published file cites a private workspace path
# Everything here is published; the development notes are not. Fourteen such
# citations had accumulated - five sections of this library's own TODO and
# one of another library's notes - across the Makefile, two documentation
# pages, two source files, three test files and three tools. Each was
# provenance for a figure whose substance was already written out beside it,
# so each came out without losing anything, and three sites gained a pointer
# to a published test instead.
#
# The general form of this - every repository-relative path must resolve -
# was written first and flagged a hundred correct lines: a `.gitignore`
# pattern, a `$(wildcard)` probe, a glob, a comment about what a page used to
# be called, and `make -C libs/regex test`, which is the command a reader is
# meant to run. Naming a sibling path in prose is normal here. So the gate
# asks the question with one answer instead: is this a path into a tree the
# reader does not have?
check-citations:
	@$(REQUIRE_PYTHON3); \
	python3 tools/check_citations.py

check-work-packages: ## Fail if a WP-NN citation names a package the page lacks
# Thirty-three work packages are cited by number from source comments, test
# comments, importer docstrings and two checked-in corpus headers, each one a
# promise that a reader can look the number up. Nothing checked that, and the
# page they name has already moved once: seventy-one references had to be
# retargeted by hand, and one was missed because its section number had
# wrapped onto the next line - the kind of thing only a checker catches.
#
# Two arms. Every cited number is defined on the page, and a page named
# directly before a package number is *that* page - so a surviving
# citation of the old page name is caught rather than left pointing at a file
# that is gone - a `plan.md WP-18`, say. [not-a-citation]
#
# That example needs the marker on its own line, and only its own line, which
# is the whole of what makes an exemption auditable: a line *about* a citation
# is not one, and `make check-work-packages` prints how many lines claim it.
# The second arm is why this is not a grep for the number: the number was
# never the part that broke.
check-work-packages:
	@$(REQUIRE_PYTHON3); \
	python3 tools/check_work_packages.py

check-status-line: ## Fail if README's status paragraph disagrees with the code
# README.md opens by saying how many dialects are built and how many are
# refused. It has been wrong four times, always in the safe direction, and
# the fourth sat directly above a Status table row reading "Vim front end |
# working" - the contradiction was already on the page and nobody read it.
#
# The failure is structural, not careless. That paragraph goes stale when
# *another* file changes: a front end lands in src/syntax/frontend.c and two
# numbers three directories away silently stop being true. "Re-read it when
# you edit it" is exactly the wrong discipline for a claim whose trigger is
# somewhere else, because the moment it needs checking is the moment nobody
# has a reason to open it. Counting is the only thing that can catch it.
#
# So this counts the arms of grx_frontend_for() and the enumerators before
# GRX_SYNTAX_COUNT, and compares both numbers against the prose. It costs
# milliseconds and needs no reference implementation.
check-status-line:
	@$(REQUIRE_PYTHON3); \
	python3 tools/check_status_line.py

check-corpus-seeds: ## Fail if a fuzz corpus directory cannot hold a seed
# tests/fuzz/corpus/.gitignore ignores `*` - the corpus grows to tens of
# thousands of files and none of them belong here - and re-includes the
# hand-written seeds with `!*.seed`. The catch is that `*` excludes the
# per-harness directories as well, and git does not descend into an excluded
# directory, so a negation on a file inside one never gets the chance to
# match. A seed put there is invisible: `git add` refuses it and `git status`
# stays clean, so the fixture is absent and nothing says so.
#
# The rule named `pattern/`, the only harness that had seeds when it was
# written, so `crossengine/` and `subject/` were both in that state. This is
# the kind of staleness whose trigger is somewhere else entirely - adding a
# fuzz harness, three directories away - which is exactly when nobody has a
# reason to open a .gitignore.
#
# Milliseconds, and the harness list comes from tests/fuzz/fuzz_*.cpp so that
# a new harness is covered on the day it lands.
check-corpus-seeds:
	@$(REQUIRE_PYTHON3); \
	python3 tools/check_corpus_seeds.py

check-makefile-hash: ## Fail if a `#` is escaped where make does not want it
# make lexes `#` three ways, measured across GNU Make 4.2.1, 4.3 and 4.4.1:
# `\#` is needed in a plain `VAR = ...` assignment, where a bare `#` comments
# out the rest of the logical line and every continuation under it; and it is
# wrong in a recipe line, a `define` body and a function invocation, where the
# bare form is correct and the backslash survives into the output.
#
# The rule was measured, written down and committed - and then broken twice
# the same day in the direction it predicts: a banner printed
# `\#\#\# ... \#\#\#` for hours, and the guard that fixed it repeated the
# mistake. It renders as something a reader assumes was intended, so nothing
# reports it. A rule about which context you are in is not checkable by
# recall, which is the whole reason this exists rather than a comment.
check-makefile-hash:
	@$(REQUIRE_PYTHON3); \
	python3 tools/check_makefile_hash.py

check-generated-header-deps: ## Fail if an object rule can skip libver_gen.h
# One of the nine object rules named $(LIBVER_GEN) and eight did not, which a
# warm tree hides entirely: the header is already on disk from the last build.
# A clean checkout building anything that does not go through the release
# library fails on every object at once - found by cloning onto another machine
# to run the fuzz soak, where `make fuzz-pattern` said `fatal error:
# 'ghoti.io/regex/libver_gen.h' file not found` nine times. The Makefile
# already argues "all nine or none" for the flag stamps twenty lines under the
# rule that got this right; the principle was written down beside one rule and
# that did not put it on the others.
check-generated-header-deps:
	@$(REQUIRE_PYTHON3); \
	python3 tools/check_generated_header_deps.py

check-dump-names: ## Fail if a dump's name table is shorter than its enum
# Every dump here turns an enumerator into a word through a positional
# table, and a name left out does not leave a hole at the end - it shifts
# every name after it onto its neighbour. The compiler cannot see it (the
# array is sized by the COUNT and the tail is NULL) and the lookups all
# guard and return "?", so nothing warns. Seven of twenty-eight tables were
# short when this was written, one of them for long enough that every IR
# assertion dumped under the wrong name.
	@$(REQUIRE_PYTHON3); \
	python3 tools/check_dump_names.py

check-readme-example: ## Fail if the README's example does not compile and run
# tests/unit/test_docs.cpp asks whether the example's pattern and subject
# still answer what the prose says, and it cannot ask whether the code
# *compiles*: a test binary has no compiler in it. That was the half of the
# check that was missing, and it is the half an API change breaks - a
# renamed field or a changed signature leaves the page saying something
# that has not built for months.
#
# Compiled against the tree rather than an installed prefix, which is the
# one difference from what a reader would do: they would ask pkg-config,
# and pkg-config would hand them these same headers.
check-readme-example: $(APP_DIR)/$(STATIC_TARGET) | $(APP_DIR)/$(TARGET)
	@mkdir -p $(BUILD_DIR)/docs
	@awk '/^## Example/{found=1} found && /^```c$$/{copy=1; next} \
		copy && /^```$$/{exit} copy' README.md > $(BUILD_DIR)/docs/readme_example.c
	@if [ ! -s $(BUILD_DIR)/docs/readme_example.c ]; then \
		printf "\033[0;31m\n### The README has no example to compile ###\033[0m\n" >&2; \
		exit 1; \
	fi
	@$(CC) $(CFLAGS) $(INCLUDE) -o $(BUILD_DIR)/docs/readme_example \
		$(BUILD_DIR)/docs/readme_example.c $(LDFLAGS) $(REGEXLIBRARY) \
		$(CUTIL_LIBS) $(UNICODE_LIBS) || { \
		printf "\033[0;31m\n### The README's example does not compile ###\033[0m\n" >&2; \
		exit 1; \
	}
	@out=$$(LD_LIBRARY_PATH="$(TEST_LD_PATH)" $(BUILD_DIR)/docs/readme_example); \
	if [ "$$out" != "Corey" ]; then \
		printf "\033[0;31m\n### The README's example printed %s, not Corey ###\033[0m\n" "$$out" >&2; \
		exit 1; \
	fi; \
	printf "The README example compiles, runs and prints Corey.\n"

check-vim-classes: ## Fail if vim_class.c's nine classes are not what vim answers
check-vim-classes: $(TOOLS)
	@$(REQUIRE_PYTHON3)
	$(call run-oracle,vim,python3 tools/check_vim_classes.py \
		--driver $(APP_DIR)/tools/grx_vim_classes$(EXE_EXTENSION))

check-vim-sets: ## Fail if vim.c's \i, \k, \f and \p are not what vim answers
check-vim-sets: $(TOOLS)
	@$(REQUIRE_PYTHON3)
	$(call run-oracle,vim,python3 tools/check_vim_sets.py \
		--driver $(APP_DIR)/tools/grx_vim_sets$(EXE_EXTENSION))

check-vim-widths: ## Fail if display.c's cell widths are not what vim answers
check-vim-widths: $(TOOLS)
	@$(REQUIRE_PYTHON3)
	$(call run-oracle,vim,python3 tools/check_vim_widths.py \
		--driver $(APP_DIR)/tools/grx_widths$(EXE_EXTENSION))

check-unicode-agreement: ## Fail if a table this library still owns disagrees with ghoti.io-unicode
check-unicode-agreement: $(TOOLS)
	@$(APP_DIR)/tools/grx_unicode_agree$(EXE_EXTENSION)

check-unicode-tables: ## Fail if the committed Unicode tables are not what the generator produces
# UCD_VERSION is `$(shell cat ...)` of the whole pin file, so an empty or
# missing one makes UCD_DIR the bare `third_party/ucd/` - a directory that
# EXISTS, so the `-d` test below passes and the run dies later inside the
# generator, blaming the generator for a missing pin. Loud, but pointing at
# the wrong thing. A comment line in the pin fails honestly by contrast,
# because `third_party/ucd/\#...` does not exist. Checked both.
	@if [ -z "$(UCD_VERSION)" ]; then \
		printf "\033[0;31m\n### check-unicode-tables: the UCD pin is empty ###\033[0m\n" >&2; \
		printf "\ntools/unicode/UCD_VERSION is missing or empty, so UCD_DIR is the\n" >&2; \
		printf "bare third_party/ucd/ rather than a version under it. That\n" >&2; \
		printf "directory exists, so without this check the run reaches the\n" >&2; \
		printf "generator and fails there, naming the generator instead of the\n" >&2; \
		printf "pin. The file should hold one bare version, e.g. 17.0.0.\n\n" >&2; \
		exit 1; \
	fi
	@$(REQUIRE_PYTHON3); \
	if ! python3 tools/unicode/test_gen.py >/dev/null 2>&1; then \
		printf "\033[0;31m\n### The Unicode generator's own tests fail ###\033[0m\n" >&2; \
		python3 tools/unicode/test_gen.py >&2 || true; \
		exit 1; \
	fi; \
	if [ ! -d "$(UCD_DIR)" ]; then \
		printf "\033[0;31m\n### check-unicode-tables: the UCD is not here ###\033[0m\n" >&2; \
		printf "\n%s\n" "$(UCD_DIR)" >&2; \
		printf "\nThe UCD is not committed - it is somebody else's, and a copy here\n" >&2; \
		printf "would stop being what everyone else is measured against. The\n" >&2; \
		printf "version is pinned instead, so fetching is reproducible:\n\n" >&2; \
		printf "  tools/unicode/fetch.sh\n\n" >&2; \
		printf "Without it the generator's own tests still ran and passed, but\n" >&2; \
		printf "the table diff - which is what this gate is for - compared\n" >&2; \
		printf "nothing. This used to print \"skipped\" and exit 0, so on every\n" >&2; \
		printf "fresh clone the committed tables went unchecked and the suite\n" >&2; \
		printf "was green either way.\n\n" >&2; \
		printf "If this machine genuinely cannot fetch it, drop the gate for the\n" >&2; \
		printf "run, so that the choice is visible in the command:\n\n" >&2; \
		printf "  make test TEST_GATES='\$$(filter-out check-unicode-tables,\$$(ALL_TEST_GATES))'\n\n" >&2; \
		exit 1; \
	fi; \
	tmp=$$(mktemp -d) || exit 1; \
	trap 'rm -rf "$$tmp"' EXIT; \
	mkdir -p "$$tmp/out"; \
	if ! python3 tools/unicode/gen_tables.py --out "$$tmp/out" >/dev/null 2>"$$tmp/err"; then \
		printf "\033[0;31m\n### The Unicode generator failed ###\033[0m\n" >&2; \
		cat "$$tmp/err" >&2; \
		exit 1; \
	fi; \
	if ! diff -ru $(UNICODE_TABLES) "$$tmp/out" >"$$tmp/diff" 2>&1; then \
		printf "\033[0;31m\n### The committed Unicode tables are stale ###\033[0m\n" >&2; \
		head -40 "$$tmp/diff" >&2; \
		printf "\nThe tables under $(UNICODE_TABLES) are committed so that a build needs\n" >&2; \
		printf "neither the network nor Python, which means they can drift from the\n" >&2; \
		printf "generator that is supposed to produce them. Regenerate with:\n" >&2; \
		printf "  tools/unicode/gen_tables.py\n" >&2; \
		printf "See documentation/unicode.md section 4.\n" >&2; \
		exit 1; \
	fi; \
	printf "\033[0;32mUnicode tables are byte-identical to the generator's output (UCD $(UCD_VERSION)).\033[0m\n"

check-symbols: ## Fail if any exported symbol lacks the version namespace
check-symbols: $(APP_DIR)/$(TARGET)
ifeq ($(OS_NAME), Linux)
	@leaked=$$(nm -D --defined-only $(APP_DIR)/$(TARGET) \
		| awk '$$2 ~ /^[TDBR]$$/ {print $$3}' \
		| grep -v '^$(LIBVER_SYMBOL)_' | grep -v '^_' || true); \
	if [ -n "$$leaked" ]; then \
		printf "\033[0;31m\n### Exported symbols missing the $(LIBVER_SYMBOL)_ namespace ###\033[0m\n" >&2; \
		printf "%s\n" "$$leaked" >&2; \
		printf "\nEach needs a '#define <name> GHOTIIO_REGEX(<name>)' line in namespace.h.\n" >&2; \
		printf "An un-namespaced export lets a process holding two versions of\n" >&2; \
		printf "this library bind a caller to the wrong implementation.\n" >&2; \
		exit 1; \
	fi
	@printf "\033[0;32mEvery exported symbol carries the $(LIBVER_SYMBOL)_ namespace.\033[0m\n"
else
# Only the sweep above is platform-bound: it reads `nm -D` on the built .so.
# The three checks below are `find`/`awk`/`grep` over source text and have
# nothing to do with the OS, but they sat inside this conditional and so did
# not run at all off Linux - where a missing GRX_API is exactly the kind of
# thing that gets written and not noticed, because the developer's own suite
# said "skipped (Linux only)" and exited 0.
	@printf "check-symbols: the exported-symbol sweep needs nm and is skipped on $(OS_NAME); the three source checks still run.\n"
endif
	@unexported=$$(find include -name '*.h' -exec awk '/^#if DOXYGEN/{d=1} d==0 && /^[a-z_][A-Za-z0-9_ ]*\**[[:space:]]*grx_[a-z0-9_]+[[:space:]]*\(/{print FILENAME": "$$0} /^#endif/{d=0}' {} + \
		| grep -vE 'typedef|static inline' || true); \
	if [ -n "$$unexported" ]; then \
		printf "\033[0;31m\n### Public declarations without GRX_API ###\033[0m\n" >&2; \
		printf "%s\n" "$$unexported" >&2; \
		printf "\nThese are hidden in the shared library. The tests link the archive and\n" >&2; \
		printf "would not notice; a consumer gets an undefined reference.\n" >&2; \
		exit 1; \
	fi
	@split=$$(nm -D --undefined-only $(APP_DIR)/$(TARGET) \
		| awk '{print $$2}' | grep '^$(LIBVER_SYMBOL)_' || true); \
	if [ -n "$$split" ]; then \
		printf "\033[0;31m\n### Renamed but undefined - a split symbol ###\033[0m\n" >&2; \
		printf "%s\n" "$$split" >&2; \
		printf "\nA translation unit referenced the namespaced name while the one that\n" >&2; \
		printf "defines it did not see the rename - usually an internal header that\n" >&2; \
		printf "declares or defines something without including macros.h first.\n" >&2; \
		exit 1; \
	fi
	@nomacros=$$(find include src -name '*.h' \
		! -name 'libver.h' ! -name 'libver_gen.h' ! -name 'namespace.h' ! -name 'macros.h' \
		-exec grep -L '#include <ghoti.io/regex/macros.h>' {} + || true); \
	if [ -n "$$nomacros" ]; then \
		printf "\033[0;31m\n### Headers that do not include macros.h ###\033[0m\n" >&2; \
		printf "%s\n" "$$nomacros" >&2; \
		printf "\nEvery header must include <ghoti.io/regex/macros.h> before it declares\n" >&2; \
		printf "anything, so that the renames in namespace.h are already in effect. A\n" >&2; \
		printf "header that skips it can name a type before that type has been renamed,\n" >&2; \
		printf "producing two different types under one spelling.\n" >&2; \
		exit 1; \
	fi
	@badguards=$$(find include src -name '*.h' -exec awk 'FNR==1{d=0} !d && /^#ifndef/{print $$2; d=1}' {} + \
		| awk '$$1 !~ /^GHOTI_IO_GRX_/ {print $$1}' || true); \
	if [ -n "$$badguards" ]; then \
		printf "\033[0;31m\n### Include guards with the wrong prefix ###\033[0m\n" >&2; \
		printf "%s\n" "$$badguards" >&2; \
		printf "\nGuards mirror the path: GHOTI_IO_GRX_<PATH>_H. A guard without the\n" >&2; \
		printf "library token is one rename away from colliding with another library's.\n" >&2; \
		exit 1; \
	fi
	@dupguards=$$(find include src -name '*.h' -exec awk 'FNR==1{d=0} !d && /^#ifndef/{print $$2; d=1}' {} + \
		| sort | uniq -d || true); \
	if [ -n "$$dupguards" ]; then \
		printf "\033[0;31m\n### Headers sharing an include guard ###\033[0m\n" >&2; \
		printf "%s\n" "$$dupguards" >&2; \
		printf "\nTwo headers with one guard means whichever is included second is\n" >&2; \
		printf "silently empty. Guards mirror the path: GHOTI_IO_GRX_<PATH>_H.\n" >&2; \
		exit 1; \
	fi
	@printf "\033[0;32mEvery public declaration carries GRX_API.\033[0m\n"
	@printf "\033[0;32mEvery header includes macros.h.\033[0m\n"
	@printf "\033[0;32mEvery include guard is unique and correctly prefixed.\033[0m\n"

check-aliasing: ## Fail if the strict-aliasing warning is no longer armed
# $(ALIASING_CFLAGS) detects the violations; this proves it can still detect
# one. The flags live in CFLAGS under -Werror, so a real violation fails the
# build and no sweep is needed - but a DISARMED warning fails nothing and
# looks exactly like a clean library. This library compiles clean at level 1
# today, which means every single thing the gate has to say is said by
# whether it can still refuse a violation it plants itself.
#
# Deliberately the real $(CFLAGS), not a copy. A control compiled with flags
# written out beside it proves those flags work, which is not the question.
#
# THE SHAPE OF THE CONTROL IS LOAD-BEARING. What each level diagnoses depends
# on the violation, and only some shapes separate level 1 from the rest.
# Measured here with this tree's cc (Debian gcc 14.2.0) at -O2, counts of the
# diagnostic:
#
#                                              L0  L1  L2  L3
#   *(int *)&obj      known object, in place    0   1   1   1
#   int *p = (int *)&obj; *p                    0   1   1   0
#   int *p = (int *)f; *p   f a PARAMETER       0   1   0   0   <- this one
#   punning through a void *                    0   0   0   0
#
# Two axes: taking the address of an object the compiler can see is what
# level 2 needs, and routing the cast through a separate pointer variable is
# what defeats level 3.
#
# THE REQUIREMENT, for anyone changing the level or the control: a control
# for a gate at level N must be caught at N and MISSED at N+1. A control that
# survives into the weaker level still passes after the gate has silently
# fallen back to it, which is indistinguishable from working. This control is
# a parameter cast through a variable - caught at 1, missed at 2 and 3 - so
# it certifies level 1 specifically. Raise the level and it must be
# respelled, or the gate passes green while asserting nothing. The row to
# respell it to is the second: the known object through a pointer variable is
# the only shape that certifies "2 and not 3". The first row is useless as a
# probe at any level, because it fires from 1 upward and so distinguishes
# nothing - which is the trap, since it is also the most natural way to write
# a type pun. The last row is the standing limit: no level catches punning
# through a void *, so a clean build is not evidence about that class at all.
#
# The warning is a gcc diagnostic. clang accepts -Wstrict-aliasing=0, =1 and
# =2 in silence and implements nothing behind them - measured here: the
# control passes clang at every level it accepts, and =3 it rejects outright
# as an unknown option. So `make CC=clang` reaches this gate with the
# aliasing flags on every compile line and no aliasing coverage behind them.
# That is a true failure and the gate reports it, but the cause is the
# compiler rather than the flags, so the message separates the two.
# clang accepts -Wstrict-aliasing and implements nothing, so under clang the
# planted violation can never be reported and the gate would fail for a reason
# that says nothing about the code. It is skipped there, by name, and only
# there: the gcc build is the instrument.
ifneq ($(findstring clang,$(shell $(CC) --version 2>/dev/null)),)
check-aliasing: $(LIBVER_GEN)
	@printf 'check-aliasing: skipped under clang, which does not implement -Wstrict-aliasing; the gcc build is the gate\n'
else
check-aliasing: $(LIBVER_GEN)
	@mkdir -p $(BUILD_DIR)
	@printf '%s\n' \
		'#include <stdint.h>' \
		'int32_t grx_alias_control(float * f) {' \
		'  int32_t * p = (int32_t *)f;' \
		'  *f = 1.0f;' \
		'  return *p;' \
		'}' > $(BUILD_DIR)/alias_control.c
# qrc below is read on the same line the compiler runs on, and must stay
# there. Any $(...) evaluated in between - including one building the very
# message that reports the status - replaces $? with the subshell's, and the
# clang branch stops being selected. Adding a substitution to the lines above
# it looks like editing prose.
	@if $(CC) $(CFLAGS) $(INCLUDE) -fsyntax-only \
			$(BUILD_DIR)/alias_control.c 2> $(BUILD_DIR)/alias_control.log; then \
		qout=$$($(CC) -Q --help=warnings $(CFLAGS) 2>/dev/null); qrc=$$?; \
		lvl=$$(printf '%s\n' "$$qout" \
			| awk '/-Wstrict-aliasing=<0,3>/ { print $$2 }'); \
		printf "\033[0;31mcheck-aliasing: %s accepted a planted type-punning violation, so this build has no aliasing coverage.\033[0m\n" "$$($(CC) --version 2>/dev/null | head -1)" >&2; \
		if [ -z "$$lvl" ] && [ "$$qrc" = "0" ]; then \
			printf '%s\n' \
				'  -Q --help=warnings succeeded and named no -Wstrict-aliasing level at all, which is' \
				'  neither compiler behaviour seen here. Do NOT read this as the clang case: check what' \
				'  CFLAGS was actually passed before concluding anything about the warning.' >&2; \
		elif [ -z "$$lvl" ]; then \
			printf '%s\n' \
				'  This compiler would not report an effective -Wstrict-aliasing level, which gcc gives' \
				'  through -Q --help=warnings. Expect clang: it accepts -fstrict-aliasing' \
				'  -Wstrict-aliasing=1 in silence and implements no such diagnostic, so the flags ride' \
				'  every compile line of a clang build while detecting nothing. regex aliasing coverage' \
				'  is gcc-only, and a clang run does not have it.' >&2; \
		elif [ "$$lvl" = "1" ]; then \
			printf '%s\n' \
				'  The effective level is 1, which is the level that catches this violation. So the' \
				'  flags are right and the compiler is not implementing them - that is clang, which' \
				'  accepts -Wstrict-aliasing=1 in silence. regex aliasing coverage is gcc-only.' >&2; \
		else \
			printf '  The effective -Wstrict-aliasing level is %s, and only level 1 diagnoses this control.\n' "$$lvl" >&2; \
			printf '%s\n' \
				'  Levels 0, 2 and 3 are all silent on it, measured against this same file - so the' \
				'  warning is at the WRONG LEVEL rather than missing, and ALIASING_CFLAGS is likely' \
				'  untouched. What overrides it is a later EXPLICIT level, since an explicit level beats' \
				'  the 3 that -Wall implies from either side. CFLAGS ends with EXTRA_CFLAGS, so' \
				'  EXTRA_CFLAGS=-Wstrict-aliasing=3 does exactly this. Note that 3 is also what -Wall' \
				'  implies on its own, so a level of 3 is equally what removing ALIASING_CFLAGS looks' \
				'  like; 0 and 2 can only have been asked for.' >&2; \
		fi; \
		exit 1; \
	fi
# A compile that failed for some other reason - a missing header, a typo in
# the printf above - would otherwise read as the gate passing, since the
# `if` only asks whether the compiler was happy.
	@if ! grep -q 'strict-aliasing' $(BUILD_DIR)/alias_control.log; then \
		printf "\033[0;31mcheck-aliasing: the control failed to compile, but not for aliasing - so this says nothing about whether the warning is armed:\033[0m\n" >&2; \
		cat $(BUILD_DIR)/alias_control.log >&2; \
		exit 1; \
	fi
	@printf "\033[0;32mA planted type-punning violation is still refused by the library's own flags.\033[0m\n"
endif

# The programs are a target beside the gates, not the recipe of `test`: make does not run the recipe of a target one of
# whose prerequisites failed, with -k either, so one failing gate used to leave every test program unrun. With `make -k
# test` the programs now run whatever a gate does, and `test` fails if either does. .WAIT keeps them after the gates under
# -j; a make older than 4.4 takes it for the empty target it is here.
.PHONY: run-tests .WAIT
.WAIT:

test: ## Make and run the unit tests
test: $(APP_DIR)/$(TARGET) $(TEST_EXECUTABLES) $(TEST_GATES) .WAIT run-tests

# The loop used to end with the test run itself, so the recipe exited with the
# status of the LAST binary and every failure before it printed and was
# discarded - `make test` reported success with a failing suite. Verified by
# breaking an early test deliberately: the suite exited 0. compress carries
# the same comment, having been fixed first; this is that fix swept here.
#
# Failures are collected rather than stopping at the first, so one run names
# every suite that failed.
run-tests: $(APP_DIR)/$(TARGET) $(TEST_EXECUTABLES)
	@failed=""; \
	for test_exe in $(TEST_EXECUTABLES); do \
		test_name=$$(basename $$test_exe $(EXE_EXTENSION)); \
		printf "\033[0;30;43m\n"; \
		printf "############################\n"; \
		printf "### Running %s tests ###\n" "$$test_name"; \
		printf "############################"; \
		printf "\033[0m\n\n"; \
		if ! LD_LIBRARY_PATH="$(TEST_LD_PATH)" $$test_exe --gtest_brief=1; then \
			failed="$$failed $$test_name"; \
		fi; \
	done; \
	if [ -n "$$failed" ]; then \
		printf "\033[0;31m\n### Failing suites:%s ###\033[0m\n" "$$failed" >&2; \
		exit 1; \
	fi

test-quiet: ## Run tests with minimal output (one line per test suite)
test-quiet: $(APP_DIR)/$(TARGET) $(TEST_EXECUTABLES) $(TEST_GATES)
	@total_tests=0; total_passed=0; total_failed=0; total_time=0; failed_suites=""; \
	failed_count=0; \
	printf "\n\033[1;36m%-30s %8s %10s %s\033[0m\n" "Test Suite" "Tests" "Time" "Status"; \
	printf "\033[1;36m%-30s %8s %10s %s\033[0m\n" "------------------------------" "--------" "----------" "------"; \
	for test_exe in $(TEST_EXECUTABLES); do \
		test_name=$$(basename $$test_exe $(EXE_EXTENSION)); \
		output=$$(LD_LIBRARY_PATH="$(TEST_LD_PATH)" $$test_exe --gtest_brief=1 2>&1); \
		exit_code=$$?; \
		num_tests=$$(echo "$$output" | grep -oP '\[\s*=+\s*\]\s*\K\d+(?=\s+tests?)' | head -1); \
		time_ms=$$(echo "$$output" | grep -oP '\(\K\d+(?=\s*ms\s*total\))' | head -1); \
		[ -z "$$num_tests" ] && num_tests=0; \
		[ -z "$$time_ms" ] && time_ms=0; \
		total_tests=$$((total_tests + num_tests)); \
		total_time=$$((total_time + time_ms)); \
		if [ $$exit_code -eq 0 ]; then \
			total_passed=$$((total_passed + num_tests)); \
			printf "%-30s %8d %8dms \033[0;32mPASS\033[0m\n" "$$test_name" "$$num_tests" "$$time_ms"; \
		else \
			failures=$$(echo "$$output" | grep -oP '\[\s*FAILED\s*\]\s*\K\d+' | head -1); \
			[ -z "$$failures" ] && failures=$$num_tests; \
			total_failed=$$((total_failed + failures)); \
			failed_count=$$((failed_count + 1)); \
			total_passed=$$((total_passed + num_tests - failures)); \
			printf "%-30s %8d %8dms \033[0;31mFAIL\033[0m\n" "$$test_name" "$$num_tests" "$$time_ms"; \
			failed_suites="$$failed_suites\n\033[0;31m=== $$test_name FAILURES ===\033[0m\n$$output\n"; \
		fi; \
	done; \
	printf "\033[1;36m%-30s %8s %10s %s\033[0m\n" "------------------------------" "--------" "----------" "------"; \
	if [ $$failed_count -eq 0 ]; then \
		printf "\033[0;32m%-30s %8d %6dms PASS\033[0m\n\n" "TOTAL" "$$total_tests" "$$total_time"; \
	else \
		printf "\033[0;31m%-30s %8d %6dms FAIL (%d failed in %d suites)\033[0m\n" "TOTAL" "$$total_tests" "$$total_time" "$$total_failed" "$$failed_count"; \
		printf "$$failed_suites\n"; \
		exit 1; \
	fi

# The verdict is `failed_count`, which counts *suites that exited non-zero*,
# and not `total_failed`, which counts the failing assertions the output
# reported. A suite that segfaults reports neither a test count nor a
# `[  FAILED  ]` line, so `total_failed` gained nothing from it and the
# whole run printed PASS and exited 0 - with the crashed suite's own line
# right there saying FAIL. Found by a NULL in a name table, which crashed
# testIr and left `make test-quiet` green; `make test` exited 2 throughout,
# so the two spellings disagreed about whether the suite passed. The count
# is a report and the exit status is the verdict, and only one of them can
# be the gate.

test-valgrind: ## Run all tests under valgrind (Linux only)
test-valgrind: $(APP_DIR)/$(TARGET) $(TEST_EXECUTABLES) $(TEST_GATES)
ifeq ($(OS_NAME), Linux)
	@failed=""; \
	for test_exe in $(TEST_EXECUTABLES); do \
		test_name=$$(basename $$test_exe $(EXE_EXTENSION)); \
		printf "\033[0;30;43m\n"; \
		printf "############################\n"; \
		printf "### Running %s tests under Valgrind ###\n" "$$test_name"; \
		printf "############################"; \
		printf "\033[0m\n\n"; \
		if ! LD_LIBRARY_PATH="$(TEST_LD_PATH)" valgrind $(VALGRIND_FLAGS) $$test_exe --gtest_brief=1; then \
			failed="$$failed $$test_name"; \
		fi; \
	done; \
	if [ -n "$$failed" ]; then \
		printf "\033[0;31m\n### Valgrind found errors in:%s ###\033[0m\n" "$$failed" >&2; \
		exit 1; \
	fi
else
	@printf "\033[0;31m\nValgrind is only available on Linux\n\033[0m\n"
	@exit 1
endif

# test-valgrind-quiet passes only when both the tests pass and Valgrind is
# clean, so a FAIL here can mean an assertion failure even with no leaks.
test-valgrind-quiet: ## Run tests under valgrind with minimal output (Linux only)
test-valgrind-quiet: $(APP_DIR)/$(TARGET) $(TEST_EXECUTABLES) $(TEST_GATES)
ifeq ($(OS_NAME), Linux)
	@total_tests=0; total_failed=0; total_time=0; failed_suites=""; \
	printf "\n\033[1;35m%-30s %8s %10s %s\033[0m\n" "Test Suite (Valgrind)" "Tests" "Time" "Status"; \
	printf "\033[1;35m%-30s %8s %10s %s\033[0m\n" "------------------------------" "--------" "----------" "------"; \
	for test_exe in $(TEST_EXECUTABLES); do \
		test_name=$$(basename $$test_exe $(EXE_EXTENSION)); \
		output=$$(LD_LIBRARY_PATH="$(TEST_LD_PATH)" valgrind $(VALGRIND_FLAGS) $$test_exe --gtest_brief=1 2>&1); \
		exit_code=$$?; \
		num_tests=$$(echo "$$output" | grep -oP '\[\s*=+\s*\]\s*\K\d+(?=\s+tests?)' | head -1); \
		time_ms=$$(echo "$$output" | grep -oP '\(\K\d+(?=\s*ms\s*total\))' | head -1); \
		[ -z "$$num_tests" ] && num_tests=0; \
		[ -z "$$time_ms" ] && time_ms=0; \
		total_tests=$$((total_tests + num_tests)); \
		total_time=$$((total_time + time_ms)); \
		has_leak=$$(echo "$$output" | grep -c "are definitely lost\|are indirectly lost\|are possibly lost" || true); \
		if [ $$exit_code -eq 0 ] && [ $$has_leak -eq 0 ]; then \
			printf "%-30s %8d %8dms \033[0;32mPASS\033[0m\n" "$$test_name" "$$num_tests" "$$time_ms"; \
		else \
			if [ $$has_leak -gt 0 ]; then status_msg="LEAK"; else status_msg="FAIL"; fi; \
			total_failed=$$((total_failed + 1)); \
			printf "%-30s %8d %8dms \033[0;31m%s\033[0m\n" "$$test_name" "$$num_tests" "$$time_ms" "$$status_msg"; \
			failed_suites="$$failed_suites\n\033[0;31m=== $$test_name FAILURES ===\033[0m\n$$output\n"; \
		fi; \
	done; \
	printf "\033[1;35m%-30s %8s %10s %s\033[0m\n" "------------------------------" "--------" "----------" "------"; \
	if [ $$total_failed -eq 0 ]; then \
		printf "\033[0;32m%-30s %8d %6dms PASS\033[0m\n\n" "TOTAL" "$$total_tests" "$$total_time"; \
	else \
		printf "\033[0;31m%-30s %8d %6dms FAIL (%d suites)\033[0m\n" "TOTAL" "$$total_tests" "$$total_time" "$$total_failed"; \
		printf "$$failed_suites\n"; \
		exit 1; \
	fi
else
	@printf "\033[0;31m\nValgrind is only available on Linux\n\033[0m\n"
	@exit 1
endif

####################################################################
# Sanitizer build (ASan + UBSan): separate build dir, run the test suite
####################################################################
# -fno-sanitize-recover=undefined because UBSan is *recoverable* by default:
# without it a violation prints "runtime error: ..." and the process exits 0,
# so the suite reports clean with undefined behaviour in its own log. Verified
# by injecting a signed overflow: it printed and the build passed. The runtime
# options below say the same thing a second way, for a binary run by hand.
# GRX_SANITIZERS is for the tests that measure *time*. A sanitized build is
# about four times slower, so a wall clock bound that is right for a release
# build fails here for a reason that is not a defect. The tests that care
# scale their budget by it rather than being loosened for everybody.
#
# UBSAN_CHECKS is one list feeding both `-fsanitize=` and
# `-fno-sanitize-recover=`, because those two are the halves of one decision
# and writing them separately is how they drift: a check that is *on* and
# still recoverable prints its diagnostic and exits 0, which is the failure
# this block already exists to prevent, wearing a different name.
#
# `float-cast-overflow` is named because gcc's `undefined` group does not
# contain it and clang's does. Converting a float that does not fit an
# integer is undefined behaviour, and under gcc - which is what builds
# `make test-asan` here - nothing was watching for it. Measured rather than
# read: `(int)1e30` with the old flags printed -2147483648 and exited 0;
# with the check on but only `-fno-sanitize-recover=undefined` it printed
# the diagnostic and *still* exited 0; with both halves naming it, it exits
# 1. `bounds-strict` and `pointer-overflow` are already inside gcc 14.2's
# `undefined` and add nothing. `float-divide-by-zero` is deliberately left
# out: IEEE defines it, and it would fire on correct code that records an
# infinity.
UBSAN_CHECKS := undefined,float-cast-overflow
ASAN_UBSAN_FLAGS := -fsanitize=address,$(UBSAN_CHECKS) -fno-sanitize-recover=$(UBSAN_CHECKS) -fno-omit-frame-pointer -g -DGRX_SANITIZERS=1
ASAN_BUILD_DIR := ./build/$(BUILD)-asan
ASAN_OBJ_DIR := $(ASAN_BUILD_DIR)/objects
ASAN_FLAGS_STAMP := $(ASAN_OBJ_DIR)/.flags
ASAN_APP_DIR := $(ASAN_BUILD_DIR)/apps

ASAN_LIBOBJECTS := $(patsubst src/%.c,$(ASAN_OBJ_DIR)/%.o,$(SOURCES))
ASAN_TEST_HELPER_OBJ := $(patsubst tests/%.cpp,$(ASAN_OBJ_DIR)/tests/%.o,$(TEST_HELPER_SRC))
ASAN_TARGET := $(BASE_NAME_PREFIX)-asan.$(LIB_EXTENSION)
ASAN_REGEXLIBRARY := -L $(ASAN_APP_DIR) -l$(SUITE)-$(PROJECT)$(BRANCH)-asan

# The sanitizer gate *inherits* $(CFLAGS), so it moved from -O0 to -O2 with
# the release build on 2026-09-23 rather than by anyone deciding it should.
# Measured after the move: 38 C translation units at -O2, 32 C++ at -O1, 70
# compile lines, counts summing to the line count.
#
# Left inherited rather than pinned, because the change asked for was the
# release level and pinning would be a second, unasked-for decision. Two
# things a later reader should weigh before leaving it that way:
#
#   - The fuzz build pins its own -O1 (see FUZZ_SAN), so after this change
#     the sanitizer gate and the fuzzers no longer run on the same codegen.
#     A finding in one need not reproduce in the other.
#   - Inheriting was argued for on the ground that latent UB is inert at -O0
#     and live at -O2, so the gate should run at what ships. That is true of
#     the *optimizer* and says nothing about what the sanitizer detects:
#     text measured gcc 14.2 catching heap-use-after-free, stack overflow,
#     signed overflow and float-cast overflow at both -O1 and -O2, and
#     strict-aliasing violations at neither. Aliasing was the named hazard,
#     and no level of this toolchain's sanitizers sees it.
#
# If this is ever pinned, remove $(ASAN_BUILD_DIR) by hand in the same
# change: nothing in the sanitizer flags is a prerequisite of these objects,
# so editing ASAN_UBSAN_FLAGS alone would relink objects built at the old
# level. Editing *this file* is covered - every object rule depends on it.
ASAN_CFLAGS := $(CFLAGS) $(ASAN_UBSAN_FLAGS) -DGRX_BUILD -DGRX_TEST_BUILD
ASAN_CXXFLAGS := $(CXXFLAGS) $(ASAN_UBSAN_FLAGS)
ASAN_LDFLAGS := $(LDFLAGS) $(ASAN_UBSAN_FLAGS)
ifeq ($(UNAME_S), Linux)
	ASAN_CFLAGS += -fPIC
endif

# -MMD -MP here for the same reason as the release build, and it was missing:
# without it a change to a header did not rebuild these objects, so
# `make test-asan` ran the previous build's code. Found when two diagnostics
# were added to an enum and the sanitizer suite failed against a table it had
# compiled before they existed. A stale sanitizer build is worse than no
# sanitizer build, because it reports on something other than the tree.
$(ASAN_OBJ_DIR)/%.o: src/%.c $(ASAN_FLAGS_STAMP) | $(LIBVER_GEN)
	@printf "\n### Compiling (ASan+UBSan): $< ###\n"
	@mkdir -p $(@D)
	$(CC) $(ASAN_CFLAGS) $(INCLUDE) -c $< -MMD -MP -MF $(@:.o=.d) -o $@

$(ASAN_APP_DIR)/$(ASAN_TARGET): $(ASAN_LIBOBJECTS)
	@printf "\n### Linking ASan+UBSan Regex Library ###\n"
	@mkdir -p $(@D)
	$(CXX) $(ASAN_CXXFLAGS) -shared -o $@ $^ $(ASAN_LDFLAGS) $(CUTIL_LIBS) \
		$(UNICODE_LIBS)

$(ASAN_OBJ_DIR)/tests/%.o: tests/%.cpp $(ASAN_FLAGS_STAMP) | $(LIBVER_GEN)
	@printf "\n### Compiling ASan Test: $* ###\n"
	@mkdir -p $(@D)
	$(CXX) $(ASAN_CXXFLAGS) $(INCLUDE) -Itests -DGRX_TEST_DATA=\"$(TEST_DATA)\" -DGRX_REPO_ROOT=\"$(REGEX_ROOT)\" -c $< -MMD -MP -MF $(@:.o=.d) -o $@

$(ASAN_OBJ_DIR)/tests/%.o: tests/conformance/%.cpp $(ASAN_FLAGS_STAMP) | $(LIBVER_GEN)
	@printf "\n### Compiling ASan Test: $* ###\n"
	@mkdir -p $(@D)
	$(CXX) $(ASAN_CXXFLAGS) $(INCLUDE) -Itests -DGRX_TEST_DATA=\"$(TEST_DATA)\" -DGRX_REPO_ROOT=\"$(REGEX_ROOT)\" -c $< -MMD -MP -MF $(@:.o=.d) -o $@

$(ASAN_OBJ_DIR)/tests/%.o: tests/unit/%.cpp $(ASAN_FLAGS_STAMP) | $(LIBVER_GEN)
	@printf "\n### Compiling ASan Test: $* ###\n"
	@mkdir -p $(@D)
	$(CXX) $(ASAN_CXXFLAGS) $(INCLUDE) -Itests -DGRX_TEST_DATA=\"$(TEST_DATA)\" -DGRX_REPO_ROOT=\"$(REGEX_ROOT)\" -c $< -MMD -MP -MF $(@:.o=.d) -o $@

define asan-test-executable-rule
ASAN_TEST_OBJ_$1 := $(ASAN_OBJ_DIR)/tests/$(basename $(notdir $1)).o

$(ASAN_APP_DIR)/$2$(EXE_EXTENSION): $$(ASAN_TEST_OBJ_$1) $(ASAN_TEST_HELPER_OBJ) \
		$(ASAN_APP_DIR)/$(ASAN_TARGET)
	@printf "\n### Linking ASan Test: $2 ###\n"
	@mkdir -p $$(@D)
	$(CXX) $(ASAN_CXXFLAGS) -o $$@ $$(ASAN_TEST_OBJ_$1) $(ASAN_TEST_HELPER_OBJ) $(ASAN_LDFLAGS) $(ASAN_REGEXLIBRARY) $(CUTIL_LIBS) $(UNICODE_LIBS) $(TESTFLAGS)
endef

$(foreach pair,$(TEST_PAIRS),\
	$(eval $(call asan-test-executable-rule,$(word 1,$(subst |, ,$(pair))),$(word 2,$(subst |, ,$(pair))))))

ASAN_TEST_EXECUTABLES := $(addprefix $(ASAN_APP_DIR)/,$(addsuffix $(EXE_EXTENSION),$(TEST_NAMES)))

# The ASan+UBSan tree is built with its own flags (-O1 and the
# instrumentation), and with -Werror a warning that only those flags raise
# fails test-asan while `make test` passes; that went unseen until someone ran
# test-asan, because nothing else built the tree. test-asan is in ALL_TEST_GATES
# too, so this gate repeats its build; it is what still holds when a run drops
# test-asan from TEST_GATES (a machine without the ASan runtime). It builds every
# ASan+UBSan test program, the sanitized library objects, the test objects and
# the links, without running them: running is test-asan's job. Linux only,
# where the sanitizer is part of the toolchain.
check-sanitizer-build: ## Fail if the ASan+UBSan test programs stop building
ifeq ($(OS_NAME), Linux)
check-sanitizer-build: $(ASAN_TEST_EXECUTABLES)
	@printf 'The ASan+UBSan test programs build.\n'
else
	@printf 'check-sanitizer-build: skipped (Linux only)\n'
endif

# ASan insists on being the first library loaded. A desktop session that sets
# LD_PRELOAD for its own reasons (libgtk3-nocsd, for instance) puts something
# ahead of it and every sanitized binary refuses to start, so put the runtime
# back in front rather than discarding whatever the user had set.
ASAN_RUNTIME := $(shell $(CC) -print-file-name=libasan.so 2>/dev/null)
# clang links its ASan runtime into each program, and preloading the file named
# above (GCC's) beside it stops every one of them: under clang preload nothing.
ifneq ($(findstring clang,$(shell $(CC) --version 2>/dev/null)),)
ASAN_PRELOAD_RUNTIME :=
else
ASAN_PRELOAD_RUNTIME = $(ASAN_RUNTIME)
endif

test-asan: ## Build with ASan+UBSan and run the test suite
test-asan: $(ASAN_TEST_EXECUTABLES)
	@$(REQUIRE_ASAN_RUNTIME)
	@for test_exe in $(ASAN_TEST_EXECUTABLES); do \
		test_name=$$(basename $$test_exe $(EXE_EXTENSION)); \
		printf "\033[0;30;43m\n### Running %s (ASan+UBSan) ###\033[0m\n\n" "$$test_name"; \
		LD_PRELOAD="$(ASAN_PRELOAD_RUNTIME)$${LD_PRELOAD:+:$$LD_PRELOAD}" \
		LD_LIBRARY_PATH="$(ASAN_APP_DIR):$(LIB_INSTALL_PATH)/$(SUITE)" \
		ASAN_OPTIONS=detect_leaks=1:halt_on_error=1 \
		UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=1 \
			$$test_exe --gtest_brief=1 || exit 1; \
	done
	@printf "\033[0;32m\nASan+UBSan suite clean.\033[0m\n"

####################################################################
# examples/ and tools/ under the sanitizers
####################################################################

# Everything above builds src/ and tests/ twice - release and sanitized - and
# builds examples/ and tools/ exactly once, with the release compiler, and
# never runs them. So a memory defect in an example or an oracle driver
# passed the whole suite, which is not hypothetical: the first draft of
# split_by() in examples/linear_guarantee.c freed the GRX_Split and not the
# GRX_Regex, and it was caught by reading the function because nothing here
# could say so.
#
# These are compiled with $(CFLAGS) plus the sanitizer flags and nothing
# else, so a program here differs from the release build of the same source
# only by the sanitizers. In particular GRX_BUILD and GRX_TEST_BUILD are
# *not* defined, unlike $(ASAN_CFLAGS): an example is a consumer of the
# installed headers, and a gate that compiles it as though it were part of
# the library is measuring a translation unit no reader will ever have.
#
# `-MMD` on each, and $(ASAN_CONSUMER_CFLAGS) inside $(ASAN_FLAGS_STAMP)'s
# content at the end of this file, for the two reasons that are written down
# a page above: a build with no depfile does not notice a header change, and a
# stamp that does not record what the recipe expands does not notice a flag
# change. Both leave a *gate* reporting on code that is not in the tree.
ASAN_CONSUMER_CFLAGS := $(CFLAGS) $(ASAN_UBSAN_FLAGS)

$(ASAN_APP_DIR)/examples/%$(EXE_EXTENSION): examples/%.c \
		$(ASAN_APP_DIR)/$(ASAN_TARGET) $(ASAN_FLAGS_STAMP)
	@printf "\n### Compiling Example (ASan+UBSan): $* ###\n"
	@mkdir -p $(@D)
	$(CC) $(ASAN_CONSUMER_CFLAGS) $(INCLUDE) -MMD -MP -MF $@.d -o $@ $< \
		$(ASAN_LDFLAGS) $(ASAN_REGEXLIBRARY) $(CUTIL_LIBS) $(UNICODE_LIBS)

$(ASAN_APP_DIR)/tools/%$(EXE_EXTENSION): tools/oracle/%.c \
		$(ASAN_APP_DIR)/$(ASAN_TARGET) $(ASAN_FLAGS_STAMP)
	@printf "\n### Compiling Tool (ASan+UBSan): $* ###\n"
	@mkdir -p $(@D)
	$(CC) $(ASAN_CONSUMER_CFLAGS) $(INCLUDE) -MMD -MP -MF $@.d -o $@ $< \
		$(ASAN_LDFLAGS) $(ASAN_REGEXLIBRARY) $(CUTIL_LIBS) $(UNICODE_LIBS)

$(ASAN_APP_DIR)/tools/%$(EXE_EXTENSION): tools/limits/%.c \
		$(ASAN_APP_DIR)/$(ASAN_TARGET) $(ASAN_FLAGS_STAMP)
	@printf "\n### Compiling Tool (ASan+UBSan): $* ###\n"
	@mkdir -p $(@D)
	$(CC) $(ASAN_CONSUMER_CFLAGS) $(INCLUDE) -MMD -MP -MF $@.d -o $@ $< \
		$(ASAN_LDFLAGS) $(ASAN_REGEXLIBRARY) $(CUTIL_LIBS) $(UNICODE_LIBS)

# The two that link `text`, as specific rules for the same reason the release
# pair are: a specific rule beats a pattern rule and can add its flags.
$(ASAN_APP_DIR)/examples/json_schema_provider$(EXE_EXTENSION): \
		examples/json_schema_provider.c $(ASAN_APP_DIR)/$(ASAN_TARGET) \
		$(ASAN_FLAGS_STAMP)
	@printf "\n### Compiling Example (ASan+UBSan): json_schema_provider ###\n"
	@mkdir -p $(@D)
	$(CC) $(ASAN_CONSUMER_CFLAGS) $(INCLUDE) $(TEXT_CFLAGS) -MMD -MP -MF $@.d \
		-o $@ $< $(ASAN_LDFLAGS) $(ASAN_REGEXLIBRARY) $(CUTIL_LIBS) \
		$(UNICODE_LIBS) $(TEXT_LIBS)

$(ASAN_APP_DIR)/tools/%$(EXE_EXTENSION): tools/jsonschema/%.c \
		$(ASAN_APP_DIR)/$(ASAN_TARGET) $(ASAN_FLAGS_STAMP)
	@printf "\n### Compiling Tool (ASan+UBSan): $* ###\n"
	@mkdir -p $(@D)
	$(CC) $(ASAN_CONSUMER_CFLAGS) $(INCLUDE) $(TEXT_CFLAGS) -MMD -MP -MF $@.d \
		-o $@ $< $(ASAN_LDFLAGS) $(ASAN_REGEXLIBRARY) $(CUTIL_LIBS) \
		$(UNICODE_LIBS) $(TEXT_LIBS)

# The same source lists the release build uses, so what the gate is asked to
# cover cannot drift from what the build produces. The four oracle drivers
# held out of TOOL_SOURCES stay out: each is compiled inside the image that
# pins its reference and links nothing of ours, so there is nothing in one to
# sanitize.
ASAN_PROGRAM_SOURCES := $(EXAMPLE_SOURCES) $(TOOL_SOURCES)
ASAN_EXAMPLES := $(patsubst examples/%.c,\
	$(ASAN_APP_DIR)/examples/%$(EXE_EXTENSION),$(EXAMPLE_SOURCES))
ASAN_TOOLS := $(patsubst tools/oracle/%.c,\
	$(ASAN_APP_DIR)/tools/%$(EXE_EXTENSION),$(TOOL_SOURCES))
ASAN_TOOLS := $(patsubst tools/limits/%.c,\
	$(ASAN_APP_DIR)/tools/%$(EXE_EXTENSION),$(ASAN_TOOLS))
# json_schema_provider and grx_json_schema are in the denominator whether or
# not `text` is here: a configuration that cannot build one has a case that
# says "skipped", which is a different report from having no case.
ASAN_PROGRAM_SOURCES += $(TEXT_EXAMPLE_SOURCES) $(JSONSCHEMA_TOOL_SOURCES)
ifdef HAVE_TEXT
ASAN_EXAMPLES += $(patsubst examples/%.c,\
	$(ASAN_APP_DIR)/examples/%$(EXE_EXTENSION),$(TEXT_EXAMPLE_SOURCES))
ASAN_TOOLS += $(patsubst tools/jsonschema/%.c,\
	$(ASAN_APP_DIR)/tools/%$(EXE_EXTENSION),$(JSONSCHEMA_TOOL_SOURCES))
endif

check-programs: ## Fail if an example or tool is unclean under the sanitizers
check-programs: $(ASAN_EXAMPLES) $(ASAN_TOOLS)
	@$(REQUIRE_ASAN_RUNTIME)
	@sh tools/check_programs.sh \
		--bindir $(ASAN_APP_DIR) \
		--asan-runtime "$(or $(ASAN_PRELOAD_RUNTIME),none)" \
		--ld-path "$(ASAN_APP_DIR):$(LIB_INSTALL_PATH)/$(SUITE)" \
		--sources "$(ASAN_PROGRAM_SOURCES)" \
		--built "$(notdir $(ASAN_EXAMPLES) $(ASAN_TOOLS))"

####################################################################
# Fuzzing (libFuzzer)
####################################################################
#
# The library is rebuilt with -fsanitize=fuzzer-no-link rather than linking the
# ordinary shared library. That matters: libFuzzer steers its mutations by the
# coverage it observes, and a harness linked against an uninstrumented library
# sees none of the parser's branches, which leaves it generating random input
# rather than exploring the format.
FUZZ_CC ?= clang
FUZZ_CXX ?= clang++
FUZZ_CC_OK := $(shell which $(FUZZ_CC) 2>/dev/null)
# -fno-sanitize-recover=undefined for the same reason the ASan build has it,
# and it matters more here: a recoverable UBSan diagnostic is not a crash, so
# libFuzzer prints it once, keeps going, writes no artifact and exits 0. A
# fuzzer that finds undefined behaviour and discards it is worse than no
# fuzzer. Verified by injecting a signed overflow on a reachable input.
# The same list, so the fuzzer and the suite cannot disagree about what
# counts as undefined. clang already has `float-cast-overflow` inside
# `undefined`, so naming it changes nothing here and keeps one definition.
# $(ALIASING_ASSUME_CFLAGS) so that the fuzz tree compiles the library under
# the same optimiser assumption the shipped one does. Only the assume half:
# the fuzz compile line carries -w, so it is not a warning gate and the
# -Wstrict-aliasing level would be discarded. FUZZ_CC is overridable and
# clang defaults the assumption on from -O1, so naming it changes nothing
# for the default clang tree and everything for a fuzz tree someone points
# at gcc, which is off at -O1. The name is what makes that not matter.
FUZZ_SAN := -fsanitize=address,$(UBSAN_CHECKS) -fno-sanitize-recover=$(UBSAN_CHECKS) -fno-omit-frame-pointer -g -O1 $(ALIASING_ASSUME_CFLAGS)
FUZZ_LIB_FLAGS := $(FUZZ_SAN) -fsanitize=fuzzer-no-link
FUZZ_BIN_FLAGS := $(FUZZ_SAN) -fsanitize=fuzzer
FUZZ_DIR := $(BUILD_DIR)/fuzz
FUZZ_OBJ_DIR := $(FUZZ_DIR)/objects
FUZZ_FLAGS_STAMP := $(FUZZ_OBJ_DIR)/.flags
FUZZ_APP_DIR := $(FUZZ_DIR)/apps
FUZZ_OBJECTS := $(patsubst src/%.c,$(FUZZ_OBJ_DIR)/%.o,$(SOURCES))
FUZZ_CORPUS := tests/fuzz/corpus

# A smoke-test length by default; for a real campaign: make fuzz FUZZ_TIME=3600
FUZZ_TIME ?= 60

# The longest input libFuzzer may build.
#
# It was libFuzzer's own default of 4096 until it was checked, which meant no
# pattern over 4 KB and no subject over 4 KB had ever been fuzzed, against a
# max_pattern_length of 65,536. 64 KB is that limit, so the harness can reach
# the refusal as well as everything under it. It costs less throughput than
# it looks: every harness caps max_steps well below the default, so a long
# subject ends at the step limit rather than scanning to the end.
FUZZ_MAX_LEN ?= 65536

# libFuzzer grows its inputs from short to long over the course of a run, so
# a run that ends in minutes never reaches FUZZ_MAX_LEN. `fuzz-long-<h>`
# turns that off and generates at the full length from the first input. The
# two are complementary and neither replaces the other: length control is
# what makes a short run find shallow bugs quickly, and turning it off is the
# only way the long end is ever reached.
FUZZ_LEN_CONTROL ?= 1

$(FUZZ_OBJ_DIR)/%.o: src/%.c $(FUZZ_FLAGS_STAMP) | $(LIBVER_GEN)
	@mkdir -p $(@D)
	@$(FUZZ_CC) $(FUZZ_LIB_FLAGS) -std=c17 -w $(INCLUDE) -c $< -MMD -MP -MF $(@:.o=.d) -o $@

# $1 = harness basename (fuzz_obj), $2 = target suffix (obj)
define fuzz-rule
fuzz-$2: ## Build the $2 fuzz harness (requires clang)
fuzz-$2: $$(FUZZ_APP_DIR)/$1

$$(FUZZ_APP_DIR)/$1: tests/fuzz/$1.cpp $$(FUZZ_OBJECTS)
	@if [ -z "$$(FUZZ_CC_OK)" ]; then \
		echo "fuzzing requires $$(FUZZ_CXX); install clang or set FUZZ_CC/FUZZ_CXX"; \
		exit 1; \
	fi
	@mkdir -p $$(@D) $$(FUZZ_CORPUS)/$2
	@printf "\n### Building fuzz harness: $1 ###\n"
	$$(FUZZ_CXX) $$(FUZZ_BIN_FLAGS) -std=c++20 -w $$(INCLUDE) \
		-o $$@ $$< $$(FUZZ_OBJECTS) $(CUTIL_LIBS) $(UNICODE_LIBS)

fuzz-run-$2: ## Run the $2 fuzzer for $$(FUZZ_TIME) seconds
fuzz-run-$2: $$(FUZZ_APP_DIR)/$1
	@mkdir -p $$(FUZZ_CORPUS)/$2
	@printf "\n### Fuzzing $2 for $$(FUZZ_TIME)s ###\n"
	@LD_LIBRARY_PATH="$(TEST_LD_PATH)" $$(FUZZ_APP_DIR)/$1 $$(FUZZ_CORPUS)/$2 \
		-max_total_time=$$(FUZZ_TIME) -max_len=$$(FUZZ_MAX_LEN) \
		-len_control=$$(FUZZ_LEN_CONTROL) -print_final_stats=1

fuzz-long-$2: ## Run the $2 fuzzer at FUZZ_MAX_LEN from the first input
fuzz-long-$2: $$(FUZZ_APP_DIR)/$1
	@mkdir -p $$(FUZZ_CORPUS)/$2
	@printf "\n### Fuzzing $2 for $$(FUZZ_TIME)s at up to $$(FUZZ_MAX_LEN) bytes ###\n"
	@LD_LIBRARY_PATH="$(TEST_LD_PATH)" $$(FUZZ_APP_DIR)/$1 $$(FUZZ_CORPUS)/$2 \
		-max_total_time=$$(FUZZ_TIME) -max_len=$$(FUZZ_MAX_LEN) \
		-len_control=0 -print_final_stats=1
endef

$(eval $(call fuzz-rule,fuzz_pattern,pattern))
$(eval $(call fuzz-rule,fuzz_subject,subject))
$(eval $(call fuzz-rule,fuzz_crossengine,crossengine))
$(eval $(call fuzz-rule,fuzz_run,run))

fuzz: ## Build and run every fuzzer for $(FUZZ_TIME) seconds each
fuzz: fuzz-run-pattern fuzz-run-subject fuzz-run-crossengine fuzz-run-run

fuzz-long: ## Run every fuzzer at full length for $(FUZZ_TIME) seconds each
fuzz-long: fuzz-long-pattern fuzz-long-subject fuzz-long-crossengine fuzz-long-run

fuzz-clean: ## Remove the fuzz build (keeps the corpus)
	-@rm -rf $(FUZZ_DIR)

####################################################################
# Install / uninstall
####################################################################

# Where the loader configuration fragment is written. Kept overridable so a
# staged or user-prefix install has somewhere to write it.
LDCONF_INSTALL_PATH ?= /etc/ld.so.conf.d

# What goes in the .pc Requires: field. Built from the same variables the
# compile uses, so a dependency on another branch cannot be named one way for
# the build and another way for consumers.
PC_REQUIRES := $(CUTIL_PC) $(UNICODE_PC)

# Where this project's own .pc file is installed.
PKGCONFIG_INSTALL_PATH ?= $(PC_INSTALL_PATH)


install: ## Install the library globally, requires sudo
# Depends on all: install used to copy whatever happened to be in the build
# directory, so it could install a stale artifact or fail outright on a clean
# tree.
install: all
	# Installing the shared library.
	@mkdir -p $(LIB_INSTALL_PATH)/$(SUITE)
ifeq ($(OS_NAME), Linux)
	@cp $(APP_DIR)/$(TARGET) $(LIB_INSTALL_PATH)/$(SUITE)/
	@ln -f -s $(TARGET) $(LIB_INSTALL_PATH)/$(SUITE)/$(SO_NAME)
	@ln -f -s $(SO_NAME) $(LIB_INSTALL_PATH)/$(SUITE)/$(BASE_NAME)
	# Installing the ld configuration file.
	@if [ -n "$(LDCONF_INSTALL_PATH)" ]; then mkdir -p $(LDCONF_INSTALL_PATH); fi
	@if [ -n "$(LDCONF_INSTALL_PATH)" ]; then echo "$(LIB_INSTALL_PATH)/$(SUITE)" > $(LDCONF_INSTALL_PATH)/$(SUITE)-$(PROJECT)$(BRANCH).conf; fi
endif
ifeq ($(OS_NAME), Windows)
# The .dll goes in bin/, where the loader finds it once that directory is on
# PATH - Windows has no rpath. The import library goes where the .pc's -L
# points, lib/$(SUITE)/, as the .so does on Linux; in lib/ no -L named it.
	@mkdir -p $(BIN_INSTALL_PATH) $(LIB_INSTALL_PATH)/$(SUITE)
	@cp $(APP_DIR)/$(TARGET).a $(LIB_INSTALL_PATH)/$(SUITE)/
	@cp $(APP_DIR)/$(TARGET) $(BIN_INSTALL_PATH)/
endif
	# Installing the headers.
	# Removed first: this directory is owned entirely by this project and
	# branch, and copying over the top of it would leave headers behind that
	# have since been renamed or deleted.
	@rm -rf $(INCLUDE_INSTALL_PATH)/$(SUITE)/$(PROJECT)$(BRANCH)
	@mkdir -p $(INCLUDE_INSTALL_PATH)/$(SUITE)/$(PROJECT)$(BRANCH)
	@if [ -d include/ghoti.io ]; then \
		cp -r include/ghoti.io $(INCLUDE_INSTALL_PATH)/$(SUITE)/$(PROJECT)$(BRANCH)/ ; \
	fi
	@if [ -d $(GEN_DIR)/ghoti.io ]; then \
		cp -r $(GEN_DIR)/ghoti.io $(INCLUDE_INSTALL_PATH)/$(SUITE)/$(PROJECT)$(BRANCH)/ ; \
	fi
	# Installing the pkg-config files.
	@mkdir -p $(PKGCONFIG_INSTALL_PATH)
	@cat pkgconfig/$(SUITE)-$(PROJECT).pc | sed 's/(SUITE)/$(SUITE)/g; s/(PROJECT)/$(PROJECT)/g; s/(BRANCH)/$(BRANCH)/g; s/(VERSION)/$(VERSION)/g; s|(PC_LIB_DIR)|$(PC_LIB_DIR)|g; s|(PC_INCLUDE_DIR)|$(PC_INCLUDE_DIR)|g; s|(REQUIRES)|$(PC_REQUIRES)|g' > $(PKGCONFIG_INSTALL_PATH)/$(SUITE)-$(PROJECT)$(BRANCH).pc
ifeq ($(OS_NAME), Linux)
	@if [ -n "$(LDCONF_INSTALL_PATH)" ]; then ldconfig >> /dev/null 2>&1; fi
endif
	@echo "Ghoti.io $(PROJECT)$(BRANCH) installed"

uninstall: ## Delete the globally-installed files.  Requires sudo.
ifeq ($(OS_NAME), Linux)
	@rm -f $(LIB_INSTALL_PATH)/$(SUITE)/$(BASE_NAME)*
	@rm -f $(LDCONF_INSTALL_PATH)/$(SUITE)-$(PROJECT)$(BRANCH).conf
endif
ifeq ($(OS_NAME), Windows)
	@rm -f $(LIB_INSTALL_PATH)/$(SUITE)/$(TARGET).a
	@rm -f $(BIN_INSTALL_PATH)/$(TARGET)
endif
	@rm -rf $(INCLUDE_INSTALL_PATH)/$(SUITE)/$(PROJECT)$(BRANCH)
	@rm -f $(PKGCONFIG_INSTALL_PATH)/$(SUITE)-$(PROJECT)$(BRANCH).pc
	@rmdir --ignore-fail-on-non-empty $(INCLUDE_INSTALL_PATH)/$(SUITE)
	@rmdir --ignore-fail-on-non-empty $(LIB_INSTALL_PATH)/$(SUITE)
ifeq ($(OS_NAME), Linux)
	@if [ -n "$(LDCONF_INSTALL_PATH)" ]; then ldconfig >> /dev/null 2>&1; fi
endif
	@echo "Ghoti.io $(PROJECT)$(BRANCH) has been uninstalled"

debug: ## Build the project in DEBUG mode
	make all BUILD=debug

install-debug: ## Install the DEBUG library globally, requires sudo
	make install BUILD=debug

uninstall-debug: ## Delete the DEBUG globally-installed files.  Requires sudo.
	make uninstall BUILD=debug

test-debug: ## Make and run the Unit tests in DEBUG mode
	make test BUILD=debug

test-valgrind-debug: ## Run all tests under valgrind in DEBUG mode (Linux only)
	make test-valgrind BUILD=debug

watch-debug: ## Watch the file directory for changes and compile the target in DEBUG mode
	make watch BUILD=debug

test-watch-debug: ## Watch the file directory for changes and run the unit tests in DEBUG mode
	make test-watch BUILD=debug

docs: ## Generate the documentation in the ./docs subdirectory
	doxygen

docs-pdf: docs ## Generate the documentation as a pdf, at ./docs/(SUITE)-(PROJECT)(BRANCH).pdf
	cd ./docs/latex/ && make
	mv -f ./docs/latex/refman.pdf ./docs/$(SUITE)-$(PROJECT)$(BRANCH)-docs.pdf

cloc: ## Count the lines of code used in the project
	cloc src include tests Makefile

coverage: ## Build instrumented, run the tests, and report line coverage
# Cleans first because the object files would otherwise be reused without the
# instrumentation, then cleans and rebuilds at the end: leaving the
# instrumented objects behind would have a later `make` silently link them,
# and leaving the tree cleaned would break any sibling project that links this
# one. The cost is one extra build; coverage is not run often.
	@$(MAKE) --no-print-directory clean > /dev/null
# The instrumented build, the report and the restoration of the tree are one
# shell command so that the cleanup runs whatever fails. Letting a failure
# stop the recipe leaves the --coverage objects in build/, and the next
# ordinary `make` links them into a library that needs the gcov runtime; every
# later build then fails with undefined references to __gcov_init until
# somebody works out why.
#
# TEST_GATES is cleared because --coverage links the gcov runtime, which
# exports mangle_path. check-symbols is right to reject that in a shipping
# build and wrong to reject it here, and it made this target fail before it
# ever produced a report.
	@status=0; \
	GRX_STACK_UNMEASURABLE=1 $(MAKE) --no-print-directory test TEST_GATES= \
		EXTRA_CFLAGS="--coverage -O0" \
		EXTRA_LDFLAGS="--coverage" > /dev/null || status=$$?; \
	if [ $$status -eq 0 ]; then \
		tools/coverage.sh $(OBJ_DIR) || status=$$?; \
	else \
		printf "coverage: the instrumented test run failed; no report\n" >&2; \
	fi; \
	$(MAKE) --no-print-directory clean > /dev/null; \
	$(MAKE) --no-print-directory all > /dev/null; \
	exit $$status

clean: ## Remove all contents of the build directories.
	-@rm -rvf $(OBJ_DIR)/*
	-@rm -rvf $(APP_DIR)/*
	-@rm -rvf $(GEN_DIR)/*
	-@rm -rvf $(ASAN_BUILD_DIR)
# The fuzz tree too, which it did not remove for as long as the tree existed.
# ASan's was here and fuzz's was not - a sibling directory under the same
# BUILD_DIR, missed when the second of the two was added - so `make clean`
# left objects compiled against the *previous* prefix's headers, and the next
# `fuzz-run-*` linked them against the new .so. Header-resident inline code of
# one vintage against compiled functions of another, arrived at by way of the
# command whose entire job is to prevent it, and a fuzz soak is the worst
# place to find out: a crash would be attributable to nothing.
#
# Safe for the corpus, which is what fuzz-clean's "keeps the corpus" is about:
# FUZZ_CORPUS is tests/fuzz/corpus, outside BUILD_DIR entirely, so no rm here
# can reach the 22,584 accumulated inputs. Checked before this line was
# written rather than after.
	-@rm -rvf $(FUZZ_DIR)
# The debug tree, which this target cannot reach on its own: the four globs
# above name only the *current* BUILD's directories, and a debug build is a
# different one. After a `make BUILD=debug`, a plain `make clean` left 38
# objects and a complete linkable library behind, at -O0 where everything
# else in the tree is now -O2 - read out of the objects' own DW_AT_producer
# rather than inferred.
#
# Harmless until 2026-09-23, when the two build modes stopped sharing an
# optimisation level and the leftovers stopped being indistinguishable from
# what belonged there.
#
# Derived from BUILD_DIR rather than spelled out. This line named
# `./build/debug` when it was written, which was correct then and silently
# wrong ten commits later: `override` on the platform assignments made a
# command-line `BUILD=debug` become `linux/debug`, so the tree moved to
# ./build/linux/debug and a hard-coded path went on naming a directory
# nothing creates. A dead `rm` looks exactly like a live one.
	-@rm -rvf $(dir $(BUILD_DIR))debug

help: ## Display this help
	@grep -E '^[ a-zA-Z_-]+:.*?## .*$$' Makefile | sort | sed 's/\\([^:]*\\):.*## \\(.*\\)/\\1:\\2/' | awk -F: '{printf "%-20s %s\n", $$1, $$2}' | sed "s/(SUITE)/$(SUITE)/g; s/(PROJECT)/$(PROJECT)/g; s/(BRANCH)/$(BRANCH)/g"

####################################################################
# Dependency inclusion for the sanitizer and fuzz builds
#
# Here rather than beside the release build's, because both trees' object
# directories are defined further down this file and `:=` is expanded where
# it is written.
####################################################################

# The five consumer rules compile and link in one step, so each depfile sits
# beside the executable rather than beside an object. Without them a header
# change leaves the gate running the previous build's example - the same
# defect the ASan object rules carried until it was found, and worse here,
# because a stale program inside a gate reports on code that is not in the
# tree.
ASAN_PROGRAM_DEPFILES := $(addsuffix .d,$(ASAN_EXAMPLES) $(ASAN_TOOLS))
ASAN_DEPFILES := $(ASAN_PROGRAM_DEPFILES) $(ASAN_LIBOBJECTS:.o=.d) \
	$(foreach pair,$(TEST_PAIRS),$(ASAN_OBJ_DIR)/tests/$(basename $(notdir $(word 1,$(subst |, ,$(pair))))).d)
FUZZ_DEPFILES := $(FUZZ_OBJECTS:.o=.d)
-include $(ASAN_DEPFILES) $(FUZZ_DEPFILES)


####################################################################
# Flag stamps
####################################################################
# Each build tree carries the flag string it was built with. The stamp is
# rewritten only when that string differs -- written to a scratch file,
# compared, moved into place only on a difference -- so its mtime moves on a
# flag change and on nothing else. The object rules above depend on it.
#
# This replaces listing `Makefile` as a prerequisite, which was too broad (a
# comment-only edit recompiled everything) and too narrow (a command-line
# override such as `make EXTRA_CFLAGS=-O2` changes no file's mtime and so was
# invisible).
#
# These rules sit at the end of the file for two reasons. A rule's target
# expands when make reads the line, so a stamp rule above its own OBJ_DIR
# definition has an empty target: not an error, just a rule that silently does
# not exist. And the first target in a makefile is the default goal, so a stamp
# rule above `all:` makes a bare `make` build the stamp and nothing else.
.PHONY: force-flags

$(FLAGS_STAMP): force-flags
	@mkdir -p $(@D)
	@printf '%s\n' '$(CFLAGS) $(CXXFLAGS) $(LDFLAGS) $(INCLUDE)' > $@.new
	@cmp -s $@.new $@ 2>/dev/null && rm -f $@.new || mv -f $@.new $@

$(ASAN_FLAGS_STAMP): force-flags
	@mkdir -p $(@D)
	@printf '%s\n' '$(ASAN_CFLAGS) $(ASAN_CXXFLAGS) $(ASAN_LDFLAGS) $(ASAN_CONSUMER_CFLAGS) $(INCLUDE)' > $@.new
	@cmp -s $@.new $@ 2>/dev/null && rm -f $@.new || mv -f $@.new $@

$(FUZZ_FLAGS_STAMP): force-flags
	@mkdir -p $(@D)
	@printf '%s\n' '$(FUZZ_SAN) $(FUZZ_LIB_FLAGS) $(FUZZ_BIN_FLAGS) $(INCLUDE)' > $@.new
	@cmp -s $@.new $@ 2>/dev/null && rm -f $@.new || mv -f $@.new $@
