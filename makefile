CXX = /usr/bin/g++
BOOST_ROOT = /usr/local
CXXFLAGS = -std=c++17 -O2 -fPIC \
           -I$(BOOST_ROOT)/include \
           -DBOOST_THREAD_VERSION=5

BUILD_TYPE ?= static

BOOST_LIBS = system thread chrono date_time filesystem atomic log log_setup

ifeq ($(BUILD_TYPE),static)
    CXXFLAGS += -DBOOST_LOG_USE_NATIVE_SYSLOG
    LDFLAGS = -L$(BOOST_ROOT)/lib \
              -static-libstdc++ -static-libgcc \
              -Wl,-Bstatic \
              $(foreach LIB,$(BOOST_LIBS),-lboost_$(LIB)) \
              -Wl,-Bdynamic \
              -pthread -lrt
    TARGET = tiantong_server_static
else
    CXXFLAGS += -DBOOST_LOG_DYN_LINK -DBOOST_LOG_USE_NATIVE_SYSLOG
    LDFLAGS = -L$(BOOST_ROOT)/lib \
              -Wl,-rpath=$(BOOST_ROOT)/lib \
              -pthread \
              $(foreach LIB,$(BOOST_LIBS),-lboost_$(LIB))
    TARGET = tiantong_server
endif

SRC_FILES = $(wildcard *.cpp)
OBJ_FILES = $(patsubst %.cpp, %.o, $(SRC_FILES))
DEP_FILES = $(patsubst %.cpp, %.d, $(SRC_FILES))

-include $(DEP_FILES)

.PHONY: all clean static dynamic help

all: cleanobjs $(TARGET)

static:
	$(MAKE) BUILD_TYPE=static all

dynamic:
	$(MAKE) BUILD_TYPE=dynamic all

cleanobjs:
	rm -rf $(OBJ_FILES) $(DEP_FILES)

$(TARGET): $(OBJ_FILES)
	@echo "🔗 链接生成 $@..."
	$(CXX) $(CXXFLAGS) $^ -o $@ $(LDFLAGS)
	@echo "✅ $@ 构建完成！"
	@file $@
	@-ldd $@ 2>&1 | grep -E "(libboost|not found)" || echo "   ✅ 无 Boost 动态依赖"

%.o: %.cpp
	@echo "🔨 $<..."
	$(CXX) $(CXXFLAGS) -c $< -o $@
	$(CXX) $(CXXFLAGS) -MM -MT $@ $< -MF $(patsubst %.o, %.d, $@)

clean:
	rm -rf $(OBJ_FILES) $(DEP_FILES) tiantong_server tiantong_server_static
	@echo "✅ 清理完成"

help:
	@echo "用法:"
	@echo "  make           - 构建静态版本（推荐，跨系统运行）"
	@echo "  make dynamic   - 构建动态版本"
	@echo "  make clean     - 清理"
	@echo "  make help      - 显示帮助"