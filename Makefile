CXX = g++
CXXFLAGS = -Iinclude -std=c++23 -Wall

BIN = raybox
LIB = -lglfw

SRCDIR = src
OBJDIR = obj

SOURCES := $(wildcard $(SRCDIR)/*.c) $(wildcard $(SRCDIR)/*.cpp)
OBJECTS := $(patsubst $(SRCDIR)/%.c,$(OBJDIR)/%.o,$(filter %.c,$(SOURCES))) \
           $(patsubst $(SRCDIR)/%.cpp,$(OBJDIR)/%.o,$(filter %.cpp,$(SOURCES)))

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
	rm -f $(OBJECTS) $(BIN)
