#ifndef TCP_SERVER_H
#define TCP_SERVER_H
#include <iostream>
#include "boost/asio.hpp"
#include "boost/shared_array.hpp"
#include "boost/asio/buffer.hpp"
#include "common.h"

typedef boost::shared_ptr<boost::asio::io_context> io_context_ptr;
typedef boost::shared_ptr<boost::asio::ip::tcp::acceptor> acceptor_ptr;
typedef boost::shared_ptr<boost::asio::ip::tcp::socket> socket_ptr;
//typedef boost::enable_shared_from_this

// struct shared_buffer{
//     boost::shared_array<char> buffer;
//     size_t size;
//     shared_buffer(size_t size) : buffer(new char[size]), size(size) {}
//     boost::asio::mutable_buffers_1 asio_buff() const {
//         return boost::asio::buffer(buffer.get(), size);
//     }
// };

// 优化后的 shared_buffer 结构体
struct shared_buffer {
    boost::shared_array<char> buffer;
    size_t size;

    shared_buffer(size_t size, bool zero_init = false) : size(size) {
        buffer = boost::shared_array<char>(new char[size]);
        if (zero_init) {
            memset(buffer.get(), 0, size);
        }
    }

    boost::asio::mutable_buffers_1 asio_buff() const {
        return boost::asio::buffer(buffer.get(), size);
    }

    boost::asio::const_buffers_1 const_asio_buff() const {
        return boost::asio::const_buffers_1(buffer.get(), size);
    }

    char* data() { return buffer.get(); }
    const char* data() const { return buffer.get(); }
    size_t length() const { return size; }
};

class TcpServer{
private:
    TcpConfig tcp_config;
    io_context_ptr io_context;
    acceptor_ptr acceptor;
    socket_ptr socket;

    // 接受新连接
    void accept_new_connection();
    //处理客户端消息
    void handle_client(boost::shared_ptr<boost::asio::ip::tcp::socket> socket);
    //设置socket选项
    void set_socket_option(boost::shared_ptr<boost::asio::ip::tcp::socket> socket);
public:
    void tcp_server();
};

#endif