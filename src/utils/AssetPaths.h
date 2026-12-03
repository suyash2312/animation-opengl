#pragma once

#include <filesystem>
#include <string_view>

namespace AssetPaths
{
    // Resolve assets from the current working directory first. If the program
    // was launched elsewhere, fall back to the source tree used at build time.
    inline std::filesystem::path resolve(std::string_view relativePath)
    {
        const std::filesystem::path relative(relativePath);
        std::error_code error;

        if (std::filesystem::exists(relative, error) && !error)
            return std::filesystem::absolute(relative);

#ifdef SMARTCITY_SOURCE_DIR
        const std::filesystem::path sourcePath =
            std::filesystem::path(SMARTCITY_SOURCE_DIR) / relative;
        error.clear();
        if (std::filesystem::exists(sourcePath, error) && !error)
            return sourcePath;
#endif

        // Return the conventional relative path so the caller's error message
        // still names the expected asset when neither location contains it.
        return relative;
    }
}
