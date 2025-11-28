#include "common.h"
#include <iostream>
#include "tiantonginfo.h"

using namespace boost::asio;
using ip::tcp;

// 客户端配置参数
const size_t MAX_CLIENTS = 1000;          // 最大客户端数
const uint16_t SERVER_PORT = 9001;       // 服务器端口
const size_t THREAD_POOL_SIZE = 4;       // 线程池大小（建议等于CPU核心数）
const size_t MAX_BUFFER_SIZE = 1024 * 8; // 最大消息长度（8KB）

// 客户端连接类
class ClientSession : public boost::enable_shared_from_this<ClientSession> {
    public:
        ClientSession(io_context& io_ctx) 
        {
            mDevice(io_ctx);
        }
    
        ~ClientSession() {
            std::cout << "Client disconnected: " << socket_.remote_endpoint() 
                      << " (Group: " << group_ << ", Type: " << device_type_ << ")" << std::endl;
        }
    
        tcp::socket& socket() { return socket_; }
    
        // 启动会话（开始异步读取）
        void start() {
            std::cout << "New client connected: " << socket_.remote_endpoint() << std::endl;
            do_read();
        }
    
        // 设置客户端分组和设备类型（认证后调用）
        void set_info(const string& group, const string& device_type) {
            std::unique_lock lock(mutex_);
            group_ = group;
            device_type_ = device_type;
            is_authenticated_ = true;
        }
    
        // 获取客户端信息
        string get_group() const {
            std::shared_lock lock(mutex_);
            return group_;
        }
    
        string get_device_type() const {
            std::shared_lock lock(mutex_);
            return device_type_;
        }
    
        bool is_authenticated() const {
            std::shared_lock lock(mutex_);
            return is_authenticated_;
        }
    
        // 异步发送消息
        void async_send(const string& message) {
            io_context& io_ctx = socket_.get_executor().context();
            io_ctx.post([self = shared_from_this(), message]() {
                std::unique_lock lock(self->write_mutex_);
                bool write_in_progress = !self->write_queue_.empty();
                self->write_queue_.push_back(message);
                if (!write_in_progress) {
                    self->do_write();
                }
            });
        }
    
    private:
        // 异步读取数据
        void do_read() {
            auto self = shared_from_this();
            socket_.async_read_some(
                buffer(buffer_.data(), buffer_.size()),
                [this, self](const boost::system::error_code& ec, size_t bytes_transferred) {
                    if (!ec && bytes_transferred > 0) {
                        string message(buffer_.data(), bytes_transferred);
                        std::cout << "Received from " << socket_.remote_endpoint() 
                                  << ": " << message << std::endl;
    
                        // 处理消息：首次消息为认证消息（格式：group:device_type）
                        if (!is_authenticated()) {
                            handle_authentication(message);
                        } else {
                            // 转发消息到同分组不同设备类型的客户端
                            Server::get_instance().forward_message(
                                shared_from_this(), message);
                        }
    
                        // 继续读取下一条消息
                        do_read();
                    } else {
                        // 连接关闭，从服务器中移除
                        Server::get_instance().remove_client(shared_from_this());
                    }
                }
            );
        }
    
        // 处理认证消息
        void handle_authentication(const string& auth_msg) {
            std::vector<string> parts;
            boost::split(parts, auth_msg, boost::is_any_of(":"), boost::token_compress_on);
            if (parts.size() == 2 && !parts[0].empty() && !parts[1].empty()) {
                set_info(parts[0], parts[1]);
                Server::get_instance().add_authenticated_client(shared_from_this());
                async_send("Authentication success: group=" + parts[0] + ", type=" + parts[1]);
                std::cout << "Client authenticated: " << socket_.remote_endpoint() 
                          << " (Group: " << parts[0] << ", Type: " << parts[1] << ")" << std::endl;
            } else {
                async_send("Authentication failed: invalid format (expected: group:device_type)");
                // 关闭无效连接
                boost::system::error_code ec;
                socket_.shutdown(tcp::socket::shutdown_both, ec);
                socket_.close(ec);
            }
        }
    
        // 异步写入数据
        void do_write() {
            auto self = shared_from_this();
            async_write(
                socket_,
                buffer(write_queue_.front().data(), write_queue_.front().size()),
                [this, self](const boost::system::error_code& ec, size_t /*bytes_transferred*/) {
                    if (!ec) {
                        std::unique_lock lock(write_mutex_);
                        write_queue_.pop_front();
                        if (!write_queue_.empty()) {
                            do_write();
                        }
                    } else {
                        // 写入失败，关闭连接
                        Server::get_instance().remove_client(shared_from_this());
                    }
                }
            );
        }
    
    private:
        TianTongDevice mDevice;
        
        mutable std::shared_mutex mutex_;     // 保护客户端信息的读写锁
        std::mutex write_mutex_;              // 保护写队列的互斥锁
        std::deque<string> write_queue_;      // 写消息队列（防止并发写入冲突）
    };