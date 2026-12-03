CXX  :=clang++ 
CXXFLAGS := -std=c++23 -Wall #-Wextra # -Wpedantic
GO ?= go

ifeq ($(OS),Windows_NT)
MAIN_OUTPUT := ./bins/main.exe
NDVI_WORKER_OUTPUT := ./bins/ndvi-worker.exe
VISCURL_OUTPUT := ./bins/vsicurl.exe
GOWEBSERVER_OUTPUT := bins/gowebserver.exe
else
MAIN_OUTPUT := ./bins/main
NDVI_WORKER_OUTPUT := ./bins/ndvi-worker
VISCURL_OUTPUT := ./bins/vsicurl
GOWEBSERVER_OUTPUT := bins/gowebserver
endif

# CXXFLAGS += -MMD -MP 
INCLUDES :=
LDFLAGS  :=

DEPFLAGS += -MMD -MP
OBJ_DIR  := obj
CXXFLAGS += -ggdb

SRCD:=./src/

ifeq ($(dbg),y)
    CXXFLAGS += -DDEBUG
else ifeq ($(dbg),n)
    CXXFLAGS += -DNDEBUG
endif

#gdal 
INCLUDES += -Iinclude -I/ucrt64/include -I/usr/include/gdal
LDFLAGS  += -L/ucrt64/lib -L/usr/lib -lgdal
.DEFAULT_GOAL := revis

#sdl2

SDL2_CFLAGS = $(shell sdl2-config --cflags)
SDL2_LDFLAGS = $(shell sdl2-config --libs)
# SDL2_CFLAGS := $(shell sdl2-config --cflags)
# SDL2_LDFLAGS := $(shell sdl2-config --libs)

# tiffvis: CXXFLAGS += `sdl2-config --cflags`
# tiffvis: LDFLAGS += `sdl2-config --libs` 



# optimize: CXXFLAGS += -g -O2 -flto -march=native 
# optimize: $(TARGET)
# release: CXXFLAGS += -O2 -flto -march=native -finline-small-functions

go:
	"$(GO)" run main.go json.go

goBuild:
	"$(GO)" build -o $(GOWEBSERVER_OUTPUT)



# SRCS := $(wildcard srcs/*.cpp)
# SRCS := tiffCrop.cpp tiffFileUtils.cpp internalTiffToolsInit.cpp tests.cpp main.cpp  
# R_OBJS := $(patsubst srcs/%.cpp,$(OBJ_DIR)/%.o,$(SRCS))

SRCS := tiffCrop.cpp tiffFileUtils.cpp internalTiffToolsInit.cpp tiffIO.cpp tiffProcess.cpp rasterOutput.cpp hlsCatalog.cpp tests.cpp SDLView.cpp main.cpp
R_OBJS := $(addprefix $(OBJ_DIR)/,$(SRCS:.cpp=.o))

NDVI_WORKER_SRCS := tiffCrop.cpp tiffFileUtils.cpp internalTiffToolsInit.cpp tiffIO.cpp tiffProcess.cpp rasterOutput.cpp hlsCatalog.cpp tests.cpp ndviWorker.cpp
NDVI_WORKER_OBJS := $(addprefix $(OBJ_DIR)/,$(NDVI_WORKER_SRCS:.cpp=.o))

revis: CXXFLAGS += $(SDL2_CFLAGS)
revis: LDFLAGS += $(SDL2_LDFLAGS)
revis: $(R_OBJS)
	@mkdir -p bins
	$(CXX) $(CXXFLAGS) $^ -o $(MAIN_OUTPUT) $(LDFLAGS)

ndvi-worker: $(NDVI_WORKER_OBJS)
	@mkdir -p bins
	$(CXX) $(CXXFLAGS) $^ -o $(NDVI_WORKER_OUTPUT) $(LDFLAGS)

test: ndvi-worker
	$(NDVI_WORKER_OUTPUT) --self-test

vsicurl: $(OBJ_DIR)/vsicurl.o
	$(CXX) $(CXXFLAGS) $^ -o $(VISCURL_OUTPUT) $(LDFLAGS)

# vsicurl: $(OBJ_DIR)/vsicurl.o
# 	$(CXX) $(CXXFLAGS) $^ -o ./bins/$@ $(LDFLAGS)

# $(TARGET): $(OBJS)
# 	$(CXX) $(CXXFLAGS) $^ -o $@ $(LDFLAGS)
# vsicurl:  ./srcs/vsicurl.hpp 
# 	$(CXX) $(CXXFLAGS) $(INCLUDES) ./srcs/vsicurl.cpp -o ./bins/vsdiurl  $(LDFLAGS) 


R_DEPS := $(addprefix $(OBJ_DIR)/deps/,$(SRCS:.cpp=.d))
NDVI_WORKER_DEPS := $(addprefix $(OBJ_DIR)/deps/,$(NDVI_WORKER_SRCS:.cpp=.d))
OLD_DEPS := $(addprefix $(OBJ_DIR)/deps/,$(addsuffix .d,$(sort $(OLD_TIFFVIS_NAMES) $(OLD_TIFFINFO_NAMES))))
DEPS := $(R_DEPS) $(NDVI_WORKER_DEPS) $(OLD_DEPS)

OLD_TIFFVIS_NAMES    := CacheRead NDVI_NDWI tiffVisualizer
OLD_TIFFINFO_NAMES := CacheRead tiffInfo

OLD_TIFFVIS_OBJS     := $(addprefix $(OBJ_DIR)/,$(addsuffix .o,$(OLD_TIFFVIS_NAMES)))
OLD_TIFFINFO_OBJS  := $(addprefix $(OBJ_DIR)/,$(addsuffix .o,$(OLD_TIFFINFO_NAMES)))
# DEPS             := $(addprefix $(OBJ_DIR)/deps/,$(addsuffix .d,$(sort $(OLD_TIFFVIS_NAMES) $(OLD_TIFFINFO_NAMES))))

debugInfo:
	@echo OLD_TIFFVIS_OBJS $(OLD_TIFFVIS_OBJS)
	@echo OLD_TIFFINFO_NAMES $(OLD_TIFFINFO_NAMES)
	@echo DEPS $(DEPS)

 
o_vsdicurl: 
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(LDFLAGS) ./srcs/oldcpps_ref/vsicurl_via_url.cpp -o ./bins/o_vsdiurl 



o_tiffvis: CXXFLAGS += $(SDL2_CFLAGS)
o_tiffvis: LDFLAGS += $(SDL2_LDFLAGS)
o_tiffvis: $(OLD_TIFFVIS_OBJS)
	@mkdir -p bins
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(OLD_TIFFVIS_OBJS) -o ./bins/o_tiffVisualizer $(LDFLAGS)

o_tiffinfo: CXXFLAGS += $(SDL2_CFLAGS)
o_tiffinfo: LDFLAGS += $(SDL2_LDFLAGS)
o_tiffinfo: $(OLD_TIFFINFO_OBJS)
	@mkdir -p bins
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(OLD_TIFFINFO_OBJS) -o ./bins/tiffInfo $(LDFLAGS)


# $(OBJ_DIR)/%.o: srcs/oldcpps_ref/%.cpp srcs/%.cpp
vpath %.cpp srcs/oldcpps_ref srcs

$(OBJ_DIR)/%.o: %.cpp
	@mkdir -p $(dir $@) $(OBJ_DIR)/deps
	$(CXX) $(DEPFLAGS) $(CXXFLAGS) $(INCLUDES) -MF $(OBJ_DIR)/deps/$*.d -c $< -o $@

# $(OBJ_DIR)/%.o: src/oldcpps_ref/%.cpp
# 	@mkdir -p $(dir $@)
# 	$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

-include $(DEPS)
# tiffvis: CacheRead.o NDVI_NDWI.o	
# 	$(CXX) $(CXXFLAGS) $(INCLUDES) $(LDFLAGS) ./cpp/ ./cpp/tiffVisualizer.cpp -o ./bins/tiffVisualizer


clean:
	rm -rf $(OBJ_DIR)

#clang++ -std=c++23 -Wall -g $(sdl2-config --cflags) -Iinclude -I/usr/include/gdal vsicurl_via_url.cpp -o vsdiurl -lgdal -lSDL2
#clang++ -std=c++23 -Wall -g $(sdl2-config --cflags) -Iinclude -I/usr/include/gdal tiffMergeToRGB.cpp -o tiffMergeToRGB -lgdal

# doWork:
# 	$(THECMD)
