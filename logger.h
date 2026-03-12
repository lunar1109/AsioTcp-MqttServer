#ifndef LOGGER_H
#define LOGGER_H

#include <boost/log/trivial.hpp>
#include <boost/log/core.hpp>
#include <boost/log/expressions.hpp>
#include <boost/log/sinks/text_file_backend.hpp>
#include <boost/log/utility/setup/file.hpp>
#include <boost/log/utility/setup/common_attributes.hpp>
#include <boost/log/sources/severity_logger.hpp>
#include <boost/log/sources/record_ostream.hpp>
#include <boost/log/utility/setup/console.hpp>
#include <boost/log/support/date_time.hpp>
#include <boost/filesystem.hpp>
#include <boost/asio.hpp>

namespace logging = boost::log;
namespace src = boost::log::sources;
namespace sinks = boost::log::sinks;
namespace keywords = boost::log::keywords;

enum severity_level
{
    trace,        // 0
    debug,        // 1
    info,         // 2 - 对应 LOG_INFO
    notification, // 3
    warning,      // 4
    error,        // 5
    critical      // 6
};

// 重载操作符用于severity级别输出
inline std::ostream& operator<< (std::ostream& strm, severity_level level)
{
    static const char* strings[] =
    {
        "trace",        // 0
        "debug",        // 1
        "info",
        "notification",
        "warning",
        "error",
        "critical"
    };

    if (static_cast<std::size_t>(level) < sizeof(strings) / sizeof(*strings))
        strm << strings[level];
    else
        strm << static_cast<int>(level);

    return strm;
}

class Logger {
public:
    static void init(boost::asio::io_context& io_context);
    static src::severity_logger<severity_level>& get_logger();
};

#define LOG_TRACE BOOST_LOG_SEV(Logger::get_logger(), severity_level::trace)
#define LOG_DEBUG BOOST_LOG_SEV(Logger::get_logger(), severity_level::debug)
#define LOG_INFO BOOST_LOG_SEV(Logger::get_logger(), severity_level::info)
#define LOG_NOTICE BOOST_LOG_SEV(Logger::get_logger(), severity_level::notification)
#define LOG_WARN BOOST_LOG_SEV(Logger::get_logger(), severity_level::warning)
#define LOG_ERROR BOOST_LOG_SEV(Logger::get_logger(), severity_level::error)
#define LOG_CRITICAL BOOST_LOG_SEV(Logger::get_logger(), severity_level::critical)

#endif // LOGGER_H