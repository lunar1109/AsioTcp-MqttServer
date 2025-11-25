#include <cstdint>
#include <iostream>
#include "tcp_server.h"

using namespace std;
int main() {
  TcpServer server;
  int corecount = std::thread::hardware_concurrency();
  printf("CPU cores: %d\n", corecount);
  server.tcp_server();
  return 0;
}