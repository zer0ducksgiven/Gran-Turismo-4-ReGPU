#include "hal/menu_scripts.h"

#include <algorithm>

#include "hal/challenge.h"
#include "hal/rygar/scripts.h"
#include "hal/vspec.h"

bool hal::MenuScript(const char* path, std::string& text)
{
    bool changed = VspecFile(path, text); // (gives the text, or leaves it empty)
    if (!changed)
        text.clear();
    changed |= rygar::MenuFile(path, text);
    changed |= RunMenuFile(path, text);
    return changed;
}

std::vector<std::string> hal::MenuScriptFiles()
{
    std::vector<std::string> files = VspecFiles();
    for (std::string& f : rygar::MenuFiles())
        files.push_back(std::move(f));
    for (std::string& f : RunMenuFiles())
        files.push_back(std::move(f));
    std::sort(files.begin(), files.end());
    files.erase(std::unique(files.begin(), files.end()), files.end());
    return files;
}
