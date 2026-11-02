# make -j$(nproc)
CXX  :=clang++ 
#CXX := g++
TARGET   := vsdiurl
CXXFLAGS := -std=c++23 -Wall #-Wextra # -Wpedantic

CXXFLAGS += -MMD -MP #preprocessor tracking 

INCLUDES :=
LDFLAGS  :=

OBJ_DIR  := obj
SRCS     := $(wildcard *.cpp) $(wildcard src/*.cpp)
OBJS      := $(patsubst %.cpp, $(OBJ_DIR)/%.o, $(SRCS))
DEPS     := $(OBJS:.o=.d)
 

#gdal shit
INCLUDES += -Iinclude -I/ucrt64/include/gdal -I/usr/include/gdal
LDFLAGS  += -L/ucrt64/lib -L/usr/lib -lgdal


#sdl2
CXXFLAGS += `sdl2-config --cflags`
LDFLAGS += `sdl2-config --libs` -mconsole -g 


#omp parallelization:  
#clang:
#CXXFLAGS += -fopenmp=libomp
#gcc:
#CXXFLAGS += -fopenmp
#use with: #pragma omp parallel for schedule(dynamic)

# pthread
# CXXFLAGS += -pthread
# LDFLAGS  += -pthread

.DEFAULT_GOAL := debug 
# .DEFAULT_GOAL := optimize 
# .DEFAULT_GOAL := release
debug: CXXFLAGS += -g -O0 
debug: $(TARGET)

optimize: CXXFLAGS += -g -O2 -flto -march=native 
optimize: $(TARGET)

release: CXXFLAGS += -O2 -flto -march=native -finline-small-functions
release: $(TARGET)


$(TARGET): $(OBJS)
	$(CXX) $(CXXFLAGS) $^ -o $@ $(LDFLAGS)
  
										#$^ resolves to deps

# Rule for files in the root directory
$(OBJ_DIR)/%.o: %.cpp 
		@mkdir -p $(dir $@)
		$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

# Rule for files in the src/ subdirectory
$(OBJ_DIR)/src/%.o: src/%.cpp
		@mkdir -p $(dir $@)
		$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@
  
																# $< resolves to the specified source file   

-include $(DEPS)

$(OBJ_DIR):
	mkdir -p $(OBJ_DIR)

clean:
	rm -rf $(OBJ_DIR) $(TARGET)

run:
	make && ./$(TARGET)
  
.PHONY: all clean debug optimize release

# #!/usr/bin/env bash
# clang++ main.cpp -o main -lgdal
