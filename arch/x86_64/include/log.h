#ifndef KERNEL_LOG_H
#define KERNEL_LOG_H

#include <serial.h>

/* 参照 kern_levels.h：数值越小越严重 */
#define LOG_LEVEL_ERR 0
#define LOG_LEVEL_WARN 1
#define LOG_LEVEL_INFO 2
#define LOG_LEVEL_DEBUG 3

#ifndef LOG_LEVEL
#define LOG_LEVEL LOG_LEVEL_INFO
#endif

/* 参照 pr_fmt：调用文件可提前定义 #define pr_fmt(msg) "[serial] " msg */
#ifndef pr_fmt
#define pr_fmt(msg) msg
#endif

static inline void klog_write(int level, const char *prefix, const char *msg) {
    if (level <= LOG_LEVEL) {
        kputs(prefix);
        kputs(msg);
        kputs("\n");
    }
}

#define pr_err(msg) klog_write(LOG_LEVEL_ERR, "[ERR ] ", pr_fmt(msg))
#define pr_warn(msg) klog_write(LOG_LEVEL_WARN, "[WARN] ", pr_fmt(msg))
#define pr_info(msg) klog_write(LOG_LEVEL_INFO, "[INFO] ", pr_fmt(msg))
#define pr_debug(msg) klog_write(LOG_LEVEL_DEBUG, "[DBG ] ", pr_fmt(msg))

#endif