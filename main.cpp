#include <cstdint>
#include <iostream>
#include "tcp_server.h"

using namespace std;

// 信号处理函数（支持优雅关闭）
void signal_handler(const boost::system::error_code& ec, int signum, io_context& io_ctx) {
  if (!ec) {
      std::cout << "\nReceived signal " << signum << ", stopping server..." << std::endl;
      TcpServer::get_instance().stop();
  }
}
int main() {
  // TcpServer server;
  // int corecount = std::thread::hardware_concurrency();
  // 信号处理函数（支持优雅关闭）
  // server.tcp_server();
  // 设置信号处理（SIGINT: Ctrl+C, SIGTERM: 终止信号）

  std::cout << "Server Version ：TianTongServerAsio.V0.2 " << std::endl;
  auto io_ctx = TcpServer::get_instance().get_iocontext();
  signal_set signals(*io_ctx, SIGINT, SIGTERM);
  signals.async_wait(boost::bind(signal_handler, boost::placeholders::_1, boost::placeholders::_2, std::ref(*io_ctx)));

  // 启动服务器
  TcpServer::get_instance().run();

  return 0;
}