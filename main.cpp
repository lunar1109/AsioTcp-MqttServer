#include <cstdint>
#include <iostream>
#include "tcp_server.h"
#include "logger.h"

using namespace std;

// 信号处理函数（支持优雅关闭）
void signal_handler(const boost::system::error_code& ec, int signum, io_context& io_ctx) {
  if (!ec) {
      //std::cout << "\nReceived signal " << signum << ", stopping server..." << std::endl;
      LOG_NOTICE << "Received signal " << signum << ", stopping server...";
      TcpServer::get_instance().stop();
  }
}
int main() {
  // TcpServer server;
  // int corecount = std::thread::hardware_concurrency();
  // 信号处理函数（支持优雅关闭）
  // server.tcp_server();
  // 设置信号处理（SIGINT: Ctrl+C, SIGTERM: 终止信号）
  auto io_ctx = TcpServer::get_instance().get_iocontext();
  //初始化日志系统
  Logger::init(*io_ctx);

  //std::cout << SERVER_VERSION << std::endl;
  LOG_INFO << SERVER_VERSION;
  
  signal_set signals(*io_ctx, SIGINT, SIGTERM);
  signals.async_wait(boost::bind(signal_handler, boost::placeholders::_1, boost::placeholders::_2, std::ref(*io_ctx)));

  // 启动服务器
  TcpServer::get_instance().run();
  
  boost::log::core::get()->flush();
  //std::this_thread::sleep_for(std::chrono::milliseconds(100));
  return 0;
}