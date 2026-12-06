
#pragma once

#include <Windows.h>
#include <fstream>
#include <string>
#include <mutex>

namespace DIMOD
{
    inline std::mutex logMutex;

    inline void Log(const std::string& message)
    {
        std::lock_guard<std::mutex> lock(logMutex);

        char path[MAX_PATH]{};

        GetModuleFileNameA(
            nullptr,
            path,
            MAX_PATH
        );

        std::string logPath = path;

        size_t position = logPath.find_last_of("\\/");

        if (position != std::string::npos)
            logPath.resize(position + 1);

        logPath += "DIMOD.log";

        std::ofstream file(
            logPath,
            std::ios::app
        );

        if (file.is_open())
        {
            file << message << '\n';
        }
    }
}
