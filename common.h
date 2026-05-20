#ifndef COMMON_H
#define COMMON_H

#include <cstdint>
#include <string>
#include <vector>
#include <array>
#include <boost/asio.hpp>
#include <boost/dynamic_bitset.hpp>
#include <boost/shared_array.hpp>
#include <memory>
#include <cstring>
#include <stdexcept> // 添加异常处理所需头文件
#include <boost/enable_shared_from_this.hpp>

// 版本信息
#define SERVER_VERSION "Server Version ：TianTongServerAsio-V1.0.9"

//公共宏定义
#define BUFFER_SIZE 1024
// #define CONCURRENT_MAX 1000
// #define XIAN_DEVICE_START_INDEX 5
// #define MAX_TOPICS 512

/************************************************/
//mqtt服务器宏定义
#define MQTT_ADDRESS     ("39.103.217.179")
#define MQTT_PORT        (10200)
#define CLIENTID    ("TJUAsyncClient256")
//#define PUB_TOPIC   "hzztest/send"
//#define SUB_TOPIC   "hzztest/recv"
#define PUB_TOPIC     ("zx/2105/1/")
#define SUB_TOPIC     ("zx/2105/1/#")
//#define QOS         1
#define MQTT_KEEPALIVE_TIME     (60)
#define USERNAME    "admin"
#define PASSWORD    "admin"
#define MAX_TOPICS 512  // 由于每个设备类型有256个分组，总共需要订阅512个主题
/**************************************************/

/************************************************/
//tcp服务器宏定义
#define ENTH0_ADDR	"0.0.0.0"  // 设置IP地址，其他情况要使用ifconfig下面输出的网络地址 这样切换到其他ip的时候服务器可以正常运行
#define ENTH0_PORT	(8888)
#define MAX_LISTENERS 10
/************************************************/
//日志宏定义
#define LOG_FILE_PATH ("logs-8888")
#define LOG_FILE_NAME ("logs-8888/server_%Y%m%d.log")


typedef boost::shared_ptr<boost::asio::io_context> io_context_ptr;
typedef boost::shared_ptr<boost::asio::ip::tcp::acceptor> acceptor_ptr;
typedef boost::shared_ptr<boost::asio::ip::tcp::socket> socket_ptr;

using GroupBits = boost::dynamic_bitset<>; // 若需显式固定256位：boost::dynamic_bitset<256>

const int MAX_GROUPS = 256;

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

struct shared_buffer {
    boost::shared_array<char> buffer;
    size_t size;

    shared_buffer(size_t size, bool zero_init = false) : size(size) {
        if (size == 0) {
            buffer.reset();
            return;
        }
        try {
            buffer = boost::shared_array<char>(new char[size]);
        } catch (const std::bad_alloc& e) {
            throw std::runtime_error("shared_buffer allocation failed: " + std::string(e.what()) + 
                                   " (requested size: " + std::to_string(size) + ")");
        }
        if (zero_init) {
            memset(buffer.get(), 0, size);
        }
    }

    boost::asio::mutable_buffers_1 asio_buff() {
        return boost::asio::buffer(buffer.get(), size);
    }

    boost::asio::const_buffers_1 const_asio_buff() const {
        return boost::asio::const_buffers_1(buffer.get(), size);
    }

    bool empty() const { return size == 0; }

    char* data() { return buffer.get(); }
    const char* data() const { return buffer.get(); }
    size_t length() const { return size; }
};

inline std::string to_hex_string(const std::string &data)
{
    std::string result;
    result.reserve(data.length() * 3); // 预留空间，每个字节最多3个字符(XX_)
    
    for (unsigned char c : data) {
        char hex[4];
        snprintf(hex, sizeof(hex), "%02X ", c);
        result += hex;
    }
    
    // 移除末尾多余的空格
    if (!result.empty()) {
        result.pop_back();
    }
    
    return result;
}

// TianTongDevice Client info

#endif