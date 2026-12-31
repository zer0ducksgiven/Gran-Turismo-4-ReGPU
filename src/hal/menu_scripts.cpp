#include "hal/menu_scripts.h"

#include <algorithm>

#include "hal/campaign/runtime.h"

#include "hal/rygar/scripts.h"
#include "hal/vspec.h"

bool hal::MenuScript(const char* path, std::string& text)
{
    bool changed = VspecFile(path, text); // (gives the text, or leaves it empty)
    if (!changed)
        text.clear();
    changed |= rygar::MenuFile(path, text);
#if !GT4_SPECII
    changed |= campaign::MenuScript(path, text); // (last: the halls are the campaign's)
#endif
    return changed;
}

std::vector<std::string> hal::MenuScriptFiles()
{
    std::vector<std::string> files = VspecFiles();
    for (std::string& f : rygar::MenuFiles())
        files.push_back(std::move(f));
#if !GT4_SPECII
    for (std::string& f : campaign::MenuScriptFiles())
        files.push_back(std::move(f));
#endif
    std::sort(files.begin(), files.end());
    files.erase(std::unique(files.begin(), files.end()), files.end());
    return files;
}
