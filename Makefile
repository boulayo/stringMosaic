# Makefile - StringMosaic BY ITSELF: nothing of a host program is needed, the folder can be copied anywhere, under any name. The sources are taken from the folder of
# this file; BUILD, when it is not an absolute path, is relative to the folder make runs in (make -C FOLDER: inside the module; make -f FOLDER/Makefile: where you are).
#   make             the static library  BUILD/libstringmosaic.a  and the command-line tool  BUILD/stringmosaic (the tool is compiled with its own copy of the module,
#                    with MOSAIC_TESTING: the tools of the tests, --parse-dump and --parse-ast, which the library leaves out)
#   make lib | tool  one of the two (a program links the library with -lm -lpthread and includes "stringmosaic.h" with -I of the folder include/)
#   make SAN=asan    with AddressSanitizer + UBSan (memory errors of the module alone); SAN=tsan with ThreadSanitizer (stringmosaic --contexts N: the contexts share nothing)
#   make test        the quick tests of the module on the tool (tests/run_tests.py; make test-full: all of them; make SAN=asan test: on the tool built with the sanitizers)
#   make clean
# Variables: CC (default cc), OPT (default -O2), BUILD (default build, build-asan or build-tsan), PYTHON (default python3, for the tests)
CC    ?= cc
PYTHON ?= python3
OPT   ?= -O2
BUILD ?= build$(SAN:%=-%)
# -falign-functions=64: every function starts on 64 bytes, so the speed of the hot loops does not change with where the other functions fall (one thread
# of the composition moved by up to 19% with a change elsewhere, measured)
W      = -std=gnu11 -Wall -Wextra -falign-functions=64 -I$(D)include
ifeq ($(SAN),asan)
OPT    = -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer -DFREE_AT_EXIT
else ifeq ($(SAN),tsan)
OPT    = -O1 -g -fsanitize=thread -DFREE_AT_EXIT
endif
D     := $(dir $(lastword $(MAKEFILE_LIST)))
# on Windows the tool has the 8 MB of stack of Linux (2 MB by default: the reading of a file recurses, one level per set of a chain of copies)
STACK  = $(if $(findstring mingw,$(shell $(CC) -dumpmachine)),-Xlinker --stack -Xlinker 8388608)
all: lib tool
lib: $(BUILD)/libstringmosaic.a
tool: $(BUILD)/stringmosaic
$(BUILD)/libstringmosaic.a: $(wildcard $(D)include/*.h $(D)src/*.h) $(D)src/stringmosaic.c
	@mkdir -p $(BUILD)
	$(CC) $(OPT) $(W) -c -o $(BUILD)/stringmosaic.o $(D)src/stringmosaic.c
	rm -f $@ && ar rcs $@ $(BUILD)/stringmosaic.o
$(BUILD)/stringmosaic: $(D)src/stringmosaic_cli.c $(wildcard $(D)include/*.h $(D)src/*.h) $(D)src/stringmosaic.c
	@mkdir -p $(BUILD)
	$(CC) $(OPT) $(W) -DMOSAIC_TESTING $(STACK) -o $@ $(D)src/stringmosaic_cli.c $(D)src/stringmosaic.c -lm -lpthread
test test-full: tool
	CC="$(CC)" $(PYTHON) $(D)tests/run_tests.py $(if $(filter test,$@),quick,full) --tool $(BUILD)/stringmosaic
clean:
	rm -rf $(BUILD)
.PHONY: all lib tool test test-full clean
