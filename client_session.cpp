#include "client_session.h"
#include "sstream"
#include <boost/algorithm/string/split.hpp>
#include <boost/algorithm/string/classification.hpp>


void ClientSession::start() {
     // 添加错误检查
     boost::system::error_code ec;
     auto endpoint = mDevice.mDeviceSocket->remote_endpoint(ec);
     std::cout << "[Thread " << std::this_thread::get_id();
     if (!ec) {
         std::cout << "New client connected: " << endpoint << std::endl;
         boost::asio::socket_base::keep_alive option(true);
         mDevice.mDeviceSocket->set_option(option, ec);
         if(!ec)
         {
         }else
         {
             std::cout << "New client connected (无法设置keep alive: " << ec.message() << ")" << std::endl;      
         }
        
        } else {
         std::cout << "New client connected (无法获取端点信息: " << ec.message() << ")" << std::endl;
     }
     
     do_read();
}

// 设置客户端分组和设备类型（认证后调用）
bool ClientSession::set_info(const std::string& cmd) {
    boost::unique_lock<boost::shared_mutex>write_lock(mutex_);
    return mDevice.parseCmdAndUpdateGroups(cmd);
}

// 获取客户端信息
GroupBits ClientSession::get_group() const {
    boost::shared_lock<boost::shared_mutex>read_lock(mutex_);
   
    return mDevice.mGroupID;
}

std::string ClientSession::get_group_str() const
{
    boost::shared_lock<boost::shared_mutex>read_lock(mutex_);
    std::ostringstream oss;
    oss << "Groups:";
    bool first = true;
    for (size_t i = 0; i < mDevice.mGroupID.size(); ++i) {
        if (mDevice.mGroupID.test(i)) {
            if (!first) {
                oss << ", ";
            }
            oss << i;
            first = false;
        }
    }
    return oss.str();
}

TianTongDevice::DeviceType ClientSession::get_device_type() const {
    boost::shared_lock<boost::shared_mutex>read_lock(mutex_);
    return mDevice.mDeviceType;
}

std::string ClientSession::get_device_type_str() const
{
    boost::shared_lock<boost::shared_mutex>read_lock(mutex_);
    std::ostringstream oss;
    oss << "Device Type: ";
    switch (mDevice.mDeviceType)
    {
    case TianTongDevice::DeviceType::WATER_SURFACE:
        oss << "Water Surface";
        break;
    case TianTongDevice::DeviceType::UNDERWATER:
        oss << "Under Water";
        break;
    default:
        oss << "Unknown";
        break;
    }
    return oss.str();
}

bool ClientSession::is_authenticated() const {
    boost::shared_lock<boost::shared_mutex>read_lock(mutex_);
    return mDevice.isAuthenticated();
}

// 异步发送消息
void ClientSession::async_send(const std::string& message) {
    io_context& io_ctx = mIoContext;
    io_ctx.post([self = shared_from_this(), message]() {
        boost::unique_lock<boost::mutex>lock(self->write_mutex_);
        bool write_in_progress = !self->write_queue_.empty();
        self->write_queue_.push_back(message);
        if (!write_in_progress) {
            self->do_write();
        }
    });
}

// 异步读取数据
void ClientSession::do_read() {
    auto self = shared_from_this();
    auto buffer_ = boost::make_shared<shared_buffer>(BUFFER_SIZE, true);
    socket()->async_read_some(buffer_->asio_buff(), [this, self, buffer_](const boost::system::error_code& ec, size_t bytes_transferred) {
        if (!ec && bytes_transferred > 0) {
            std::string message(buffer_->data(), bytes_transferred);
            std::cout << "[Thread " << std::this_thread::get_id() ;
            boost::system::error_code ec;
            auto endpoint = socket()->remote_endpoint(ec);
            if (!ec) {
                std::cout << "Received from " << endpoint << ": " << message << std::endl;
            } else {
                std::cout << "Received from unknown endpoint: " << message << "Error:" << ec.message() << std::endl;
            }

            // // 处理消息：首次消息为认证消息（格式：group:device_type）
            // if (!is_authenticated()) {
            //     handle_authentication(message); 
            // } else {
            //     // 转发消息到同分组不同设备类型的客户端
            //     TcpServer::get_instance().forward_message(
            //         shared_from_this(), message);
            // }
            start_process_received_data_timeout_timer();
            received_buffer_.append(message);
            process_received_data();

            // 继续读取下一条消息
            do_read();
        } else {
            // 连接关闭，从服务器中移除
            std::cout << "[Thread " << std::this_thread::get_id() << "] Client disconnected: " << std::endl;
            std::cerr << "Disconnect reason: " << ec.message() << " (error code: " << ec.value() << ")" << std::endl;
            TcpServer::get_instance().remove_client(shared_from_this());
        }
    });

}

// 处理认证消息
void ClientSession::handle_authentication(const std::string& auth_msg) {
    if(set_info(auth_msg))
    {
        TcpServer::get_instance().add_authenticated_client(shared_from_this());
        // 添加错误检查
        boost::system::error_code ec;
        auto endpoint = mDevice.mDeviceSocket->remote_endpoint(ec);
        if (!ec) {
            std::cout << "Client authenticated: " << endpoint << std::endl;
        } else {
            std::cout << "Client authenticated (无法获取端点信息: " << ec.message() << ")" << std::endl;
        }
        mDevice.printAllJoinedGroups();
    } else
    {
        std::cout << "Authentication failed: invalid format (expected: group:device_type)" << std::endl;
    }
}

void ClientSession::do_write()
{
    auto self = shared_from_this();
    auto buffer_ = boost::make_shared<shared_buffer>(BUFFER_SIZE, true);
    async_write(
        *(mDevice.mDeviceSocket),
        buffer(write_queue_.front().data(), write_queue_.front().size()),
        [this, self](const boost::system::error_code& ec, size_t /*bytes_transferred*/) {
            if (!ec) {
                boost::unique_lock<boost::mutex>lock(write_mutex_);
                write_queue_.pop_front();
                if (!write_queue_.empty()) {
                    do_write();
                }
            } else {
                // 写入失败，关闭连接
                TcpServer::get_instance().remove_client(shared_from_this());
            }
        }
    );
}

void ClientSession::process_received_data()
{
    std::cout << "Processing received data..." << std::endl;
    ProtocolType type = ProtocolType::TIMEOUT;
    while (!received_buffer_.empty()) {
        // 检查消息类型并提取完整消息
        size_t message_length = 0;
        std::string message;
        
        if (received_buffer_.find("INFO#") == 0) {
            // 处理 INFO#...#END 格式的消息
            size_t end_pos = received_buffer_.find("#END");
            if (end_pos != std::string::npos) {
                message_length = end_pos + 4; // 包括"#END"
                message = received_buffer_.substr(0, message_length);
                type = ProtocolType::INFO;
            } else {
                // 不完整的消息，等待更多数据
                error_count_++;
                break;
            }
        } else if (received_buffer_.find("CEK") == 0) {
            // 处理 CEK 消息（假设是固定长度或者有其他标识）
            message_length = 3; // "CEK"的长度
            if (received_buffer_.length() >= message_length) {
                message = received_buffer_.substr(0, message_length);
                type = ProtocolType::CEK;
            } else {
                error_count_++;
                break; // 数据不完整
            }
        } else if (received_buffer_.length() >= 2 && 
                  static_cast<unsigned char>(received_buffer_[0]) == 0xA5 && 
                  static_cast<unsigned char>(received_buffer_[1]) == 0x5A) {
            // 处理 A5 5A 二进制协议
            if (received_buffer_.length() >= 3) {
                // 获取长度字段第3字节是长度）
                unsigned char len_high = static_cast<unsigned char>(received_buffer_[2]);
                // unsigned char len_low = static_cast<unsigned char>(received_buffer_[3]);
                uint8_t length = len_high;
                
                message_length = len_high; // 整包长度
                if (received_buffer_.length() >= message_length) {
                    message = received_buffer_.substr(0, message_length);
                    type = ProtocolType::DATA;
                } else {
                    error_count_++;
                    break; // 数据不完整
                }
            } else {
                error_count_++;
                break; // 头部数据不完整
            }
        } else {
            // 未知协议格式，跳过部分数据避免死循环
            received_buffer_.erase(0, 1);
            type = ProtocolType::UNKNOWN;   
            continue;
        }
        
        // 处理提取出的完整消息
        if (!message.empty()) {
            std::cout << "[Thread " << std::this_thread::get_id();
            boost::system::error_code ec;
            auto endpoint = socket()->remote_endpoint(ec);
            if (!ec) {
                std::cout << "Received complete message from " << endpoint << ": " << message << std::endl;
            } else {
                std::cout << "Received complete message from unknown endpoint: " << message << std::endl;
            }
            
            // 根据消息类型处理
            // if (!is_authenticated()) {
            if (type == ProtocolType::INFO) {
                handle_authentication(message); 
            } else if(type == ProtocolType::DATA) {
                TcpServer::get_instance().forward_message(shared_from_this(), message);
            }else if(type == ProtocolType::CEK)
            {
                TcpServer::get_instance().forward_message_cek(shared_from_this());
            }
            
            // 从缓冲区中移除已处理的消息
            received_buffer_.erase(0, message_length);
        }
    }
    // 接收数据超时处理
    if(type != ProtocolType::TIMEOUT)
    stop_process_received_data_timeout_timer();
    //超出最大缓冲区大小处理
    if(received_buffer_.size() > MAX_BUFFER_SIZE)
    {
        std::cout << "[Thread " << std::this_thread::get_id() << "]";
        std::cout << "Received buffer size exceeds maximum limit. Clearing buffer..." << std::endl;
        received_buffer_.clear();
    }
    //接收数据不完整处理，如果错误次数超过最大限制，则清空缓冲区
    if(error_count_ > MAX_ERROR_COUNT)
    {
        std::cout << "[Thread " << std::this_thread::get_id() << "]";
        std::cout << "Error count exceeds maximum limit. Closing connection..." << std::endl;
        received_buffer_.clear();
    }
    
}

void ClientSession::start_process_received_data_timeout_timer()
{
    auto self = shared_from_this();
        // 重置定时器到期时间（10秒后）
        timeout_timer_.expires_from_now(boost::posix_time::seconds(TIMEOUT_SECONDS_));
        // 设置超时回调
        timeout_timer_.async_wait([this, self](const boost::system::error_code& ec) {
            // 忽略“定时器被取消”的错误（正常停止定时器时触发）
            if (ec == boost::asio::error::operation_aborted) {
                return;
            }

            // 超时触发：执行异常处理
            if (!ec ) {
                handle_timeout_exception();
            }
        });
}

void ClientSession::stop_process_received_data_timeout_timer()
{
    boost::system::error_code ec;
    timeout_timer_.cancel(ec); // 取消定时器
    if (ec) {
        std::cerr << "Stop timeout timer failed: " << ec.message() << std::endl;
    }
}

void ClientSession::handle_timeout_exception()
{
    std::cout << "Timeout exception: " << std::endl;
    received_buffer_.clear();
}
