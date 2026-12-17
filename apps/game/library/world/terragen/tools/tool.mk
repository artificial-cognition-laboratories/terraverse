# terragen built once for the standalone tools (apps/game/library/world/terragen/tools/tool.sh):
# objects kept in OBJ, rebuilt only as their sources or headers change
GAME := $(ROOT)/apps/game
SRC := $(GAME)/library/world/terragen/src
LIB := $(GAME)/library
# terragen, and the libraries below it: fixed point, the system model and errors (but its JSON, which needs jsoncpp)
TERRAGEN := $(wildcard $(SRC)/*.cpp $(SRC)/*/*.cpp $(SRC)/*/*/*.cpp $(SRC)/*/*/*/*.cpp $(LIB)/fixed/*.cpp $(LIB)/space/system/*.cpp) $(LIB)/error/error.cpp $(LIB)/error/frames.cpp
OBJS := $(patsubst $(GAME)/%.cpp,$(OBJ)/%.o,$(TERRAGEN))
CXXFLAGS := -std=c++20 -O2 -I$(GAME) -I$(GAME)/src -I$(GAME)/src/engine -I$(GAME)/library -I$(GAME)/library/world -I$(GAME)/library/space -I$(GAME)/library/matter -I$(GAME)/library/life -I$(GAME)/library/geometry -I$(GAME)/library/vendors/irr/include -I$(GAME)/library/vendors/jsoncpp -I$(GAME)/library/vendors/expected -MMD -MP
# the tool alone may add more (include paths: the oracle's fastscapelib)
EXTRA ?=

$(OUT): $(OBJS) $(TOOL)
	$(CXX) $(CXXFLAGS) $(EXTRA) $(TOOL) $(OBJS) -o $@ -lpthread

$(OBJ)/%.o: $(GAME)/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

-include $(OBJS:.o=.d)
