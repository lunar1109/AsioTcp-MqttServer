#include "mqtt_async_client.h"
#include "common.h"
#include "tcp_server.h"
#include "logger.h"

MqttAsyncClient::MqttAsyncClient(boost::asio::io_context& ioc, const std::string& broker, int port)
    : ioc_(ioc), broker_(broker), port_(port) {
    // 创建异步客户端（v5.x 需指定协议版本,默认为3.1.1版本）
    client_ = MQTT_NS::make_async_client(ioc, broker, port);
    client_->set_client_id(CLIENTID);
    client_->set_clean_session(true);
    client_->set_user_name(USERNAME);
    client_->set_password(PASSWORD);
    client_->set_keep_alive_sec(MQTT_KEEPALIVE_TIME);

    // 绑定回调（异步客户端支持所有set_xxx_handler）
    bind_callbacks();

    start();
}

MqttAsyncClient::~MqttAsyncClient() {
    if (client_->connected()) {
        client_->async_disconnect(
            // [optional] checking async_disconnect completion code
            []
            (MQTT_NS::error_code ec){
                //std::cout << "~async_disconnect callback: " << ec.message() << std::endl;
                LOG_NOTICE << "async_disconnect callback:" << std::endl;
            });
    }else
    {
        //std::cout << "~MQTT客户端已断开" << std::endl;
        LOG_NOTICE << "MQTT客户端已断开" << std::endl;
    }
}

void MqttAsyncClient::bind_callbacks() {
    // 1. 连接确认回调（异步客户端支持）
    client_->set_connack_handler(
        [this](bool sp, mqtt::connect_return_code connack_rc) {
            // std::cout << "Connack handler called" << std::endl;
            // std::cout << "Session Present: " << std::boolalpha << sp << std::endl;
            // std::cout << "Connack Return Code: " << static_cast<int>(connack_rc) << std::endl;
            LOG_NOTICE << "Connack handler called" << std::endl;
            LOG_NOTICE << "Session Present: " << std::boolalpha << sp << std::endl;
            LOG_NOTICE << "Connack Return Code: " << static_cast<int>(connack_rc) << std::endl;
            
            if (connack_rc == mqtt::connect_return_code::accepted) {
                is_connected_ = true;
                // 异步订阅
                //client_->subscribe("mqtt_cpp_topic1", mqtt::qos::at_most_once)->async_wait();
                client_->async_subscribe(SUB_TOPIC, MQTT_NS::qos::at_least_once,[](MQTT_NS::error_code ec){
                    //std::cout << "async_subscribe callback: " << ec.message() << std::endl;
                    LOG_NOTICE << "async_subscribe callback:" << std::endl;
                });
                
                //client_->subscribe("mqtt_cpp_topic2", mqtt::qos::at_most_once)->async_wait();
                // client_->async_subscribe(
                //     std::vector<std::tuple<std::string, MQTT_NS::subscribe_options>>
                //     {
                //         { "zx/2105/1/0/255", MQTT_NS::qos::at_least_once },
                //         { "zx/2105/1/0/256", MQTT_NS::qos::at_least_once },
                //         { "zx/2105/1/1/255", MQTT_NS::qos::at_least_once },
                //         { "zx/2105/1/1/256", MQTT_NS::qos::at_least_once },
                //     },
                //     // [optional] checking async_subscribe completion code
                //     []
                //     (MQTT_NS::error_code ec){
                //         std::cout << "async_subscribe callback: " << ec.message() << std::endl;
                //     }

                // );
            }
            return true;
        }
    );

    // 2. 订阅确认回调
    client_->set_suback_handler(
        [this](std::uint16_t pkt_id, std::vector<mqtt::suback_return_code> results) {
            //std::cout << "suback received. packet_id: " << pkt_id << std::endl;
            LOG_INFO << "suback received. packet_id: " << pkt_id << std::endl;
            for (auto& e : results) {
                //std::cout << "subscribe result: " << static_cast<int>(e) << std::endl;
                LOG_NOTICE << "subscribe result: " << static_cast<int>(e) << std::endl;
            }
            // 异步发布消息            
            // client_->async_publish(
            //     "zx/2105/1",
            //     "hello world",
            //     MQTT_NS::qos::at_least_once | MQTT_NS::retain::no,
            //     // [optional] checking async_publish completion code
            //     []
            //     (MQTT_NS::error_code ec){
            //         std::cout << "[Thread " << std::this_thread::get_id() << "] ";
            //     }
            // );
            return true;
        }
    );

    // 3. 接收消息回调
    client_->set_publish_handler(
        [this](mqtt::optional<std::uint16_t> pkt_id,
               mqtt::publish_options pubopts,
               mqtt::buffer topic,
               mqtt::buffer content) {
                
            // std::cout << "publish received."
            //           << " dup: " << pubopts.get_dup()
            //           << " qos: " << static_cast<int>(pubopts.get_qos())
            //           << " retain: " << pubopts.get_retain() << std::endl;
            LOG_INFO << "publish received."
                      << " dup: " << pubopts.get_dup()
                      << " qos: " << static_cast<int>(pubopts.get_qos())
                      << " retain: " << pubopts.get_retain() << std::endl;
            if (pkt_id)
            {
                //std::cout << "packet_id: " << *pkt_id << std::endl;
                LOG_INFO << "packet_id: " << *pkt_id << std::endl;
            } 
            // std::cout << "topic: " << std::string(topic.data(), topic.size()) << std::endl;
            // std::cout << "content: " << std::string(content.data(), content.size()) << std::endl;
            LOG_INFO << "topic: " << std::string(topic.data(), topic.size()) << std::endl;
            LOG_INFO << "content: " << std::string(content.data(), content.size()) << std::endl;
            TcpServer::get_instance().forward_mqtt_message(topic, content);
            // 收到消息后异步断开
            // client_->disconnect()->async_wait([this](boost::system::error_code ec) {
            //     if (!ec) {
            //         is_connected_ = false;
            //         // 停止IO上下文运行
            //         ioc_.stop();
            //     }
            // });
            return true;
        }
    );

    // 其他回调（错误/关闭/发布确认）
    client_->set_error_handler(
        [](boost::system::error_code ec) {
            if (ec) LOG_ERROR << "MQTT错误: " << ec.message() << std::endl;
            //std::cerr << "MQTT错误: " << ec.message() << std::endl;
        }
    );
    client_->set_close_handler([this]() { 
        //std::cout << "MQTT客户端关闭" << std::endl; 
        LOG_NOTICE << "MQTT客户端关闭" << std::endl;
        is_connected_ = false; 
        reconnect();
    });
    client_->set_puback_handler([](std::uint16_t) { 
        //std::cout << "发送成功" << std::endl; 
        LOG_INFO << "发送成功" << std::endl;
        return true; 
    });
}

void MqttAsyncClient::start() {
    try {
        //std::cout << "连接MQTT服务器: " << broker_ << ":" << port_ << std::endl;
        LOG_NOTICE << "连接MQTT服务器: " << broker_ << ":" << port_ << std::endl;
        // 异步连接（非阻塞）
        // client_->connect()->async_wait([this](boost::system::error_code ec) {
        //     if (ec) std::cerr << "连接失败: " << ec.message() << std::endl;
        // });
        client_->async_connect(
            // [optional] checking async_connect completion code
            []
            (MQTT_NS::error_code ec){
                if(!ec) {
                    LOG_NOTICE << "MQTT连接成功" << std::endl;
                    //std::cout << "MQTT连接成功" << std::endl;
                }else
                {
                    LOG_ERROR << "MQTT连接失败: " << ec.message() << std::endl;
                    //std::cout << "连接失败 failed: " << ec.message() << std::endl;
                }
                
            }
        );
        // 运行IO上下文（阻塞直到stop）
        //ioc_.run();
    } catch (const std::exception& e) {
        //std::cerr << "客户端启动失败: " << e.what() << std::endl;
        LOG_ERROR << "MQTT客户端启动失败: " << e.what() << std::endl;
    }
}

void MqttAsyncClient::reconnect()
{
    if(is_stop_connect_ == true)
    return;
    boost::asio::steady_timer tim_reconnect_delay(ioc_);
    //5s重连延迟
    tim_reconnect_delay.expires_after(std::chrono::seconds(5));
    tim_reconnect_delay.async_wait([this](const boost::system::error_code& ec) {
        if (ec) {
            LOG_ERROR << "MQTT重连定时器错误: " << ec.message() << std::endl;
            //std::cout << "MQTT重连定时器错误: " << ec.message() << std::endl;
        } else {
            LOG_NOTICE << "MQTT正在重连..." << std::endl;
            //std::cout << "MQTT正在重连..." << std::endl;
            start();
        }
    });
}

void MqttAsyncClient::send_message(const std::string &topic, const std::string &message)
{
    client_->async_publish(topic, message, MQTT_NS::qos::at_least_once,[](MQTT_NS::error_code ec){
        if (ec) {
            LOG_ERROR << "MQTT publish error: " << ec.message() << std::endl;
            //std::cout << "MQTT publish error: " << ec.message() << std::endl;
        } else {
            LOG_INFO << "MQTT publish success" << std::endl;
            //std::cout << "MQTT publish success" << std::endl;
        }
    });
}

void MqttAsyncClient::stop()
{
    stop_reconnect();
    if (client_->connected()) {
        // 发送断开连接请求
        client_->async_disconnect(
            [](MQTT_NS::error_code ec) {
                if (ec) {
                    LOG_ERROR << "MQTT disconnect error: " << ec.message() << std::endl;
                    //std::cout << "MQTT disconnect error: " << ec.message() << std::endl;
                } else {
                    //std::cout << "MQTT disconnected successfully" << std::endl;
                    LOG_NOTICE << "MQTT disconnected successfully" << std::endl;
                }
            }
        );
        
    }else
    {
        //std::cout << "MQTT未连接" << std::endl;
        LOG_NOTICE << "MQTT未连接" << std::endl;
    }
}

bool MqttAsyncClient::is_connected() const
{
    return is_connected_;
}

void MqttAsyncClient::stop_reconnect()
{
    is_stop_connect_ = true;
}
