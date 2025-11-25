#include "tcp_server.h"
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/asio/error.hpp>
#include <iostream>

using namespace std;
using namespace boost;
using asio::ip::tcp;

void TcpServer::tcp_server()
{
    cout << "tcp_server start!" << endl;
    boost::system::error_code ec;
    
    try
    {
        // 创建io_context并检查
        io_context = boost::make_shared<asio::io_context>();
        if (!io_context)
        {
            cerr << "创建io_context失败!" << endl;
            return;
        }

        // 创建endpoint并验证地址
        tcp::endpoint endpoint;
        try
        {
            endpoint = tcp::endpoint(
                asio::ip::address::from_string(ENTH0_ADDR), 
                ENTH0_PORT
            );
            cout << "使用地址: " << ENTH0_ADDR << ", 端口: " << ENTH0_PORT << endl;
        }
        catch (const std::exception& e)
        {
            cerr << "endpoint初始化失败: " << e.what() << endl;
            return;
        }

        // 创建并配置acceptor
        acceptor = boost::make_shared<tcp::acceptor>(*io_context);
        if (!acceptor)
        {
            cerr << "创建acceptor失败!" << endl;
            return;
        }

        // 分步配置acceptor，每步都检查错误
        acceptor->open(endpoint.protocol(), ec);
        if (ec)
        {
            cerr << "打开acceptor失败: " << ec.message() << endl;
            return;
        }

        // // 设置端口复用（必须在 bind() 之前调用！）
        acceptor->set_option(tcp::acceptor::reuse_address(true), ec);
        if (ec)
        {
            cerr << "设置端口复用失败: " << ec.message() << endl;
            return;
        }

        // 绑定地址和端口
        acceptor->bind(endpoint, ec);
        if (ec)
        {
            cerr << "绑定地址失败: " << ec.message() << endl;
            // 常见绑定失败原因：地址已被占用、无权限使用该端口
            if (ec == asio::error::address_in_use)
            {
                cerr << "错误原因：地址和端口已被占用，请检查是否有其他进程使用该端口" << endl;
            }
            else if (ec == asio::error::no_permission)
            {
                cerr << "错误原因：没有权限使用该端口（1-1024端口需要管理员权限）" << endl;
            }
            return;
        }

        // 开始监听
        acceptor->listen(MAX_LISTENERS, ec);
        if (ec)
        {
            cerr << "监听失败: " << ec.message() << endl;
            return;
        }
        cout << "开始监听，最大等待连接数: " << MAX_LISTENERS << endl;

        // 创建socket
        socket = boost::make_shared<tcp::socket>(*io_context);
        if (!socket)
        {
            cerr << "创建socket失败!" << endl;
            return;
        }

        // 等待连接
        cout << "等待客户端连接..." << endl;
        acceptor->accept(*socket, ec);
        socket->available();
        if (ec)
        {
            cerr << "接受连接失败: " << ec.message() << endl;
            return;
        }

        cout << "tcp_server connect success!" << endl;
        cout << "client ip:" << socket->remote_endpoint().address().to_string() 
             << " port:" << socket->remote_endpoint().port() << endl;

        // 循环读取数据
        while (true)
        {
            char buf[BUFFER_SIZE];
            size_t len = socket->read_some(asio::buffer(buf), ec);

            if (ec)
            {
                if (ec == asio::error::eof)
                {
                    cout << "客户端断开连接" << endl;
                }
                else
                {
                    cerr << "读取数据错误: " << ec.message() << endl;
                }
                break;
            }

            if (len > 0)
            {
                cout << "收到数据: " << string(buf, len) << endl;
                // 回显"ok"
                asio::write(*socket, asio::buffer("ok", 2), ec);
                if (ec)
                {
                    cerr << "发送响应失败: " << ec.message() << endl;
                    break;
                }
            }
        }
    }
    catch (const std::exception& e)
    {
        std::cerr << "发生异常: " << e.what() << endl;
    }

    // 确保资源正确释放
    cout << "关闭连接和资源" << endl;
    if (socket && socket->is_open())
    {
        boost::system::error_code ec;
        socket->close(ec);
        if (ec)
            cerr << "关闭socket失败: " << ec.message() << endl;
    }
    
    if (acceptor && acceptor->is_open())
    {
        boost::system::error_code ec;
        acceptor->close(ec);
        if (ec)
            cerr << "关闭acceptor失败: " << ec.message() << endl;
    }
}
