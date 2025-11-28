#include "common.h"
#include <iostream>
struct TianTongDevice
{
    enum DeviceType
    {
        UNKNOWN = -1,
        WATER_SURFACE = 0,
        UNDERWATER = 1
    };

    socket_ptr mDeviceSocket;
    GroupBits mGroupID;          // 256位分组（8个32位段）
    DeviceType mDeviceType;     
    bool mIsAuthenticated;               // 是否已认证
    static const size_t SEGMENT_BITS = 32;  // 每个分组段32位
    static const size_t TOTAL_SEGMENTS = 8; // 共8个段（32*8=256位）

    // 构造函数1：默认初始化
    TianTongDevice(boost::asio::io_context& io) 
        : mGroupID(SEGMENT_BITS * TOTAL_SEGMENTS)
        , mDeviceType(WATER_SURFACE)
    {
        mDeviceSocket.reset(new boost::asio::ip::tcp::socket(io));
    }

    // 构造函数2：自定义设备类型
    TianTongDevice(boost::asio::io_context& io, DeviceType deviceType)
        : mGroupID(SEGMENT_BITS * TOTAL_SEGMENTS)
        , mDeviceType(deviceType)
    {
        mDeviceSocket.reset(new boost::asio::ip::tcp::socket(io));
    }

    // 构造函数3：从完整指令初始化（设备类型+8个分组段值）
    TianTongDevice(boost::asio::io_context& io, const std::string& cmd)
        : mGroupID(SEGMENT_BITS * TOTAL_SEGMENTS)
        , mDeviceType(UNKNOWN)
    {
        mDeviceSocket.reset(new boost::asio::ip::tcp::socket(io));
        parseCmdAndUpdateGroups(cmd); // 解析指令并初始化分组
    }

    // ------------------- 核心功能：解析指令并更新分组 -------------------
    // 输入：完整指令（如"INFO#0#1#2#3#4294967295#1#2#3#6#END"）
    // 功能：1. 更新设备类型；2. 按字段更新对应32位分组段
    bool parseCmdAndUpdateGroups(const std::string& cmd);

    // ------------------- 单独更新某个32位分组段（支持动态修改） -------------------
    // 输入：seg_idx（段索引0~7）、seg_val_str（该段的十进制值字符串）
    bool updateGroupSegment(size_t seg_idx, const std::string& seg_val_str);

    // ------------------- 原有便捷接口（保持不变） -------------------
    bool isInGroup(uint8_t group_id) const;

    void joinGroup(uint8_t group_id);

    void leaveGroup(uint8_t group_id);

    // 打印所有分组段的当前值（调试用）
    void printGroupSegments() const;

private:
    // 十进制字符串转dynamic_bitset（保持不变）
    GroupBits string_to_dynamic_bitset(const std::string& dec_str, size_t bits_count);

};