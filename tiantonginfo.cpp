#include "tiantonginfo.h"
#include <iostream>
#include <sstream>
#include "logger.h"

using namespace boost::asio;
using namespace boost::asio::ip;
// TianTongDevice::TianTongDevice(boost::asio::io_context& io) 
//         : mGroupID(SEGMENT_BITS * TOTAL_SEGMENTS)
//         , mDeviceType(WATER_SURFACE)
//         , mIsAuthenticated(false)

//     {
//         mDeviceSocket.reset(new boost::asio::ip::tcp::socket(io));
//     }
TianTongDevice::TianTongDevice(boost::asio::io_context& io, DeviceType deviceType)
        : mGroupID(SEGMENT_BITS * TOTAL_SEGMENTS)
        , mDeviceType(deviceType)
        , mIsAuthenticated(false)
    {
        mDeviceSocket.reset(new boost::asio::ip::tcp::socket(io));
    }

TianTongDevice::TianTongDevice(boost::asio::io_context& io, const std::string& cmd)
    : mGroupID(SEGMENT_BITS * TOTAL_SEGMENTS)
    , mDeviceType(UNKNOWN)
    , mIsAuthenticated(true)
{
    mDeviceSocket.reset(new boost::asio::ip::tcp::socket(io));
    parseCmdAndUpdateGroups(cmd); // 解析指令并初始化分组
}

// ------------------- 核心功能：解析指令并更新分组 -------------------
// 输入：完整指令（如"INFO#0#1#2#3#4294967295#1#2#3#6#END"）
// 功能：1. 更新设备类型；2. 按字段更新对应32位分组段
// ------------------- 核心功能：解析指令并更新分组（支持动态字段数量） -------------------
// 输入：完整指令（如"INFO#0#1#2#3#4294967295#END"，仅前4个分组段）
// 功能：1. 更新设备类型；2. 按字段更新对应32位分组段（仅更新指令中存在的段，其余保留原值）
bool TianTongDevice::parseCmdAndUpdateGroups(const std::string& cmd) {
    std::vector<std::string> tokens;
    std::stringstream ss(cmd);
    std::string token;

    // 1. 按"#"分割指令（过滤空字符串、INFO、END）
    while (std::getline(ss, token, '#')) {
        if (!token.empty() && token != "INFO" && token != "END") {
            tokens.push_back(token);
        }
    }

    // 指令格式校验：至少包含1个设备类型（可无分组段，即仅更新设备类型）
    if (tokens.empty()) {
        //std::cerr << "指令格式错误！至少需包含设备类型" << std::endl;
        LOG_WARN << "指令格式错误！至少需包含设备类型" << std::endl;
        return false;
    }

    // 2. 更新设备类型（第一个有效字段，必选）
    try {
        int type_val = std::stoi(tokens[0]);
        mDeviceType = (type_val == 0) ? WATER_SURFACE : 
                      (type_val == 1) ? UNDERWATER : UNKNOWN;
    } catch (...) {
        //std::cerr << "设备类型解析错误！" << std::endl;
        LOG_WARN << "设备类型解析错误！" << std::endl;
        return false;
    }

    // 3. 按字段更新对应32位分组段（tokens[1]~tokens[N]对应段0~段N-1，N≤8）
    // 关键：仅更新指令中存在的分组段，未提及的段reset
    size_t valid_seg_count = tokens.size() - 1; // 分组段数量 = 总字段数 - 1（设备类型）
    if(valid_seg_count < TOTAL_SEGMENTS)
    {
        resetGroup(valid_seg_count);
    }
    for (size_t seg_idx = 0; seg_idx < valid_seg_count; ++seg_idx) {
        // 只处理0~7的段索引（超出8个的分组段字段忽略，避免越界）
        if (seg_idx >= TOTAL_SEGMENTS) {
            //std::cerr << "警告：分组段索引" << seg_idx << "超出范围（0~7），忽略该字段" << std::endl;
            LOG_WARN << "分组段索引" << seg_idx << "超出范围（0~7），忽略该字段" << std::endl;
            continue;
        }
        const std::string& seg_val_str = tokens[seg_idx + 1];
        // 调用updateGroupSegment更新单个段（失败时仅打印错误，不影响其他段）
        if (!updateGroupSegment(seg_idx, seg_val_str)) {
            //std::cerr << "警告：分组段" << seg_idx << "更新失败，保持原有值" << std::endl;
            LOG_WARN << "分组段索引" << seg_idx << "更新失败，保持原有值" << std::endl;
        }
    }
    mIsAuthenticated = true;
    return true;
}

// ------------------- 单独更新某个32位分组段（支持动态修改） -------------------
// 输入：seg_idx（段索引0~7）、seg_val_str（该段的十进制值字符串）
bool TianTongDevice::updateGroupSegment(size_t seg_idx, const std::string& seg_val_str) {
    if (seg_idx >= TOTAL_SEGMENTS) {
        //std::cerr << "段索引错误！仅支持0~7" << std::endl;
        LOG_WARN << "段索引错误！仅支持0~7" << std::endl;
        return false;
    }

    // 解析该段的十进制值为32位位集
    GroupBits seg_bits(SEGMENT_BITS, 0);
    try {
        uint64_t seg_val = std::stoull(seg_val_str);
        seg_bits = GroupBits(SEGMENT_BITS, seg_val & 0xFFFFFFFF); // 使用构造函数正确初始化 // 确保只取32位（0~2^32-1）
    } catch (const std::out_of_range&) {
        // 若输入值超出32位（理论上指令应传入32位内值，此处兼容处理）
        seg_bits = string_to_dynamic_bitset(seg_val_str, SEGMENT_BITS);
    } catch (...) {
        //std::cerr << "分组段值解析错误！seg_idx=" << seg_idx << ", val=" << seg_val_str << std::endl;
        LOG_WARN << "分组段值解析错误！seg_idx=" << seg_idx << ", val=" << seg_val_str << std::endl;
        return false;
    }

    // 计算该段在256位中的起始位索引（段0：0~31，段1：32~63，...，段7：224~255）
    size_t start_bit = seg_idx * SEGMENT_BITS;

    // 清空该段原有数据，写入新数据（关键：精准覆盖对应32位，不影响其他段）
    for (size_t i = 0; i < SEGMENT_BITS; ++i) {
        size_t total_bit_idx = start_bit + i;
        mGroupID.set(total_bit_idx, seg_bits.test(i));
    }

    return true;
}

void TianTongDevice::resetGroup(size_t seg_count)
{
    for(size_t i = seg_count * SEGMENT_BITS; i < SEGMENT_BITS * TOTAL_SEGMENTS; ++i)

        mGroupID.reset(i);
    
    return ;
}

// ------------------- 原有便捷接口（保持不变） -------------------
bool TianTongDevice::isInGroup(uint8_t group_id) const {
    if (group_id >= mGroupID.size()) return false;
    return mGroupID.test(group_id);
}

bool TianTongDevice::isAuthenticated() const{
    return mIsAuthenticated;
}
void TianTongDevice::joinGroup(uint8_t group_id) {
    if (group_id < mGroupID.size()) mGroupID.set(group_id, true);
}

void TianTongDevice::leaveGroup(uint8_t group_id) {
    if (group_id < mGroupID.size()) mGroupID.set(group_id, false);
}

    // 打印所有分组段的当前值（调试用）
void TianTongDevice::printGroupSegments() const {
    //std::cout << "当前分组段值（段0~段7，对应分组0~31、32~63、...、224~255）：" << std::endl;
    LOG_INFO << "当前分组段值（段0~段7，对应分组0~31、32~63、...、224~255）：" << std::endl;
    for (size_t seg_idx = 0; seg_idx < TOTAL_SEGMENTS; ++seg_idx) {
        uint32_t seg_val = 0;
        size_t start_bit = seg_idx * SEGMENT_BITS;
        // 从256位中提取该段的32位值（转为十进制）
        for (size_t i = 0; i < SEGMENT_BITS; ++i) {
            if (mGroupID.test(start_bit + i)) {
                seg_val |= (1U << i);
            }
        }
        //std::cout << "段" << seg_idx << "：" << seg_val << "（分组" << start_bit << "~" << (start_bit+31) << "）" << std::endl;
        LOG_INFO << "段" << seg_idx << "：" << seg_val << "（分组" << start_bit << "~" << (start_bit+31) << "）" << std::endl;
    }
}

GroupBits TianTongDevice::string_to_dynamic_bitset(const std::string& dec_str, size_t bits_count) {
    GroupBits result(bits_count, 0);
    if (dec_str.empty() || dec_str == "0") return result;

    std::string num_str = dec_str;
    size_t bit_idx = 0;

    while (!num_str.empty() && bit_idx < bits_count) {
        int remainder = 0;
        std::string new_num_str;
        for (char c : num_str) {
            int digit = c - '0';
            int total = remainder * 10 + digit;
            int quotient = total / 2;
            remainder = total % 2;
            if (!new_num_str.empty() || quotient != 0) {
                new_num_str.push_back(quotient + '0');
            }
        }
        if (remainder == 1) result.set(bit_idx, true);
        num_str = new_num_str;
        bit_idx++;
    }
    return result;
}

void TianTongDevice::printAllJoinedGroups() const
{
    std::string device_type;
    switch (mDeviceType) {
        case WATER_SURFACE:
            device_type = "水面";
            break;
        case UNDERWATER:
            device_type = "水下";
            break;
        default:
            device_type = "未知";
            break;
    }
    // std::cout << "设备类型：" << device_type << std::endl;
    // std::cout << "所有已加入的分组: ";
    LOG_INFO << "设备类型：" << device_type << std::endl;
    //LOG_INFO << "所有已加入的分组: ";
    bool has_groups = false;
    std::ostringstream oss;

    for (size_t i = 0; i < mGroupID.size(); ++i) {
        if (mGroupID.test(i)) {
            if (has_groups) {
                oss << ", ";  // 添加分隔符
            }
            oss << (i + 1);   // 输出分组号（从1开始）
            has_groups = true;
        }
    }
    // 构建完整日志消息并输出
    std::string groups_str = has_groups ? oss.str() : "无";
    LOG_INFO << "设备类型：" << device_type << "，所有已加入的分组: " << groups_str;
    // for (size_t i = 0; i < mGroupID.size(); ++i) {
    //     if (mGroupID.test(i)) {
    //         if (has_groups) {
    //             std::cout << ", ";
    //         }
    //         std::cout << i + 1;
    //         has_groups = true;
    //     }
    // }
    
    //std::cout << std::endl;
}
