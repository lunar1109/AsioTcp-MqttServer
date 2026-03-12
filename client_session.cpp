#include "client_session.h"
#include "sstream"
#include <boost/algorithm/string/split.hpp>
#include <boost/algorithm/string/classification.hpp>
#include "logger.h"


void ClientSession::start() {
    boost::system::error_code ec;
    auto endpoint = mDevice.mDeviceSocket->remote_endpoint(ec);
    if (!ec) {
        LOG_INFO << "New client connected: " << endpoint;

        // 1. 获取底层原生socket句柄（后续所有配置基于原生句柄，去冗余）
        int fd = mDevice.mDeviceSocket->native_handle();
        if (fd < 0) {
            LOG_ERROR << "获取原生socket句柄失败，fd=" << fd;
            do_read();
            return;
        }

        // 2. 开启SO_KEEPALIVE选项（核心，仅调用一次，避免冗余）
        int keep_alive = 1;
        int ret = setsockopt(fd, SOL_SOCKET, SO_KEEPALIVE, &keep_alive, sizeof(keep_alive));
        if (ret != 0) {
            LOG_ERROR << "开启SO_KEEPALIVE失败，错误码: " << errno << "，描述: " << strerror(errno);
        } else {
            LOG_INFO << "SO_KEEPALIVE选项开启成功";
        }

        // 3. 配置TCP层Keepalive探测参数（60秒空闲/5秒间隔/3次探测，带错误检查）
        int keep_idle = 60;        // 空闲60秒发首次探测包
        int keep_interval = 5;     // 探测包间隔5秒
        int keep_count = 3;        // 3次无响应则断开

        // 设置「首次探测空闲时间」
        ret = setsockopt(fd, IPPROTO_TCP, TCP_KEEPIDLE, &keep_idle, sizeof(keep_idle));
        if (ret != 0) {
            LOG_ERROR << "设置TCP_KEEPIDLE(60s)失败，错误码: " << errno << "，描述: " << strerror(errno);
        }
        // 设置「探测包间隔时间」
        ret = setsockopt(fd, IPPROTO_TCP, TCP_KEEPINTVL, &keep_interval, sizeof(keep_interval));
        if (ret != 0) {
            LOG_ERROR << "设置TCP_KEEPINTVL(5s)失败，错误码: " << errno << "，描述: " << strerror(errno);
        }
        // 设置「最大探测次数」
        ret = setsockopt(fd, IPPROTO_TCP, TCP_KEEPCNT, &keep_count, sizeof(keep_count));
        if (ret != 0) {
            LOG_ERROR << "设置TCP_KEEPCNT(3次)失败，错误码: " << errno << "，描述: " << strerror(errno);
        }
        if (ret == 0) {
            LOG_INFO << "TCP Keepalive参数配置成功：idle=60s, interval=5s, count=3次";
        }

    } else {
        LOG_ERROR << "New client connected (无法获取端点信息: " << ec.message() << ")";
    }

    do_read();
}

// 设置客户端分组和设备类型（认证后调用）
bool ClientSession::set_info(const std::string& cmd) {
    boost::unique_lock<boost::shared_mutex>write_lock(mutex_, LOCK_TIMEOUT);
	if(!write_lock.owns_lock())
	{
		LOG_ERROR << "设置客户端分组和设备类型，获取锁超时";
		return false;
	}
    return mDevice.parseCmdAndUpdateGroups(cmd);
}

// 获取客户端信息
GroupBits ClientSession::get_group() const {
    boost::shared_lock<boost::shared_mutex>read_lock(mutex_, LOCK_TIMEOUT);
	if (!read_lock.owns_lock())
	{
		LOG_ERROR << "获取客户端分组和设备类型，获取锁超时";
		return GroupBits();
	}
    return mDevice.mGroupID;
}

std::string ClientSession::get_group_str() const
{
    boost::shared_lock<boost::shared_mutex>read_lock(mutex_, LOCK_TIMEOUT);
	if (!read_lock.owns_lock())
	{
		LOG_ERROR << "获取客户端分组和设备类型 STR，获取锁超时";
		return "";
	}
    std::ostringstream oss;
    //oss << "Groups:";
    bool first = true;
    for (size_t i = 0; i < mDevice.mGroupID.size(); ++i) {
        if (mDevice.mGroupID.test(i)) {
            if (!first) {
                oss << ", ";
            }
            oss << i + 1;
            first = false;
        }
    }
    return oss.str();
}

TianTongDevice::DeviceType ClientSession::get_device_type() const {
    boost::shared_lock<boost::shared_mutex>read_lock(mutex_, LOCK_TIMEOUT);
	if (!read_lock.owns_lock())
	{
		LOG_ERROR << "获取设备类型，获取锁超时";
		return TianTongDevice::DeviceType::UNKNOWN;
	}
    return mDevice.mDeviceType;
}

std::string ClientSession::get_device_type_str() const
{
    boost::shared_lock<boost::shared_mutex>read_lock(mutex_, LOCK_TIMEOUT);
	if (!read_lock.owns_lock())
	{
		LOG_ERROR << "获取设备类型 STR，获取锁超时";
		return "";
	}
    std::ostringstream oss;
    //oss << "Device Type: ";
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
    boost::shared_lock<boost::shared_mutex>read_lock(mutex_, LOCK_TIMEOUT);
	if (!read_lock.owns_lock())
	{
		LOG_ERROR << "获取认证状态，获取锁超时";
		return false;
	}
    return mDevice.isAuthenticated();
}

// 异步发送消息
void ClientSession::async_send(const std::string& message) {
    mIoContext.post([self = shared_from_this(), message]() {
		bool write_in_progress = false;
		{
			boost::unique_lock<boost::timed_mutex>lock(self->write_mutex_, LOCK_TIMEOUT);
			if(!lock.owns_lock())
			{
				LOG_ERROR << "发送消息，获取锁超时";
				return;
			}
			
        	write_in_progress = !self->write_queue_.empty();
        	self->write_queue_.push_back(message);
		}
        
        if (!write_in_progress) {
            self->do_write();
        }
    });
}

void ClientSession::close_async_operation()
{
    boost::system::error_code ignored_ec;
    if(socket())
    {
        socket()->close(ignored_ec);
    }
    
}

// 异步读取数据
void ClientSession::do_read() {
    auto self = shared_from_this();
    auto buffer_ = boost::make_shared<shared_buffer>(BUFFER_SIZE, true);
    socket()->async_read_some(buffer_->asio_buff(), [this, self, buffer_](const boost::system::error_code& ec, size_t bytes_transferred) {
        if (!ec && bytes_transferred > 0) {
            std::string message(buffer_->data(), bytes_transferred);
            //std::cout << "[Thread " << std::this_thread::get_id() ;
            boost::system::error_code ec;
            auto endpoint = socket()->remote_endpoint(ec);
            if (!ec) {
                //std::cout << "Received from " << endpoint << ": " << message << std::endl;
                LOG_NOTICE << "Received from " << endpoint << ": " << message;
            } else {
                //std::cout << "Received from unknown endpoint: " << message << "Error:" << ec.message() << std::endl;
                LOG_ERROR << "Received from unknown endpoint: " << message << "Error:" << ec.message();
            }
            start_process_received_data_timeout_timer();
            // 代码块 限定锁的生命周期
            {
                boost::unique_lock<boost::timed_mutex> write_lock(process_mutex_, LOCK_TIMEOUT);
				if (!write_lock.owns_lock())
				{
					LOG_ERROR << "append接收到的数据，获取锁超时";
					return;
				}
                received_buffer_.append(message);
            }
            
            process_received_data();

            // 继续读取下一条消息
            do_read();
        } else {
            // 连接关闭，从服务器中移除
            //std::cout << "[Thread " << std::this_thread::get_id() << "] Client disconnected: " << std::endl;
            //std::cerr << "Disconnect reason: " << ec.message() << " (error code: " << ec.value() << ")" << std::endl;
            LOG_NOTICE << " Client disconnected: " << std::endl;
            LOG_NOTICE << "Disconnect reason: " << ec.message() << " (error code: " << ec.value() << ")";
            TcpServer::get_instance().remove_client(shared_from_this());
        }
    });

}

// 处理认证消息
void ClientSession::handle_authentication(const std::string& auth_msg) {
    //在加入分组前判断是否已经认证，如果已经认证就先移除再加入
    if(is_authenticated())
    {
        TcpServer::get_instance().remove_client(shared_from_this());
    }
    if(set_info(auth_msg))
    {
        TcpServer::get_instance().add_authenticated_client(shared_from_this());
        // 添加错误检查
        boost::system::error_code ec;
        auto endpoint = mDevice.mDeviceSocket->remote_endpoint(ec);
        if (!ec) {
            //std::cout << "Client authenticated: " << endpoint << std::endl;
            LOG_NOTICE << "Client authenticated: " << endpoint << std::endl;
        } else {
            //std::cout << "Client authenticated (无法获取端点信息: " << ec.message() << ")" << std::endl;
            LOG_ERROR << "Client authenticated (无法获取端点信息: " << ec.message() << ")";
        }
        //代码块 限定锁的生命周期
        {
            boost::shared_lock<boost::shared_mutex>read_lock(mutex_, LOCK_TIMEOUT);
			if (!read_lock.owns_lock())
			{
				LOG_ERROR << "处理认证消息，获取锁超时";
				return;
			}
            mDevice.printAllJoinedGroups();
        }
        
    } else
    {
        LOG_ERROR << "Authentication failed: invalid format (expected: group:device_type)";
        //std::cout << "Authentication failed: invalid format (expected: group:device_type)" << std::endl;
    }
}

void ClientSession::do_write()
{
    auto self = shared_from_this();
    auto buffer_ = boost::make_shared<shared_buffer>(BUFFER_SIZE, true);
    // 步骤1：加锁取出要发送的数据（仅在取数据时加锁，立即释放）
    std::string data_to_send;
    try{
        {
            boost::unique_lock<boost::timed_mutex> write_lock(write_mutex_, LOCK_TIMEOUT);
            if (!write_lock.owns_lock())
            {
                LOG_ERROR << "取出要发送的数据，获取锁超时";
                return;
            }
            if (write_queue_.empty()) { // 空队列，重置标记后返回
                return;
            }
            data_to_send = write_queue_.front(); // 拷贝数据到局部变量
            // 注意：此时不pop_front！要等发送成功后再pop，避免发送失败时数据丢失
        }
        async_write(
            *(mDevice.mDeviceSocket),
            buffer(data_to_send),
            [this, self](const boost::system::error_code& ec, size_t /*bytes_transferred*/) {
                bool need_continue = false;
                if (mDevice.mDeviceSocket->is_open()) {
                    if (!ec) {
                        {
                            boost::unique_lock<boost::timed_mutex>lock(write_mutex_, LOCK_TIMEOUT);
                            if (!lock.owns_lock()) {
                                LOG_ERROR << "异步发送数据，获取锁超时";
                                return;
                            }
                            write_queue_.pop_front();
                            need_continue = !write_queue_.empty();
                        }
                        
                        if (need_continue) {
                            do_write();
                        }
                    } else {
                        TcpServer::get_instance().remove_client(self);
                    }
                }
            }
        );
    }catch (const std::exception& e)
    {
        LOG_ERROR << "Exception in do_write method" << e.what();
    }
}

void ClientSession::process_received_data()
{
    //std::cout << "Processing received data..." << std::endl;
    LOG_INFO << "Processing received data...";
    ProtocolType type = ProtocolType::TIMEOUT;
    
    // -------------------------- 第一步：锁内操作（仅保护共享资源） --------------------------
    // 临时变量存储解析结果/状态（锁内解析，锁外处理，减少锁持有时间）
    std::vector<std::pair<ProtocolType, std::string>> parsed_messages; // 解析出的消息
    std::string endpoint_str;                                         // 客户端端点信息
    int current_error_count = 0;                                      // 拷贝当前错误计数
    bool need_clear_buffer = false;                                   // 是否需要清空缓冲区
    bool need_close_conn = false;                                     // 是否需要关闭连接
    bool need_stop_timer = false;                                     // 是否需要停止超时定时器

    { // unique_lock
        boost::unique_lock<boost::timed_mutex> lock(process_mutex_, LOCK_TIMEOUT); // 独占锁保护共享资源
		if (!lock.owns_lock())
		{
			LOG_ERROR << "处理接收到的数据，获取锁超时";
			return;
		}
        // 1. 解析接收缓冲区（全程在锁内，避免和do_read的append竞态）
        while (!received_buffer_.empty()) {
            size_t message_length = 0;
            std::string message;
            ProtocolType msg_type = ProtocolType::TIMEOUT;
            
            if (received_buffer_.find("INFO#") == 0) {
                size_t end_pos = received_buffer_.find("#END");
                if (end_pos != std::string::npos) {
                    message_length = end_pos + 4;
                    message = received_buffer_.substr(0, message_length);
                    msg_type = ProtocolType::INFO;
                } else {
                    error_count_++; // 修改共享计数，必须锁内
                    break;
                }
            } else if (received_buffer_.find("CEK") == 0) {
                message_length = 3;
                if (received_buffer_.length() >= message_length) {
                    message = received_buffer_.substr(0, message_length);
                    msg_type = ProtocolType::CEK;
                } else {
                    error_count_++;
                    break;
                }
            } else if (received_buffer_.length() >= 2 && 
                      static_cast<unsigned char>(received_buffer_[0]) == 0xA5 && 
                      static_cast<unsigned char>(received_buffer_[1]) == 0x5A) {
                if (received_buffer_.length() >= 3) {
                    unsigned char len_high = static_cast<unsigned char>(received_buffer_[2]);
                    uint8_t length = len_high;
                    message_length = len_high;
                    if (received_buffer_.length() >= message_length) {
                        message = received_buffer_.substr(0, message_length);
                        msg_type = ProtocolType::DATA;
                    } else {
                        error_count_++;
                        break;
                    }
                } else {
                    error_count_++;
                    break;
                }
            }else if(received_buffer_.find("SHOW") == 0)
            {
                message_length = 4;
                if (received_buffer_.length() >= message_length) {
                    message = received_buffer_.substr(0, message_length);
                    msg_type = ProtocolType::SHOW;
                } else {
                    error_count_++;
                    break;
                }
            }else if(is_authenticated())
            {
                msg_type = ProtocolType::SM4;
                message = received_buffer_.substr(0);
                message_length = message.length();
                std::string hex_str = to_hex_string(message);
                LOG_INFO << "SM4 message:" << hex_str;
            } 
            else {
                received_buffer_.erase(0, 1); // 修改缓冲区，必须锁内
                msg_type = ProtocolType::UNKNOWN;   
                continue;
            }
            
            if (!message.empty()) {
                parsed_messages.emplace_back(msg_type, message); // 暂存解析结果
                received_buffer_.erase(0, message_length);       // 移除已处理消息，必须锁内
                type = msg_type;
                need_stop_timer = (type != ProtocolType::TIMEOUT);
            }
        }

        // 2. 检查缓冲区大小（锁内修改/判断共享资源）
        if (received_buffer_.size() > MAX_BUFFER_SIZE) {
            need_clear_buffer = true;
            received_buffer_.clear(); // 清空缓冲区，必须锁内
        }

        // 3. 检查错误计数（锁内读取/判断共享资源）
        current_error_count = error_count_; // 拷贝到临时变量
        if (current_error_count > MAX_ERROR_COUNT) {
            need_close_conn = true;
            error_count_ = 0;
            received_buffer_.clear(); // 清空缓冲区，必须锁内
        }

        // 4. 锁内获取端点信息（避免socket关闭后访问崩溃）
        boost::system::error_code ec;
        auto endpoint = socket()->remote_endpoint(ec);
        if (!ec) {
            endpoint_str = endpoint.address().to_string() + ":" + std::to_string(endpoint.port());
        } else {
            endpoint_str = "unknown endpoint";
        }
    } // 锁自动释放，后续操作均在锁外

    // -------------------------- 第二步：锁外操作（耗时/无共享资源访问） --------------------------
    // 1. 处理解析出的消息（日志、业务逻辑、转发）
    for (const auto& [msg_type, message] : parsed_messages) {
        // 日志输出（锁外，避免IO耗时阻塞锁）
        //std::cout << "[Thread " << std::this_thread::get_id()
        //          << "] Received complete message from " << endpoint_str << ": " << message << std::endl;
        LOG_INFO << "Received complete message from " << endpoint_str << ": " << message;
        // 业务逻辑处理（锁外，转发操作可能耗时/加锁）
        if (msg_type == ProtocolType::INFO) {
            handle_authentication(message); 
        } else if (msg_type == ProtocolType::DATA) {
            std::string binary_data;
            std::string hex_str = to_hex_string(message);
            binary_data +=  "(Binary Hex: " + hex_str + ")";
            LOG_INFO << "Received binary data from " << endpoint_str << ": " << binary_data;
            if(is_authenticated())
            {
                TcpServer::get_instance().forward_message_to_mqtt(shared_from_this(), message);
            }
        } else if (msg_type == ProtocolType::CEK) {
            TcpServer::get_instance().forward_message_cek(shared_from_this());
        } else if (msg_type == ProtocolType::SHOW)
        {
            TcpServer::get_instance().forwart_groups_message(shared_from_this());
        } else if (msg_type == ProtocolType::SM4)
        {
            TcpServer::get_instance().forward_message_to_mqtt(shared_from_this(), message);
        }
    }

    // 2. 超时定时器处理（锁外）
    if (need_stop_timer) {
        stop_process_received_data_timeout_timer();
    }

    // 3. 缓冲区超限日志（锁外）
    if (need_clear_buffer) {
        LOG_WARN << "Received buffer size exceeds maximum limit. Clearing buffer...";
        //std::cout << "Received buffer size exceeds maximum limit. Clearing buffer..." << std::endl;
    }

    // 4. 错误计数超限日志+关闭连接（锁外）
    if (need_close_conn) {
        LOG_WARN << "Error count exceeds maximum limit. Closing connection...";
        //std::cout << "Error count exceeds maximum limit. Closing connection..." << std::endl;
        // 关闭连接逻辑（锁外执行，比如调用close()）
        // close();
    }
}
// void ClientSession::process_received_data()
// {
//     std::cout << "Processing received data..." << std::endl;
//     ProtocolType type = ProtocolType::TIMEOUT;
//     while (!received_buffer_.empty()) {
//         // 检查消息类型并提取完整消息
//         size_t message_length = 0;
//         std::string message;
//         if (received_buffer_.find("INFO#") == 0) {
//             // 处理 INFO#...#END 格式的消息
//             size_t end_pos = received_buffer_.find("#END");
//             if (end_pos != std::string::npos) {
//                 message_length = end_pos + 4; // 包括"#END"
//                 message = received_buffer_.substr(0, message_length);
//                 type = ProtocolType::INFO;
//             } else {
//                 // 不完整的消息，等待更多数据
//                 error_count_++;
//                 break;
//             }
//         } else if (received_buffer_.find("CEK") == 0) {
//             // 处理 CEK 消息（假设是固定长度或者有其他标识）
//             message_length = 3; // "CEK"的长度
//             if (received_buffer_.length() >= message_length) {
//                 message = received_buffer_.substr(0, message_length);
//                 type = ProtocolType::CEK;
//             } else {
//                 error_count_++;
//                 break; // 数据不完整
//             }
//         } else if (received_buffer_.length() >= 2 && 
//                   static_cast<unsigned char>(received_buffer_[0]) == 0xA5 && 
//                   static_cast<unsigned char>(received_buffer_[1]) == 0x5A) {
//             // 处理 A5 5A 二进制协议
//             if (received_buffer_.length() >= 3) {
//                 // 获取长度字段第3字节是长度）
//                 unsigned char len_high = static_cast<unsigned char>(received_buffer_[2]);
//                 // unsigned char len_low = static_cast<unsigned char>(received_buffer_[3]);
//                 uint8_t length = len_high;
//                 message_length = len_high; // 整包长度
//                 if (received_buffer_.length() >= message_length) {
//                     message = received_buffer_.substr(0, message_length);
//                     type = ProtocolType::DATA;
//                 } else {
//                     error_count_++;
//                     break; // 数据不完整
//                 }
//             } else {
//                 error_count_++;
//                 break; // 头部数据不完整
//             }
//         } else {
//             // 未知协议格式，跳过部分数据避免死循环
//             received_buffer_.erase(0, 1);
//             type = ProtocolType::UNKNOWN;   
//             continue;
//         }
//         // 处理提取出的完整消息
//         if (!message.empty()) {
//             std::cout << "[Thread " << std::this_thread::get_id();
//             boost::system::error_code ec;
//             auto endpoint = socket()->remote_endpoint(ec);
//             if (!ec) {
//                 std::cout << "Received complete message from " << endpoint << ": " << message << std::endl;
//             } else {
//                 std::cout << "Received complete message from unknown endpoint: " << message << std::endl;
//             }       
//             // 根据消息类型处理
//             // if (!is_authenticated()) {
//             if (type == ProtocolType::INFO) {
//                 handle_authentication(message); 
//             } else if(type == ProtocolType::DATA) {
//                 //TcpServer::get_instance().forward_message(shared_from_this(), message);
//                 TcpServer::get_instance().forward_message_to_mqtt(shared_from_this(), message);
//             }else if(type == ProtocolType::CEK)
//             {
//                 TcpServer::get_instance().forward_message_cek(shared_from_this());
//             }         
//             // 从缓冲区中移除已处理的消息
//             received_buffer_.erase(0, message_length);
//         }
//     }
//     // 接收数据超时处理
//     if(type != ProtocolType::TIMEOUT)
//     stop_process_received_data_timeout_timer();
//     //超出最大缓冲区大小处理
//     if(received_buffer_.size() > MAX_BUFFER_SIZE)
//     {
//         std::cout << "[Thread " << std::this_thread::get_id() << "]";
//         std::cout << "Received buffer size exceeds maximum limit. Clearing buffer..." << std::endl;
//         received_buffer_.clear();
//     }
//     //接收数据不完整处理，如果错误次数超过最大限制，则清空缓冲区
//     if(error_count_ > MAX_ERROR_COUNT)
//     {
//         std::cout << "[Thread " << std::this_thread::get_id() << "]";
//         std::cout << "Error count exceeds maximum limit. Closing connection..." << std::endl;
//         received_buffer_.clear();
//     }
// }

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
        LOG_ERROR << "Stop timeout timer failed: " << ec.message();
        //std::cerr << "Stop timeout timer failed: " << ec.message() << std::endl;
    }
}

void ClientSession::handle_timeout_exception()
{
    LOG_NOTICE << "Timeout exception: " << std::endl;
    //std::cout << "Timeout exception: " << std::endl;
    boost::unique_lock<boost::timed_mutex> write_lock(process_mutex_, LOCK_TIMEOUT);
	if (!write_lock.owns_lock())
	{
		LOG_ERROR << "Timeout exception: Failed to lock mutex" << std::endl;
		return;
	}
	
    received_buffer_.clear();
}


