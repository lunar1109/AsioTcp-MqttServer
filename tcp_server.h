#ifndef TCP_SERVER_H
#define TCP_SERVER_H
#include <iostream>
#include "boost/asio.hpp"
#include "boost/shared_array.hpp"
#include "boost/asio/buffer.hpp"
#include "common.h"
#include "tiantonginfo.h"
#include "client_session.h"
#include <vector>
#include <unordered_map>
#include <unordered_set>
#include "mqtt_async_client.h"

// 优化后的 shared_buffer 结构体

const size_t THREAD_POOL_SIZE = 2;       // 线程池大小（建议等于CPU核心数）

class ClientSession;

// 4. 放置 std::hash 和 std::equal_to 的特化（核心部分）
namespace std {
    // 特化 std::hash<std::weak_ptr<ClientSession>>
    template <>
    struct hash<std::weak_ptr<ClientSession>> {
        size_t operator()(const std::weak_ptr<ClientSession>& wp) const {
            if (auto sp = wp.lock()) {
                return std::hash<std::shared_ptr<ClientSession>>()(sp);
            }
            return 0;
        }
    };

    // 特化 std::equal_to<std::weak_ptr<ClientSession>>
    template <>
    struct equal_to<std::weak_ptr<ClientSession>> {
        bool operator()(const std::weak_ptr<ClientSession>& wp1, const std::weak_ptr<ClientSession>& wp2) const {
            auto sp1 = wp1.lock();
            auto sp2 = wp2.lock();
            if (!sp1 || !sp2) return false;
            
            // 方案 B（按内存地址比较）：仅需 ClientSession 前向声明，推荐优先用这个！
            return sp1.get() == sp2.get();
            
            // 方案 A（按对象内容比较）：必须放在 ClientSession 完整定义之后！
            // return *sp1 == *sp2;
        }
    };
}

class TcpServer{
private:
    TcpServer() = default;
    ~TcpServer() = default;
    TcpServer(const TcpServer&) = delete;
    TcpServer& operator=(const TcpServer&) = delete;
    std::vector<TianTongDevice> mTianTongDevices;
    io_context_ptr io_context;
    acceptor_ptr acceptor;
    socket_ptr socket;
    std::vector<std::thread> thread_pool_;               // 线程池
    std::unordered_set<std::shared_ptr<ClientSession>> clients_; // 所有已认证客户端
    // 分组索引：group int -> device_type -> weak_ptr<ClientSession>
    std::unordered_map<int, std::unordered_map<TianTongDevice::DeviceType, std::unordered_set<std::weak_ptr<ClientSession>>>> group_clients_;
    mutable boost::shared_mutex clients_mutex_;            // 保护客户端集合的读写锁
    std::shared_ptr<MqttAsyncClient> mqtt_client;
	static constexpr auto LOCK_TIMEOUT = boost::chrono::milliseconds(5000); // 5秒超时

    

    // 接受新连接
    void accept_new_connection();
    //处理客户端消息
    void handle_client(boost::shared_ptr<boost::asio::ip::tcp::socket> socket);
    //设置socket选项
    void set_socket_option(boost::shared_ptr<boost::asio::ip::tcp::socket> socket);

    TianTongDevice::DeviceType get_device_type_form_topic(mqtt::buffer& topic);
    int get_group_id_from_topic(mqtt::buffer& topic);
    // 信号处理函数（支持优雅关闭）
    // 在 tcp_server.h 中声明为 static
    //static void signal_handler(const boost::system::error_code& ec, int signum, io_context_ptr io_ctx);
public:
    // 获取单例实例
    static TcpServer& get_instance() {
        static TcpServer instance;
        if(instance.io_context == nullptr)
        {
            instance.io_context = boost::make_shared<boost::asio::io_context>();
        }
        return instance;
    }
    io_context_ptr get_iocontext();
    // 启动服务器
    void run();
    void stop();
    void do_accept(acceptor_ptr acceptor);
    // 添加已认证的客户端
    void add_authenticated_client(std::shared_ptr<ClientSession> client);
    // 移除客户端
    void remove_client(std::shared_ptr<ClientSession> client);
    void tcp_server();
    void forward_message(std::shared_ptr<ClientSession> sender, const std::string& message);
    void forward_message_to_mqtt(std::shared_ptr<ClientSession> sender, const std::string& message);
    void forward_mqtt_message(mqtt::buffer topic, mqtt::buffer message);
    void forward_message_cek(std::shared_ptr<ClientSession> sender);
    void forwart_groups_message(std::shared_ptr<ClientSession> sender);
};

#endif