CXX = g++
CXXFLAGS = -Iinclude -std=c++23 -Wall -MMD -MP

DEBUG = -g -O0 -fsanitize=address
RELEASE = -O2 -DNDEBUG

BIN = raybox
LIB = -lglfw

SRCDIR = src
OBJDIR = obj

SOURCES := $(wildcard $(SRCDIR)/*.c) $(wildcard $(SRCDIR)/*.cpp)
OBJECTS := $(patsubst $(SRCDIR)/%.c,$(OBJDIR)/%.o,$(filter %.c,$(SOURCES))) \
           $(patsubst $(SRCDIR)/%.cpp,$(OBJDIR)/%.o,$(filter %.cpp,$(SOURCES)))

# Dependencies for header files
DEPS = $(OBJECTS:.o=.d)

MAIN = main.cpp

# Default configuration
BUILD ?= normal

ifeq ($(BUILD),debug)
    CXXFLAGS += $(DEBUG)
else ifeq ($(BUILD),release)
    CXXFLAGS += $(RELEASE)
else ifeq ($(BUILD),normal)
	# Do nothing
else
    $(error Invalid BUILD configuration: $(BUILD))
endif

$(OBJDIR):
	mkdir -p $(OBJDIR)

$(BIN): $(MAIN) $(OBJECTS)
	$(CXX) -o $@ $^ $(LIB) $(CXXFLAGS)

$(OBJDIR)/%.o: $(SRCDIR)/%.cpp | $(OBJDIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(OBJDIR)/%.o: $(SRCDIR)/%.c | $(OBJDIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

.PHONY: all build debug release run clean

all: run

build: $(BIN)

debug:
	$(MAKE) BUILD=debug run

release:
	$(MAKE) BUILD=release run

run: $(BIN)
	./$(BIN)

build: $(BIN)

run: $(BIN)
	./$(BIN)

clean:
	rm -f $(OBJECTS) $(BIN) $(DEPS)

-include $(DEPS)
