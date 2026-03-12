#include "logger.h"
#include "common.h"

src::severity_logger<severity_level> global_logger;
void schedule_log_cleaning(boost::asio::io_context& io_context, std::shared_ptr<sinks::text_file_backend> file_backend) {
    auto timer = std::make_shared<boost::asio::steady_timer>(io_context, std::chrono::hours(24)); // 每 24 小时执行一次
    timer->async_wait([timer, file_backend](const boost::system::error_code& ec) {
        if (!ec) {
            file_backend->scan_for_files(); // 扫描并清理日志文件
            std::cout << "日志文件清理已执行" << std::endl;
            schedule_log_cleaning(static_cast<boost::asio::io_context&>(timer->get_executor().context()), file_backend); // 重新设置定时器
        }
    });
}
void Logger::init(boost::asio::io_context& io_context)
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

        // 配置文件收集器，限制日志文件保留时间为 14 天
        auto backend = file_sink->locked_backend();
        backend->set_file_collector(
            sinks::file::make_collector(
                keywords::target = LOG_FILE_PATH, // 日志文件存储路径
                keywords::max_size = 500 * 1024 * 1024, // 500MB
                keywords::max_files = 14, // 14 个文件
                keywords::min_free_space = 100 * 1024 * 1024 // 100MB
            )
        );

        // 自动扫描并清理超过 14 天的日志文件
        file_sink->locked_backend()->scan_for_files();
        schedule_log_cleaning(io_context, std::shared_ptr<sinks::text_file_backend>(backend.get(), [](sinks::text_file_backend*){}));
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