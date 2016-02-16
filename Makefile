# Bitbux build. GNU make.
#
#   ./scripts/bootstrap.sh     generate ./configure (needs autoconf)
#   ./configure                probe the system, write config.mk
#   make                       build bitbuxd and bitbux
#   make check                 build and run tests/run_all
#   make bench                 build the benchmarks
#   make fuzz                  build the standalone fuzz drivers
#   make install               install the two programs under $(prefix)
#
# The file works without ./configure as well: config.mk only overrides the
# defaults below.

-include config.mk

CXX ?= g++
AR ?= ar
CXXFLAGS ?= -O2 -g
CPPFLAGS ?=
LDFLAGS ?=
BDB_LIBS ?= -ldb_cxx
SSL_LIBS ?= -lcrypto
THREAD_LIBS ?= -lpthread
prefix ?= /usr/local
bindir ?= $(prefix)/bin
INSTALL ?= install

MODULES := util core encoding crypto script tx block pow db chain net peer \
           keystore wallet miner rpc app

BUILD := build

# The language level is fixed; the code is written against the 1998
# standard. The OpenSSL interfaces in use are marked deprecated by current
# releases, which is expected.
STD_FLAGS := -std=c++98 -Wall -Wno-long-long -Wno-deprecated-declarations
INCLUDES := $(foreach m,$(MODULES),-Imodules/$(m)/include) -Itests -Ibenches
ALL_CXXFLAGS := $(STD_FLAGS) $(CXXFLAGS) $(CPPFLAGS) $(INCLUDES) -MMD -MP
ALL_LIBS := $(BDB_LIBS) $(SSL_LIBS) $(THREAD_LIBS) $(LIBS)

DAEMON_MAIN := modules/app/src/app_bitbuxd_main.cpp
CLIENT_MAIN := modules/app/src/app_bitbux_main.cpp

LIB_SRCS := $(filter-out $(DAEMON_MAIN) $(CLIENT_MAIN),\
            $(foreach m,$(MODULES),$(wildcard modules/$(m)/src/*.cpp)))
LIB_OBJS := $(LIB_SRCS:%.cpp=$(BUILD)/%.o)
LIBRARY := $(BUILD)/libbitbux.a

TEST_SRCS := $(wildcard tests/*.cpp) \
             $(foreach m,$(MODULES),$(wildcard modules/$(m)/tests/*.cpp))
TEST_OBJS := $(TEST_SRCS:%.cpp=$(BUILD)/%.o)
TEST_BIN := tests/run_all

BENCH_COMMON_OBJ := $(BUILD)/benches/common.o
BENCH_SRCS := $(wildcard benches/bench_*.cpp)
BENCH_BINS := $(BENCH_SRCS:%.cpp=%)

FUZZ_SRCS := $(wildcard analysis/fuzz/*_fuzz.cpp)
FUZZ_BINS := $(FUZZ_SRCS:%.cpp=%)

PROGRAMS := bitbuxd bitbux

.PHONY: all check bench fuzz clean distclean install lint

all: $(PROGRAMS)

$(BUILD)/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(ALL_CXXFLAGS) -c $< -o $@

$(LIBRARY): $(LIB_OBJS)
	@mkdir -p $(dir $@)
	rm -f $@
	$(AR) rcs $@ $(LIB_OBJS)

bitbuxd: $(BUILD)/$(DAEMON_MAIN:%.cpp=%.o) $(LIBRARY)
	$(CXX) $(LDFLAGS) -o $@ $(BUILD)/$(DAEMON_MAIN:%.cpp=%.o) $(LIBRARY) $(ALL_LIBS)

bitbux: $(BUILD)/$(CLIENT_MAIN:%.cpp=%.o) $(LIBRARY)
	$(CXX) $(LDFLAGS) -o $@ $(BUILD)/$(CLIENT_MAIN:%.cpp=%.o) $(LIBRARY) $(ALL_LIBS)

# The test objects are linked directly, not through an archive, so that the
# static registrar objects of every test file end up in the binary.
$(TEST_BIN): $(TEST_OBJS) $(LIBRARY)
	$(CXX) $(LDFLAGS) -o $@ $(TEST_OBJS) $(LIBRARY) $(ALL_LIBS)

check: $(TEST_BIN)
	./$(TEST_BIN)

benches/bench_%: $(BUILD)/benches/bench_%.o $(BENCH_COMMON_OBJ) $(LIBRARY)
	$(CXX) $(LDFLAGS) -o $@ $< $(BENCH_COMMON_OBJ) $(LIBRARY) $(ALL_LIBS)

bench: $(BENCH_BINS)

# Standalone drivers: each reads the files named on its command line and
# feeds them to the fuzz entry point. Linking against a fuzzing engine
# instead is described in analysis/README.md.
$(BUILD)/analysis/fuzz/%.o: analysis/fuzz/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(ALL_CXXFLAGS) -DBITBUX_FUZZ_STANDALONE -c $< -o $@

analysis/fuzz/%_fuzz: $(BUILD)/analysis/fuzz/%_fuzz.o $(LIBRARY)
	$(CXX) $(LDFLAGS) -o $@ $< $(LIBRARY) $(ALL_LIBS)

fuzz: $(FUZZ_BINS)

lint:
	sh scripts/lint.sh
	sh scripts/check-whitespace.sh

install: $(PROGRAMS)
	$(INSTALL) -d $(DESTDIR)$(bindir)
	$(INSTALL) -m 0755 bitbuxd $(DESTDIR)$(bindir)/bitbuxd
	$(INSTALL) -m 0755 bitbux $(DESTDIR)$(bindir)/bitbux

clean:
	rm -rf $(BUILD)
	rm -f $(PROGRAMS) $(TEST_BIN) $(BENCH_BINS) $(FUZZ_BINS)

distclean: clean
	rm -f config.mk config.log config.status configure
	rm -rf autom4te.cache

# Keep the intermediate objects of the pattern-built programs.
.SECONDARY:

-include $(LIB_OBJS:.o=.d)
-include $(TEST_OBJS:.o=.d)
-include $(BUILD)/$(DAEMON_MAIN:%.cpp=%.d)
-include $(BUILD)/$(CLIENT_MAIN:%.cpp=%.d)
