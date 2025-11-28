#ifndef TCP_SERVER_H
#define TCP_SERVER_H
#include <iostream>
#include "boost/asio.hpp"
#include "boost/shared_array.hpp"
#include "boost/asio/buffer.hpp"
#include "common.h"
#include "tiantonginfo.h"

// 优化后的 shared_buffer 结构体


class TcpServer{
private:
    std::vector<TianTongDevice> mTianTongDevices;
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