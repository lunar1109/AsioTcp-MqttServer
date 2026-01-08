#pragma once
#include "common.h"
#include <iostream>
// #include <boost/thread/mutex.hpp>
#include <deque>
#include <boost/thread/shared_mutex.hpp>
#include "tiantonginfo.h"
#include <boost/make_shared.hpp>
#include "tcp_server.h"
#include "logger.h"

using namespace boost::asio;

// 客户端配置参数
const size_t MAX_CLIENTS = 1000;          // 最大客户端数
//const uint16_t SERVER_PORT = 9001;       // 服务器端口

const size_t MAX_BUFFER_SIZE = 1024 * 8; // 最大消息长度（8KB）

// 客户端连接类
class ClientSession : public std::enable_shared_from_this<ClientSession> {
    public:
        ClientSession(io_context& io_ctx) : mIoContext(io_ctx),mDevice(io_ctx),timeout_timer_(io_ctx),TIMEOUT_SECONDS_(10)
        {
        }
    
        ~ClientSession() {
            if(!is_closing_.exchange(true))
            {
                if(mDevice.mDeviceSocket->is_open())
                {
                    boost::system::error_code ec;
                    auto endpoint = mDevice.mDeviceSocket->remote_endpoint(ec);
                    mDevice.mDeviceSocket->close(ec);
                    if(!ec)
                    {
                        LOG_INFO << "Client disconnected: " << endpoint;
                        //std::cout << "~Client disconnected: " << endpoint << std::endl;
                    }else
                    {
                        LOG_ERROR << "Client disconnected error: " << ec.message();
                        //std::cerr << "~Client disconnected error: " << ec.message() << std::endl;
                    }
                    //std::cout << "Client disconnected: " << mDevice.mDeviceSocket->remote_endpoint() << std::endl;
                }else
                {
                    LOG_INFO << "~Client already disconnect, Client dispearted: " ;
                    //std::cout << "~Client dispearted: " << std::endl;
                }
                
                
            }
            
        }
    
        socket_ptr socket() { return mDevice.mDeviceSocket; }
    
        // 启动会话（开始异步读取）
        void start();
    
        // 设置客户端分组和设备类型（认证后调用）
        bool set_info(const std::string& cmd);
    
        // 获取客户端信息
        GroupBits get_group() const;
        std::string get_group_str() const;
    
        TianTongDevice::DeviceType get_device_type() const;
        std::string get_device_type_str() const;
    
        bool is_authenticated() const;
    
        // 异步发送消息
        void async_send(const std::string& message);
        
    
    private:
        // 异步读取数据
        void do_read();
    
        // 处理认证消息
        void handle_authentication(const std::string& auth_msg);
    
        // 异步写入数据
        void do_write();

        //数据处理函数
        void process_received_data();

        //处理接收数据超时判断
        void start_process_received_data_timeout_timer();
        void stop_process_received_data_timeout_timer();
        void handle_timeout_exception();
    
        //std::string to_hex_string(const std::string& data);
    private:
        enum class ProtocolType : uint8_t {
            INFO = 0,
            DATA = 1,
            CEK = 2,
            TIMEOUT = 254,
            UNKNOWN = 255
        };
        TianTongDevice mDevice;
        io_context& mIoContext;
        
        mutable boost::shared_mutex mutex_;     // 保护客户端信息的读写锁
        boost::mutex write_mutex_;              // 保护写队列的互斥锁
        boost::mutex process_mutex_;            // 保护处理数据的互斥锁
        std::deque<std::string> write_queue_;   // 写消息队列（防止并发写入冲突）
        std::string received_buffer_;          // 读缓冲区

        boost::asio::deadline_timer timeout_timer_;    // 超时定时器
        const int TIMEOUT_SECONDS_;                    // 超时时间（10秒）

        int error_count_ = 0;
        const int MAX_ERROR_COUNT = 10;

        std::atomic<bool> is_closing_{false};  // 添加原子状态标记
    };