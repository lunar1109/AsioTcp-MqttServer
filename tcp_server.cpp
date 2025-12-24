#include "tcp_server.h"
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/asio/error.hpp>
#include <iostream>
#include "tiantonginfo.h"

using namespace std;
using namespace boost;
using asio::ip::tcp;

void TcpServer::tcp_server()
{
    // cout << "tcp_server start!" << endl;
    // boost::system::error_code ec;
    
    // try
    // {
    //     // 创建io_context并检查
    //     io_context = boost::make_shared<asio::io_context>();
    //     if (!io_context)
    //     {
    //         cerr << "创建io_context失败!" << endl;
    //         return;
    //     }

    //     // 创建endpoint并验证地址
    //     tcp::endpoint endpoint;
    //     try
    //     {
    //         endpoint = tcp::endpoint(
    //             asio::ip::address::from_string(ENTH0_ADDR), 
    //             ENTH0_PORT
    //         );
    //         cout << "使用地址: " << ENTH0_ADDR << ", 端口: " << ENTH0_PORT << endl;
    //     }
    //     catch (const std::exception& e)
    //     {
    //         cerr << "endpoint初始化失败: " << e.what() << endl;
    //         return;
    //     }

    //     // 创建并配置acceptor
    //     acceptor = boost::make_shared<tcp::acceptor>(*io_context);
    //     if (!acceptor)
    //     {
    //         cerr << "创建acceptor失败!" << endl;
    //         return;
    //     }

    //     // 分步配置acceptor，每步都检查错误
    //     acceptor->open(endpoint.protocol(), ec);
    //     if (ec)
    //     {
    //         cerr << "打开acceptor失败: " << ec.message() << endl;
    //         return;
    //     }

    //     // // 设置端口复用（必须在 bind() 之前调用！）
    //     acceptor->set_option(tcp::acceptor::reuse_address(true), ec);
    //     if (ec)
    //     {
    //         cerr << "设置端口复用失败: " << ec.message() << endl;
    //         return;
    //     }

    //     // 绑定地址和端口
    //     acceptor->bind(endpoint, ec);
    //     if (ec)
    //     {
    //         cerr << "绑定地址失败: " << ec.message() << endl;
    //         // 常见绑定失败原因：地址已被占用、无权限使用该端口
    //         if (ec == asio::error::address_in_use)
    //         {
    //             cerr << "错误原因：地址和端口已被占用，请检查是否有其他进程使用该端口" << endl;
    //         }
    //         else if (ec == asio::error::no_permission)
    //         {
    //             cerr << "错误原因：没有权限使用该端口（1-1024端口需要管理员权限）" << endl;
    //         }
    //         return;
    //     }

    //     // 开始监听
    //     acceptor->listen(MAX_LISTENERS, ec);
    //     if (ec)
    //     {
    //         cerr << "监听失败: " << ec.message() << endl;
    //         return;
    //     }
    //     cout << "开始监听，最大等待连接数: " << MAX_LISTENERS << endl;

    //     // 创建socket
    //     socket = boost::make_shared<tcp::socket>(*io_context);
    //     if (!socket)
    //     {
    //         cerr << "创建socket失败!" << endl;
    //         return;
    //     }

    //     // 等待连接
    //     cout << "等待客户端连接..." << endl;
    //     acceptor->accept(*socket, ec);
    //     socket->available();
    //     if (ec)
    //     {
    //         cerr << "接受连接失败: " << ec.message() << endl;
    //         return;
    //     }

    //     cout << "tcp_server connect success!" << endl;
    //     cout << "client ip:" << socket->remote_endpoint().address().to_string() 
    //          << " port:" << socket->remote_endpoint().port() << endl;

    //     // 循环读取数据
    //     while (true)
    //     {
    //         char buf[BUFFER_SIZE];
    //         size_t len = socket->read_some(asio::buffer(buf), ec);

    //         if (ec)
    //         {
    //             if (ec == asio::error::eof)
    //             {
    //                 cout << "客户端断开连接" << endl;
    //             }
    //             else
    //             {
    //                 cerr << "读取数据错误: " << ec.message() << endl;
    //             }
    //             break;
    //         }

    //         if (len > 0)
    //         {
    //             cout << "收到数据: " << string(buf, len) << endl;
    //             // 回显"ok"
    //             asio::write(*socket, asio::buffer("ok", 2), ec);
    //             if (ec)
    //             {
    //                 cerr << "发送响应失败: " << ec.message() << endl;
    //                 break;
    //             }
    //         }
    //     }
    // }
    // catch (const std::exception& e)
    // {
    //     std::cerr << "发生异常: " << e.what() << endl;
    // }

    // // 确保资源正确释放
    // cout << "关闭连接和资源" << endl;
    // if (socket && socket->is_open())
    // {
    //     boost::system::error_code ec;
    //     socket->close(ec);
    //     if (ec)
    //         cerr << "关闭socket失败: " << ec.message() << endl;
    // }
    
    // if (acceptor && acceptor->is_open())
    // {
    //     boost::system::error_code ec;
    //     acceptor->close(ec);
    //     if (ec)
    //         cerr << "关闭acceptor失败: " << ec.message() << endl;
    // }
}

// 启动服务器
void TcpServer::run() {
    try {
        if(io_context)
        {}
        else{
            io_context = boost::make_shared<asio::io_context>();
        }
        mqtt_client = std::make_shared<MqttAsyncClient>(*io_context, MQTT_ADDRESS, MQTT_PORT);
        // 启动线程池
        for (size_t i = 0; i < THREAD_POOL_SIZE; ++i) {
            thread_pool_.emplace_back([this]() { io_context->run(); });
        }
        tcp::endpoint endpoint;
        try
        {
            endpoint = tcp::endpoint(
                asio::ip::address::from_string(ENTH0_ADDR), 
                ENTH0_PORT
            );
            std::cout << "[Thread " << std::this_thread::get_id();
            cout << "使用地址: " << ENTH0_ADDR << ", 端口: " << ENTH0_PORT << endl;
        }
        catch(const std::exception& e)
        {
            std::cerr << "endpoint初始化失败: " << e.what() << '\n';
        }
        
        // 绑定端口并开始监听
        acceptor = boost::make_shared<tcp::acceptor>(*io_context, endpoint);
        std::cout << "Server started on port " << ENTH0_PORT << std::endl;
        std::cout << "Max clients: " << MAX_CLIENTS << ", Thread pool size: " << THREAD_POOL_SIZE << std::endl;
        // acceptor->set_option(tcp::acceptor::reuse_address(true));
        // 设置端口复用
        boost::system::error_code ec;
        acceptor->set_option(tcp::acceptor::reuse_address(true), ec);
        if (ec) {
            std::cerr << "设置端口复用失败: " << ec.message() << std::endl;
            return;
        }
        // 开始监听
        acceptor->listen(MAX_LISTENERS, ec);
        if (ec) {
            std::cerr << "监听失败: " << ec.message() << std::endl;
            return;
        }
        // acceptor->bind(endpoint);
        do_accept(acceptor);

        // 等待所有线程完成
        for (auto& t : thread_pool_) {
            if (t.joinable()) {
                t.join();
            }
        }
        std::cout << "Server stopped" << std::endl;
    } catch (const std::exception& e) {
        std::cerr << "Server error: " << e.what() << std::endl;
    }
}

void TcpServer::stop() {
    if(mqtt_client)
    {
        mqtt_client->stop();
    }
    if(io_context)
    {
        io_context->stop();
    }
    mqtt_client = nullptr;
}

TianTongDevice::DeviceType TcpServer::get_device_type_form_topic(mqtt::buffer& topic)
{
    if(topic.empty())
    return TianTongDevice::DeviceType::UNKNOWN;
    if(topic.find("zx/2105/1/0") != 0)
    {
        return TianTongDevice::DeviceType::WATER_SURFACE;
    }else if(topic.find("zx/2105/1/1") != 0)
    {
        return TianTongDevice::DeviceType::UNDERWATER;
    }else
    {
        return TianTongDevice::DeviceType::UNKNOWN;
    }
}

int TcpServer::get_group_id_from_topic(mqtt::buffer &topic)
{
    if(topic.empty())
    return 0;
    std::string topic_str(topic.data(), topic.size());
    size_t last_slash_pos = topic_str.rfind('/');
    if(last_slash_pos == std::string::npos || last_slash_pos == topic_str.size() - 1)
    {
        std::cout << "Get group id error : Invalid topic format" << std::endl;
        return -1;
    }
    std::string num_str = topic_str.substr(last_slash_pos + 1);
    try {
        return std::stoi(num_str); // 转为int，如需long用stol，浮点用stof/stod
    } catch (const std::exception& e) {
        throw std::invalid_argument("最后一个/后不是有效数字: " + num_str);
    }
    return 0;
}

io_context_ptr TcpServer::get_iocontext()
{
    return io_context;
}
void TcpServer::do_accept(acceptor_ptr acceptor) {
    auto client = std::make_shared<ClientSession>(*io_context);
    acceptor->async_accept(
        *(client->socket()),
        [this, acceptor, client](const boost::system::error_code& ec) {
            if (!ec) {
                // 检查连接数限制
                boost::shared_lock<boost::shared_mutex>reader_lock(clients_mutex_);
                bool server_full = clients_.size() >= MAX_CLIENTS;
                if (server_full) {
                    boost::system::error_code ec_close;
                    client->socket()->shutdown(tcp::socket::shutdown_both, ec_close);
                    client->socket()->close(ec_close);
                    std::cout << "Rejected new client: server is full" << std::endl;
                } else {
                    client->start();
                }
            }

            // 继续接受下一个连接
            do_accept(acceptor);
        }
    );
}

void TcpServer::add_authenticated_client(std::shared_ptr<ClientSession> client)
{
    boost::unique_lock<boost::shared_mutex> writer_lock(clients_mutex_);
    if (clients_.size() >= MAX_CLIENTS) {
        client->async_send("Server is full: max clients=" + std::to_string(MAX_CLIENTS));
        boost::system::error_code ec;
        client->socket()->shutdown(tcp::socket::shutdown_both, ec);
        client->socket()->close(ec);
        return;
    }

    // 按分组和设备类型索引
    GroupBits group = client->get_group();
    auto device_type = client->get_device_type();
    clients_.insert(client);
    for(size_t i = group.find_first(); i != group.npos; i = group.find_next(i))
    {
        group_clients_[i][device_type].insert(client);
    }
    
}

    // 移除客户端
void TcpServer::remove_client(std::shared_ptr<ClientSession> client) {
    boost::unique_lock<boost::shared_mutex> writer_lock(clients_mutex_);
    if (!client->is_authenticated()) {
        return;
    }

    GroupBits group = client->get_group();
    auto device_type = client->get_device_type();

    for(int i = group.find_first(); i != group.npos; i = group.find_next(i))
    {
            auto group_it = group_clients_.find(i);
            if (group_it != group_clients_.end()) {
                auto type_it = group_it->second.find(device_type);
                if (type_it != group_it->second.end()) {
                    type_it->second.erase(client);
                    if (type_it->second.empty()) {
                        group_it->second.erase(type_it);
                    }
                }
                if (group_it->second.empty()) {
                    group_clients_.erase(group_it);
                }
            }
    }
    // 从索引中移除
    // auto group_it = group_clients_.find(group);
    // if (group_it != group_clients_.end()) {
    //     auto type_it = group_it->second.find(device_type);
    //     if (type_it != group_it->second.end()) {
    //         type_it->second.erase(client);
    //         if (type_it->second.empty()) {
    //             group_it->second.erase(type_it);
    //         }
    //     }
    //     if (group_it->second.empty()) {
    //         group_clients_.erase(group_it);
    //     }
    // }

    // 从客户端集合中移除
    clients_.erase(client);
}

void TcpServer::forward_message(std::shared_ptr<ClientSession> sender, const std::string& message)
{
    boost::shared_lock<boost::shared_mutex> reader_lock(clients_mutex_);
    GroupBits group = sender->get_group();
    auto sender_type = sender->get_device_type();
    sender->async_send("raden");
    // 构建转发消息（包含发送者信息）
    string forward_msg = "[From " + sender->get_device_type_str() + "] " + message;
    auto msg_ptr = std::make_shared<std::string>(forward_msg);
    // 查找同分组的所有设备类型
    for(int i = group.find_first(); i != group.npos; i = group.find_next(i))
    {
        auto group_it = group_clients_.find(i);
        if (group_it == group_clients_.end()) {
            std::cout << "No clients in group: " << i << std::endl;
            return;
        }
        // 遍历同分组的所有不同设备类型
        for (const auto& [device_type, clients] : group_it->second) {
            if (device_type != sender_type) { // 排除发送者自身类型
                for (const auto& client : clients) {
                    if (auto ptr = client.lock()) { // 检查客户端是否还在线
                        ptr->async_send(*msg_ptr);
                    }
                }
            }
        }
    }

    

    // // 遍历同分组的所有不同设备类型
    // for (const auto& [device_type, clients] : group_it->second) {
    //     if (device_type != sender_type) { // 排除发送者自身类型
    //         for (const auto& client : clients) {
    //             if (auto ptr = client.lock()) { // 检查客户端是否还在线
    //                 ptr->async_send(forward_msg);
    //             }
    //         }
    //     }
    // }
}

void TcpServer::forward_mqtt_message(mqtt::buffer topic, mqtt::buffer message)
{
    boost::shared_lock<boost::shared_mutex> reader_lock(clients_mutex_);
    std::string forward_msg = "[From MQTT] " + std::string(message.data(), message.size());
    TianTongDevice::DeviceType sender_type = get_device_type_form_topic(topic);
    int groupID = get_group_id_from_topic(topic);
    auto group_it = group_clients_.find(groupID - 1);
    if (group_it == group_clients_.end()) {
        std::cout << "No clients in group: " << groupID << std::endl;
        return;
    }
    // 遍历同分组的所有不同设备类型
    for (const auto& [device_type, clients] : group_it->second) {
        if (device_type != sender_type) { // 排除发送者自身类型
            for (const auto& client : clients) {
                if (auto ptr = client.lock()) { // 检查客户端是否还在线
                    ptr->async_send(forward_msg);
                }
            }
        }
    }
}

void TcpServer::forward_message_cek(std::shared_ptr<ClientSession> sender)
{
    boost::shared_lock<boost::shared_mutex> reader_lock(clients_mutex_);
    sender->async_send("CEK");
}
