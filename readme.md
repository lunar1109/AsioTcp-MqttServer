# 天通卫星通信服务器 (TianTong Server)

这是一个基于 Boost.Asio 的高性能多线程 TCP 服务器，专为天通卫星通信系统设计。服务器支持客户端认证、消息转发和分组通信等功能。

## 功能特性

- **多线程架构**: 使用线程池处理并发连接
- **客户端认证**: 支持基于分组和设备类型的认证机制
- **消息转发**: 在同一分组内的不同设备类型间转发消息
- **分组管理**: 支持 256 位分组标识，灵活的分组策略
- **优雅关闭**: 支持 SIGINT 和 SIGTERM 信号优雅关闭服务器
- **连接限制**: 支持最大客户端连接数限制
- **线程安全**: 使用读写锁保证多线程环境下的数据一致性

## 系统架构

```
+------------------+     +------------------+     +------------------+
|  水面设备客户端  |<--->|                  |<--->|  水下设备客户端  |
+------------------+     |                  |     +------------------+
                         |   TCP 服务器     |
+------------------+     |                  |     +------------------+
|  其他设备客户端  |<--->|                  |<--->|  监控设备客户端  |
+------------------+     +------------------+     +------------------+
```

## 编译要求

- C++17 或更高版本
- Boost 库 (>= 1.70)
- CMake (可选，用于构建管理)

## 编译方法

### 使用 g++ 直接编译

```bash
g++ -std=c++17 -g *.cpp -o tiantong_server -lboost_system -pthread -lboost_thread
```

### 使用 Makefile (推荐)

创建 `Makefile`:

```makefile
CXX = g++
CXXFLAGS = -std=c++17 -g -Wall -Wextra
LIBS = -lboost_system -pthread -lboost_thread
SRCDIR = .
SOURCES = $(wildcard $(SRCDIR)/*.cpp)
TARGET = tiantong_server

$(TARGET): $(SOURCES)
	$(CXX) $(CXXFLAGS) $^ -o $@ $(LIBS)

clean:
	rm -f $(TARGET)

.PHONY: clean
```

然后执行:

```bash
make
```

## 运行方法

```bash
./tiantong_server
```

服务器将在配置的 IP 地址和端口上启动，默认为 `0.0.0.0:9001`。

## 配置说明

服务器配置在 `common.h` 文件中定义:

- [ENTH0_ADDR](file:///home/hzzuser/Hzz/TianTongSever/TianTongServerAsio/common.h#L22-L23): 服务器监听地址 (默认 "172.23.145.2")
- [ENTH0_PORT](file:///home/hzzuser/Hzz/TianTongSever/TianTongServerAsio/common.h#L23-L24): 服务器监听端口 (默认 11001)
- `MAX_CLIENTS`: 最大客户端连接数 (默认 1000)
- `THREAD_POOL_SIZE`: 线程池大小 (默认 2)
- [MAX_LISTENERS](file:///home/hzzuser/Hzz/TianTongSever/TianTongServerAsio/common.h#L24-L25): 最大监听队列长度 (默认 100)
- [BUFFER_SIZE](file:///home/hzzuser/Hzz/TianTongSever/TianTongServerAsio/common.h#L17-L18): 缓冲区大小 (默认 1024 字节)

## 客户端通信协议

### 认证阶段

客户端连接后需要首先发送认证消息:

```
group:device_type
```

其中:
- [group](file:///home/hzzuser/Downloads/boost_1_84_0/boost/format/group.hpp#L470-L471): 分组标识，支持多种格式
- [device_type](file:///home/hzzuser/esp/esp-idf/components/bt/host/bluedroid/bta/include/bta/bta_api.h#L1149-L1149): 设备类型 (0=水面设备, 1=水下设备)

示例:
```
1,3,5:0
```

### 消息转发

认证成功后，客户端发送的任何消息都会被转发给同一分组内其他设备类型的客户端。

## 代码结构

```
.
├── client_session.h/cpp     # 客户端会话管理
├── tcp_server.h/cpp         # TCP 服务器主逻辑
├── tiantonginfo.h/cpp       # 天通设备信息处理
├── common.h                 # 公共配置和类型定义
├── main.cpp                 # 主程序入口
└── README.md                # 本文档
```

## 主要类说明

### TcpServer (tcp_server.h)
- 单例模式的服务器主类
- 管理线程池和 I/O 上下文
- 处理客户端连接和消息转发

### ClientSession (client_session.h)
- 客户端会话类
- 处理单个客户端的读写操作
- 管理客户端状态和认证

### TianTongDevice (tiantonginfo.h)
- 天通设备信息类
- 处理分组和设备类型信息
- 解析客户端认证消息

## 调试和监控

### 日志输出
程序运行时会输出详细的日志信息，包括:
- 客户端连接和断开
- 认证过程
- 消息转发
- 线程活动

### 线程监控
```bash
# 查看进程线程
ps -T -p <pid>

# 使用 top 监控线程
top -H -p <pid>
```

## 故障排除

### 常见问题

1. **端口已被占用**
   ```
   Error: Address already in use
   ```
   解决方法: 更改端口号或终止占用端口的进程

2. **权限不足**
   ```
   Error: Permission denied
   ```
   解决方法: 使用 sudo 运行或更改端口号(>1024)

3. **连接数达到上限**
   ```
   Rejected new client: server is full
   ```
   解决方法: 增加 `MAX_CLIENTS` 配置值

### 调试工具

使用 GDB 调试:
```bash
gdb ./tiantong_server
(gdb) run
# 程序崩溃后
(gdb) bt
```

使用 Valgrind 检查内存问题:
```bash
valgrind --tool=memcheck ./tiantong_server
```

## 扩展开发

### 新功能开发
1. 设备类型设备分组可以随时更新
### 添加新设备类型

1. 在 `TianTongDevice::DeviceType` 枚举中添加新类型
2. 更新 [get_device_type_str()](file:///home/hzzuser/Hzz/TianTongSever/TianTongServerAsio/client_session.h#L49-L49) 方法
3. 修改消息转发逻辑(如需要)

### 自定义分组策略

1. 修改 `GroupBits` 相关处理逻辑
2. 调整分组解析算法
3. 更新分组匹配规则

## 性能优化建议

1. **调整线程池大小**: 根据 CPU 核心数调整 `THREAD_POOL_SIZE`
2. **优化缓冲区大小**: 根据实际消息大小调整 [BUFFER_SIZE](file:///home/hzzuser/Hzz/TianTongSever/TianTongServerAsio/common.h#L17-L18)
3. **连接复用**: 实现连接池减少连接建立开销
4. **批量处理**: 对于高吞吐量场景，实现消息批处理机制

## 贡献指南

1. Fork 项目仓库
2. 创建功能分支 (`git checkout -b feature/AmazingFeature`)
3. 提交更改 (`git commit -m 'Add some AmazingFeature'`)
4. 推送到分支 (`git push origin feature/AmazingFeature`)
5. 开启 Pull Request

## 许可证

本项目仅供学习和研究使用。

## 联系方式

如有问题，请联系项目维护者。