#pragma once

#include <mqtt/async_client.hpp>
#include <boost/asio/io_context.hpp>
#include <string>
#include <memory>
#include <iostream>
#include <boost/system/error_code.hpp>


// 声明协议版本别名（v3.1.1）
using MqttAsyncClientV311 = std::shared_ptr<mqtt::callable_overlay<mqtt::async_client<mqtt::tcp_endpoint<boost::asio::ip::tcp::socket, mqtt::strand>>>>;

class MqttAsyncClient {
public:
    MqttAsyncClient(boost::asio::io_context& ioc, const std::string& broker, int port);
    MqttAsyncClient(const MqttAsyncClient&) = delete;
    MqttAsyncClient& operator=(const MqttAsyncClient&) = delete;
    MqttAsyncClient(MqttAsyncClient&&) = default;
    MqttAsyncClient& operator=(MqttAsyncClient&&) = default;
    ~MqttAsyncClient();

    // 启动客户端（异步连接）
    void start();
    // reconnect 重新连接
    void reconnect();
    void send_message(const std::string& topic, const std::string& message);
    void stop();
    bool is_connected() const;
    void stop_reconnect();
private:
    // 绑定所有回调（异步客户端支持）
    void bind_callbacks();

    // 成员变量
    boost::asio::io_context& ioc_;
    MqttAsyncClientV311 client_;
    std::string broker_;
    
    int port_;
    bool is_connected_ = false;
    bool is_stop_connect_ = false;
};