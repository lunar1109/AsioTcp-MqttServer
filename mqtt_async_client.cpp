#include "mqtt_async_client.h"
#include "common.h"
#include "tcp_server.h"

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
                std::cout << "async_disconnect callback: " << ec.message() << std::endl;
            });
    }else
    {
        std::cout << "MQTT客户端已断开" << std::endl;
    }
}

void MqttAsyncClient::bind_callbacks() {
    // 1. 连接确认回调（异步客户端支持）
    client_->set_connack_handler(
        [this](bool sp, mqtt::connect_return_code connack_rc) {
            std::cout << "Connack handler called" << std::endl;
            std::cout << "Session Present: " << std::boolalpha << sp << std::endl;
            std::cout << "Connack Return Code: " << static_cast<int>(connack_rc) << std::endl;
            
            if (connack_rc == mqtt::connect_return_code::accepted) {
                is_connected_ = true;
                // 异步订阅
                //client_->subscribe("mqtt_cpp_topic1", mqtt::qos::at_most_once)->async_wait();
                client_->async_subscribe(SUB_TOPIC, MQTT_NS::qos::at_least_once,[](MQTT_NS::error_code ec){
                    std::cout << "[Thread " << std::this_thread::get_id() << "] ";
                    std::cout << "async_subscribe callback: " << ec.message() << std::endl;
                });
                
                //client_->subscribe("mqtt_cpp_topic2", mqtt::qos::at_most_once)->async_wait();
                // client_->async_subscribe(
                //     pid_sub2,
                //     std::vector<std::tuple<std::string, MQTT_NS::subscribe_options>>
                //     {
                //         { "mqtt_client_cpp/topic2_1", MQTT_NS::qos::at_least_once },
                //         { "mqtt_client_cpp/topic2_2", MQTT_NS::qos::exactly_once }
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
            std::cout << "suback received. packet_id: " << pkt_id << std::endl;
            for (auto& e : results) {
                std::cout << "subscribe result: " << static_cast<int>(e) << std::endl;
            }
            // 异步发布消息
            //client_->publish("mqtt_cpp_topic1", "test1", mqtt::qos::at_most_once)->async_wait();
            client_->async_publish(
                "zx/2105/1",
                "hello world",
                MQTT_NS::qos::at_least_once | MQTT_NS::retain::no,
                // [optional] checking async_publish completion code
                []
                (MQTT_NS::error_code ec){
                    std::cout << "[Thread " << std::this_thread::get_id() << "] ";
                }
            );
            return true;
        }
    );

    // 3. 接收消息回调
    client_->set_publish_handler(
        [this](mqtt::optional<std::uint16_t> pkt_id,
               mqtt::publish_options pubopts,
               mqtt::buffer topic,
               mqtt::buffer content) {
            std::cout << "[Thread " << std::this_thread::get_id() << "] ";
            std::cout << "publish received."
                      << " dup: " << pubopts.get_dup()
                      << " qos: " << static_cast<int>(pubopts.get_qos())
                      << " retain: " << pubopts.get_retain() << std::endl;
            if (pkt_id) std::cout << "packet_id: " << *pkt_id << std::endl;
            std::cout << "topic: " << std::string(topic.data(), topic.size()) << std::endl;
            std::cout << "content: " << std::string(content.data(), content.size()) << std::endl;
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
            if (ec) std::cerr << "MQTT错误: " << ec.message() << std::endl;
        }
    );
    client_->set_close_handler([]() { std::cout << "MQTT客户端关闭" << std::endl; });
    client_->set_puback_handler([](std::uint16_t) { 
        std::cout << "[Thread " << std::this_thread::get_id() << "] ";
        std::cout << "发送成功" << std::endl; return true; 
    });
}

void MqttAsyncClient::start() {
    try {
        std::cout << "连接MQTT服务器: " << broker_ << ":" << port_ << std::endl;
        // 异步连接（非阻塞）
        // client_->connect()->async_wait([this](boost::system::error_code ec) {
        //     if (ec) std::cerr << "连接失败: " << ec.message() << std::endl;
        // });
        client_->async_connect(
            // [optional] checking async_connect completion code
            []
            (MQTT_NS::error_code ec){
                if(!ec) {
                    std::cout << "MQTT连接成功" << std::endl;
                }else
                {
                    std::cout << "连接失败 failed: " << ec.message() << std::endl;
                }
                
            }
        );
        // 运行IO上下文（阻塞直到stop）
        //ioc_.run();
    } catch (const std::exception& e) {
        std::cerr << "客户端启动失败: " << e.what() << std::endl;
    }
}

void MqttAsyncClient::send_message(const std::string &topic, const std::string &message)
{
    client_->async_publish(topic, message, MQTT_NS::qos::at_least_once);
}

void MqttAsyncClient::stop()
{
    if (client_->connected()) {
        // 发送断开连接请求
        client_->async_disconnect(
            [](MQTT_NS::error_code ec) {
                if (ec) {
                    std::cout << "MQTT disconnect error: " << ec.message() << std::endl;
                } else {
                    std::cout << "MQTT disconnected successfully" << std::endl;
                }
            }
        );
        is_connected_ = false;
    }
}
