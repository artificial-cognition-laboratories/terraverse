# terragen built once for the standalone tools (apps/game/library/universe/worlds/gen/terra/terragen/tools/tool.sh):
# objects kept in OBJ, rebuilt only as their sources or headers change
GAME := $(ROOT)/apps/game
SRC := $(GAME)/library/universe/worlds/gen/terra/terragen/src
LIB := $(GAME)/library
# terragen, and the libraries below it: fixed point, the system model and errors (but its JSON, which needs jsoncpp)
TERRAGEN := $(wildcard $(SRC)/*.cpp $(SRC)/*/*.cpp $(SRC)/*/*/*.cpp $(SRC)/*/*/*/*.cpp $(LIB)/platform/fixed/src/*.cpp $(LIB)/universe/space/system/src/*.cpp) $(LIB)/platform/error/src/error.cpp $(LIB)/platform/error/src/frames.cpp
OBJS := $(patsubst $(GAME)/%.cpp,$(OBJ)/%.o,$(TERRAGEN))
CXXFLAGS := -std=c++20 -O2 -I$(GAME) -I$(GAME)/src -I$(GAME)/src/engine -I$(GAME)/library -I$(GAME)/library/universe/worlds/gen/terra -I$(GAME)/library/universe/space -I$(GAME)/library/universe/matter -I$(GAME)/library/universe/worlds/gen/flora -I$(GAME)/library/universe/form -I$(GAME)/library/vendors/irr/include -I$(GAME)/library/vendors/jsoncpp -I$(GAME)/library/vendors/expected -MMD -MP
# the tool alone may add more (include paths: the oracle's fastscapelib)
EXTRA ?=

$(OUT): $(OBJS) $(TOOL)
	$(CXX) $(CXXFLAGS) $(EXTRA) $(TOOL) $(OBJS) -o $@ -lpthread

$(OBJ)/%.o: $(GAME)/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

-include $(OBJS:.o=.d)
