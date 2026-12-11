#include "log.h"

#include <windows.h>

#include <cstdarg>
#include <cstdio>
#include <mutex>
#include <string>

#include "paths.h"

void Log(const char *fmt, ...) {
    static std::mutex mutex;
    // The loader and the core both write this file, so both append; only the
    // loader starts it afresh, once per game start.
    static FILE *file = [] {
        std::string path = paths::data_dir() + "\\libfpv-VC.log";
#ifndef FPVLOG_APPEND
        if (FILE *f = std::fopen(path.c_str(), "w")) std::fclose(f);
#endif
        return std::fopen(path.c_str(), "a");
    }();
    if (!file) return;

    char line[2048];
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(line, sizeof line, fmt, args);
    va_end(args);

    std::lock_guard<std::mutex> lock(mutex);
    SYSTEMTIME t;
    GetLocalTime(&t);
    std::fprintf(file, "%02d:%02d:%02d.%03d %s\n", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds, line);
    std::fflush(file);
}
