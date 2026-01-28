#include "logger.h"
#include "common.h"

src::severity_logger<severity_level> global_logger;
void Logger::init()
{
    try{
        // 添加属性
        logging::add_common_attributes();
        boost::filesystem::create_directory(LOG_FILE_PATH);
        // 添加控制台输出
        logging::add_console_log(
            std::cout,
            keywords::format = (
                logging::expressions::stream
                    << "[" << logging::expressions::format_date_time<boost::posix_time::ptime>("TimeStamp", "%Y-%m-%d %H:%M:%S.%f")
                    << "] [" << logging::expressions::attr<severity_level>("Severity")
                    //<< "] [" << logging::expressions::attr<boost::posix_time::ptime>("TimeStamp")
                    << "] [" << logging::expressions::attr<boost::log::attributes::current_thread_id::value_type>("ThreadID")
                    << "] " << logging::expressions::smessage
            )
        );

        // 添加文件输出
        auto file_sink = logging::add_file_log(
            //以文件大小做区分
            //keywords::file_name = "logs/server_%N.log",
            //keywords::max_files = 10,       //限制日志文件数量
            //keywords::rotation_size = 10 * 1024 * 1024, // 10MB
            //keywords::min_free_space = 100 * 1024 * 1024,
            //以日期做区分
            keywords::file_name = LOG_FILE_NAME,
            keywords::rotation_size = 50 * 1024 * 1024, // 50MB
            keywords::time_based_rotation = sinks::file::rotation_at_time_point(0, 0, 0),
            keywords::max_files = 10,       //限制日志文件数量
            keywords::format = (
                logging::expressions::stream
                    << "[" << logging::expressions::format_date_time<boost::posix_time::ptime>("TimeStamp", "%Y-%m-%d %H:%M:%S.%f")
                    << "] [" << logging::expressions::attr<severity_level>("Severity")
                    //<< "] [" << logging::expressions::attr<boost::posix_time::ptime>("TimeStamp")
                    << "] [" << logging::expressions::attr<boost::log::attributes::current_thread_id::value_type>("ThreadID")
                    << "] " << logging::expressions::smessage
            )
        );

        // 设置自动刷新
        file_sink->locked_backend()->auto_flush(true);
        // 设置日志级别
        logging::core::get()->set_filter(
            logging::expressions::attr<severity_level>("Severity") >= severity_level::debug
        );

        
    }catch(const std::exception& e) {
        std::cerr << "日志初始化失败：" << e.what() << std::endl;
    }
    std::cerr << "日志初始化成功" << std::endl;
}

src::severity_logger<severity_level>& Logger::get_logger()
{
    return global_logger;
}