

# 基础配置
CXX = /usr/bin/g++
BOOST_ROOT = /usr/local
CXXFLAGS = -std=c++17 -g -fPIC \
           -I$(BOOST_ROOT)/include \
           -DBOOST_LOG_DYN_LINK \
           -DBOOST_LOG_USE_NATIVE_SYSLOG \
		   -DBOOST_THREAD_VERSION=5  # 适配多线程版本
# 关键修改：库顺序 + 运行时路径
LDFLAGS = -L$(BOOST_ROOT)/lib \
          -Wl,-rpath=$(BOOST_ROOT)/lib \
          -pthread \
          -lboost_system \
          -lboost_thread \
		  -lboost_chrono \
          -lboost_date_time \
          -lboost_filesystem \
          -lboost_atomic \
          -lboost_log \
          -lboost_log_setup  # 必须在最后
SRC_FILES = $(wildcard *.cpp)
OBJ_FILES = $(patsubst %.cpp, %.o, $(SRC_FILES))
DEP_FILES = $(patsubst %.cpp, %.d, $(SRC_FILES))
TARGET = a.out

# 包含依赖文件（忽略不存在的.d）
-include $(DEP_FILES)

# 唯一的默认目标：依赖a.out
.PHONY: all clean
all: $(TARGET)

# 链接生成a.out（依赖所有.o）
$(TARGET): $(OBJ_FILES)
	@echo "🔗 链接生成 $@..."
	$(CXX) $(CXXFLAGS) $^ -o $@ $(LDFLAGS)
	@echo "✅ $@ 构建完成！"

# 编译.o（依赖.cpp，不再显式依赖.d，避免阻塞）
%.o: %.cpp
	@echo "🔨 编译 $< → $@..."
	$(CXX) $(CXXFLAGS) -c $< -o $@
	# 编译的同时生成.d文件（-MT 指定.o为目标）
	$(CXX) $(CXXFLAGS) -MM -MT $@ $< -MF $(patsubst %.o, %.d, $@)

# 清理所有产物
clean:
	@echo "🧹 清理编译产物..."
	rm -rf $(OBJ_FILES) $(TARGET) $(DEP_FILES)
	@echo "✅ 清理完成！"

