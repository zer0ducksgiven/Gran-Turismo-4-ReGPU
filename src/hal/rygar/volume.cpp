#include "hal/rygar/volume.h"

#include "hal/mod_car4.h"
#include "hal/modules.h"
#include "hal/rygar/circuit_page.h"
#include "hal/rygar/dealer.h"
#include "hal/rygar/features.h"
#include "hal/rygar/icons.h"
#include "hal/rygar/qualify_icon.h"

std::vector<hal::rygar::VolumeFile> hal::rygar::VolumeFiles(const ReadVolume& read)
{
    std::vector<VolumeFile> files;
    if (!ModuleOn(kId))
        return files;
    for (const Icon& i : kIcons) // for the pages that take a picture from the disc (event_page.cpp)
        if (const mods::Image picture = mods::ReadImage(i.png, i.size); !picture.empty())
            files.push_back({ "piece/rygar/" + std::string(i.name) + ".img", mods::MakePicture(picture, picture.w, picture.h, 256) });
    if (ModuleFeatureOn(kId, "qualifying"))
        if (const mods::Image icon = mods::ReadImage(kQualifyButtonPng, sizeof kQualifyButtonPng); !icon.empty())
            files.push_back({ "piece/rygar/qualify_button.img", mods::MakePicture(icon, icon.w, icon.h, 256) });
    if (ModuleFeatureOn(kId, "dealer"))
        DealerFiles(read, files);
    if (ModuleFeatureOn(kId, "circuit"))
        CircuitFiles(read, files);
    return files;
}
