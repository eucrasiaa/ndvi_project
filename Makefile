CXX  :=clang++ 
CXXFLAGS := -std=c++23 -Wall #-Wextra # -Wpedantic

# CXXFLAGS += -MMD -MP 
INCLUDES :=
LDFLAGS  :=

CXXFLAGS += -MMD -MP
OBJ_DIR  := obj

TIFFVIS_OBJS := $(OBJ_DIR)/cpp/CacheRead.o $(OBJ_DIR)/cpp/NDVI_NDWI.o
TIFFVISALT_OBJS := $(OBJ_DIR)/cpp/CacheRead.o




DEPS         := $(TIFFVIS_OBJS:.o=.d)
# SRCS     := $(wildcard *.cpp) $(wildcard src/*.cpp)
# OBJS      := $(patsubst %.cpp, $(OBJ_DIR)/%.o, $(SRCS))
# DEPS     := $(OBJS:.o=.d)
 

#gdal 
INCLUDES += -Iinclude -I/ucrt64/include/gdal -I/usr/include/gdal
LDFLAGS  += -L/ucrt64/lib -L/usr/lib -lgdal
.DEFAULT_GOAL := noSDL

#sdl2
SDL2_CFLAGS := $(shell sdl2-config --cflags)
SDL2_LDFLAGS := $(shell sdl2-config --libs)

tiffvis: CXXFLAGS += $(SDL2_CFLAGS)
tiffvis: LDFLAGS += $(SDL2_LDFLAGS)

tiffVisAlt: CXXFLAGS += $(SDL2_CFLAGS)
tiffVisAlt: LDFLAGS += $(SDL2_LDFLAGS)

# tiffvis: CXXFLAGS += `sdl2-config --cflags`
# tiffvis: LDFLAGS += `sdl2-config --libs` 



# optimize: CXXFLAGS += -g -O2 -flto -march=native 
# optimize: $(TARGET)
# release: CXXFLAGS += -O2 -flto -march=native -finline-small-functions

go: $
	go run main.go json.go

goBuild:
	go build -o bins/gowebserver

vsdicurl: 
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(LDFLAGS) ./cpp/vsicurl_via_url.cpp -o ./bins/vsdiurl 


tiffvis: $(TIFFVIS_OBJS)
	@mkdir -p bins
	$(CXX) $(CXXFLAGS) $(INCLUDES) ./cpp/tiffVisualizer.cpp $(TIFFVIS_OBJS) -o ./bins/tiffVisualizer $(LDFLAGS)

tiffVisAlt: $(TIFFVISALT_OBJS)
	@mkdir -p bins
	$(CXX) $(CXXFLAGS) $(INCLUDES) ./tmpCpp/tiffInfo.cpp $(TIFFVIS_OBJS) -o ./bins/tiffInfo $(LDFLAGS)


$(OBJ_DIR)/cpp/%.o: cpp/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

-include $(DEPS)
# tiffvis: CacheRead.o NDVI_NDWI.o
# 	$(CXX) $(CXXFLAGS) $(INCLUDES) $(LDFLAGS) ./cpp/ ./cpp/tiffVisualizer.cpp -o ./bins/tiffVisualizer


#clang++ -std=c++23 -Wall -g $(sdl2-config --cflags) -Iinclude -I/usr/include/gdal vsicurl_via_url.cpp -o vsdiurl -lgdal -lSDL2
#clang++ -std=c++23 -Wall -g $(sdl2-config --cflags) -Iinclude -I/usr/include/gdal tiffMergeToRGB.cpp -o tiffMergeToRGB -lgdal

# doWork:
# 	$(THECMD)
