#include "hal/menu_scripts.h"

#include <algorithm>

#include "hal/vspec.h"

bool hal::MenuScript(const char* path, std::string& text)
{
    return VspecFile(path, text);
}

std::vector<std::string> hal::MenuScriptFiles()
{
    std::vector<std::string> files = VspecFiles();
    std::sort(files.begin(), files.end());
    files.erase(std::unique(files.begin(), files.end()), files.end());
    return files;
}
