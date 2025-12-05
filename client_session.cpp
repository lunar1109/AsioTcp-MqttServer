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

            // 处理消息：首次消息为认证消息（格式：group:device_type）
            if (!is_authenticated()) {
                handle_authentication(message); 
            } else {
                // 转发消息到同分组不同设备类型的客户端
                TcpServer::get_instance().forward_message(
                    shared_from_this(), message);
            }

            // 继续读取下一条消息
            do_read();
        } else {
            // 连接关闭，从服务器中移除
            std::cout << "[Thread " << std::this_thread::get_id() << "] Client disconnected: " << socket()->remote_endpoint().address() << std::endl;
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
        mDevice.printGroupSegments();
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
