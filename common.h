#ifndef COMMON_H
#define COMMON_H

#include <cstdint>
#include <string>
#include <vector>
#include <array>
#include <boost/asio.hpp>

//公共宏定义
#define BUFFER_SIZE 1024
#define CONCURRENT_MAX 1000
#define XIAN_DEVICE_START_INDEX 5
#define MAX_TOPICS 512

#define ENTH0_ADDR	"172.23.145.2"  // 设置IP地址，其他情况要使用ifconfig下面输出的网络地址
#define ENTH0_PORT	11001
#define MAX_LISTENERS 10

// mqtt 配置
struct MqttConfig {
    std::string address;
    std::string client_id;
    std::string pub_topic;
    std::string sub_topic;
    int qos;
    std::string username;
    std::string password;
};

// TCP服务器配置
struct TcpConfig {
    uint16_t port;
    std::string ip_address;
    int backlog;
};

// 设备类型枚举
enum class DeviceType {
    UNKNOWN = -1,
    WATER_SURFACE = 0,
    UNDERWATER = 1
};


#endif