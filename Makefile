# TODO: Implement debug and release commands
DEBUG = -g -fsanitize=address
RELEASE = -O2 -DNDEBUG

CXX = g++
CXXFLAGS = -Iinclude -std=c++23 -Wall -MMD -MP $(RELEASE)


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

$(OBJDIR):
	mkdir -p $(OBJDIR)

$(BIN): $(MAIN) $(OBJECTS)
	$(CXX) -o $@ $^ $(LIB) $(CXXFLAGS)

$(OBJDIR)/%.o: $(SRCDIR)/%.cpp | $(OBJDIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(OBJDIR)/%.o: $(SRCDIR)/%.c | $(OBJDIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

build: $(BIN)

run: $(BIN)
	./$(BIN)

clean:
	rm -f $(OBJECTS) $(BIN) $(DEPS)

-include $(DEPS)
