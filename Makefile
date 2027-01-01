CXX  ?= g++
MKDIR = mkdir -p

.DEFAULT_GOAL := all

ifeq ($(CXX),x86_64-w64-mingw32-g++)
	BIN  := bin/win64/
	EXEC := $(BIN)Anathe.exe
else
	BIN  := bin/linux/
	EXEC := $(BIN)anathe
endif

DEP_DEST := $(BIN)dep/
OBJ_DEST := $(BIN)obj/

CXXFILES  := $(shell find . -type f -name '*.cpp' -not -path './tests/*')
HXXFILES  := $(shell find . -type f -name '*.hpp')

OBJS := $(patsubst %.o, $(OBJ_DEST)%.o, $(CXXFILES:.cpp=.cpp.o))

INCLUDES := -I. -Iinclude/

ifeq ($(CXX),x86_64-w64-mingw32-g++)
CXXFLAGS :=    \
	-O2 	   \
	-pipe	   \
	-std=c++17 \
	$(INCLUDES)

LINKFLAGS := -lws2_32 -static -static-libgcc -static-libstdc++
else
CXXFLAGS :=    \
	-O2 	   \
	-pipe	   \
	-std=c++17 \
	$(INCLUDES)

LINKFLAGS := -lgcc
endif

.PHONY: all clean format test

all: $(OBJS)
	$(CXX) $(CXXFLAGS) $(OBJS) -o $(EXEC) $(CXXFLAGS) $(LINKFLAGS)

format:
	clang-format -style=file -i ${CXXFILES} ${HXXFILES}

TESTFILES := tests/anathe_test.cpp config.cpp net.cpp dhcp/leaser.cpp dhcp/option.cpp dhcp/packet.cpp
TEST_EXEC := $(BIN)anathe_test

test:
	@$(MKDIR) $(BIN)
	$(CXX) $(CXXFLAGS) $(TESTFILES) -o $(TEST_EXEC)
	./$(TEST_EXEC)

clean:
	rm -rf $(DEP_DEST)
	rm -rf $(OBJ_DEST)
	rm -f $(EXEC) $(TEST_EXEC)

$(OBJ_DEST)%.cpp.o : %.cpp
	@$(MKDIR) ${@D}
	@$(MKDIR) $(dir $(DEP_DEST)$*)
	$(CXX) $(CXXFLAGS) -c $< -o $@ -MMD -MT $@ -MF $(DEP_DEST)$*.cpp.d

-include $(shell find $(DEP_DEST) -type f -name '*.d' 2>/dev/null)
