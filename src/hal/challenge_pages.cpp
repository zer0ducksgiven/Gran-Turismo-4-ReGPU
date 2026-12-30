// The challenge run's changes to the menus (script_patch.h). Every one does nothing while no run is on.
#include "hal/challenge.h"

#include <algorithm>
#include <cstring>

#include "hal/script_patch.h"

namespace
{
using namespace hal::script;

// The title menu's entry, under Gran Turismo Mode and in its lettering
bool TitleEntry(std::string& t)
{
    return AddChild(t, { "TopRoot", "hidden" }, Node("Composite", Box("Challenge", "0 0 320 24", "has_script digit {1}\n" + Children({
        Node("TextFace", "name string {\"label\"}\nskew vector {-16 0}\nfont string {\"hb_24\"}\nscale_x digit {0.9}\nscale_y digit {0.9}\nshadow digit {2}\ntext string {\"Challenge Run\"}\n") }))));
}
bool TitleScript(std::string& d)
{
    std::string now = d;
    // coming to the title menu ends a run's hold on the career; then the entry goes in the list
    if (!InsertText(now, "onInitialize", "button_list|SelectBox", 0, {}, R"(
            main::menu::MUtility::GetFormatString("@synth", "run:leave");
            runHas = 0;
            runI = 0;
            runList = [];
            while (runI < button_list.size) {
                runButton = button_list[runI];
                runList.push(runButton);
                if (runButton.name == "Challenge") { runHas = 1; }
                if (runButton.name == "GTmode") { runList.push(hidden::Challenge); }
                runI = runI + 1;
            }
            if (runHas == 0) { global button_list = runList; }
        )"))
        return false;
    const Lines entry{
        FunctionText("onFocusEnter", { "context", "event" }, R"(
            event.widget.actor.out = 0;
            event.widget["label"].actor.out = 0;
        )"),
        FunctionText("onFocusLeave", { "context", "event" }, R"(
            event.widget.actor.out = 1;
            event.widget["label"].actor.out = 1;
        )"),
        FunctionText("onActivate", { "context", "event", "item" }, R"(
            global timeout_enable = 0;
            how = main::menu::MUtility::GetFormatString("@synth", "run:enter");
            if (how == "") {
                main::sound.play("disable");
                global timeout_enable = 1;
                return 2;
            }
            main::sound.play("return");
            if (how == "load") {
                manager = main::menu::MMemoryCardManager("MODE_LOAD_GAME");
                startMcWatcher(context, manager);
                setProgress(context, manager.progress);
                openProgressDialog(context, translateMc(context, "now_loading"));
                r = manager.getNewFile().load(manager);
                closeProgressDialog(context);
                endMcWatcher();
                if (r != "OK") {
                    main::menu::MUtility::GetFormatString("@synth", "run:leave");
                    openConfirmDialog(context, 2, "The challenge run can't be read.");
                    global timeout_enable = 1;
                    return 2;
                }
                manager.clearAutoSaveDisabled();
                main::menu::MMemoryCardManager::setExistValidGameData(1);
                main::menu::MUtility::GetFormatString("@synth", "run:loaded");
                main::game.next_menu_project = "gtmode";
                main::game.next_menu_arg = "";
                start_page(context, nil);
                return 2;
            }
            cg = main::menu::MCarGarage("minica_dungun_zz_89");
            cg.makeUsed(7, 0, -1);
            cg.updateCurrentStatus();
            place = main::game.garage.addUsedCar(cg);
            main::game.money = 3000;
            main::game.garage.setRidingCar(place, cg);
            manager = main::menu::MMemoryCardManager("MODE_SAVE_GAME");
            startMcWatcher(context, manager);
            setProgress(context, manager.progress);
            openProgressDialog(context, translateMc(context, "now_saving"));
            r = manager.getNewFile().saveNew(manager, translateMc(context, "FILENAME|game_data"));
            closeProgressDialog(context);
            endMcWatcher();
            if (r != "OK") {
                main::menu::MUtility::GetFormatString("@synth", "run:leave");
                openConfirmDialog(context, 2, "The challenge run can't be saved.");
                global timeout_enable = 1;
                return 2;
            }
            manager.clearAutoSaveDisabled();
            main::menu::MMemoryCardManager::setExistValidGameData(1);
            main::menu::MUtility::GetFormatString("@synth", "run:started");
            main::menu::MUtility::GetFormatString("@synth", "run:name|" + place.toString());
            main::game.next_menu_project = "boot";
            main::game.next_menu_arg = "EntryRoot";
            start_page(context, nil);
            return 2;
        )") };
    if (!AddFunctions(now, { "ArcadeProject", "TopRoot", "hidden", "Challenge" }, entry, true, { "ArcadeProject", "TopRoot", "hidden", "ReplayTheater" }))
        return false;
    d.swap(now);
    return true;
}

// GT4's name screen, for a car
bool NameScreen(std::string& d)
{
    std::string now = d;
    Function f;
    if (!Find(now, "onInitialize", "setCase|key_enter", f) || !InsertText(now, "onInitialize", "setCase|key_enter", f.list.size() - 1, {}, R"(
            if (main::menu::MUtility::GetFormatString("@synth", "run:naming") == "1") {
                EntryRoot::Title::label.text = "Name your car";
                ToolTip::tip.value = "Give your car a name of up to 10 letters.";
            }
        )") ||
        !InsertText(now, "do_enter", "username", 0, { { "context", 0 } }, R"(
            if (main::menu::MUtility::GetFormatString("@synth", "run:naming") == "1") {
                runName = EntryRoot::Keyboard::input.value;
                if (runName == "") {
                    main::sound.play("disable");
                    return 0;
                }
                main::sound.play("ok");
                if (!openConfirmDialog(context, 1, "Call your car " + runName + "?")) { return 0; }
                main::menu::MUtility::GetFormatString("@synth", "run:named|" + runName);
                main::game.next_menu_project = "gtmode";
                main::game.next_menu_arg = "";
                start_page(context, nil);
                return 0;
            }
        )"))
        return false;
    d.swap(now);
    return true;
}

// The car's own name at the top of GT Mode's pages
bool HeaderName(std::string& d)
{
    return InsertText(d, "refreshRideCar", "riding_car|abbreviate", 0, {}, R"(
            runName = "";
            if (main::menu::MUtility::GetFormatString("@synth", "run:on") == "1") {
                if (main::game.garage.hasRidingCar()) { runName = main::menu::MUtility::GetFormatString("@synth", "run:car|" + main::game.garage.riding_car.getGarageIndex().toString()); }
            }
        )") && [&] {
        Function f;
        if (!Find(d, "refreshRideCar", "riding_car|abbreviate", f))
            return false;
        const size_t at = After(d, f, kAttributePush, Text("abbreviate"), kPop); // (after the car's own short name)
        const std::string own = Word(1) + Text("runName");
        uint32_t slot = ~0u;
        for (const Instruction& i : f.list)
            if (i.op == kVariablePush && !d.compare(i.operands, own.size(), own))
                memcpy(&slot, &d[i.operands + own.size()], 4);
        return slot != ~0u && at < f.list.size() && InsertText(d, "refreshRideCar", "riding_car|abbreviate", at, { { "runName", slot }, { "root", 0 } }, R"(
            if (runName != "") { root["Common"]["Header"]["Car"]["label"].text = runName; }
        )");
    }();
}

// No second try after a race: its result stands
bool NoRetry(std::string& d)
{
    const char* known = "AfterRoot|default_quick";
    Function f;
    return InsertText(d, "onInitialize", known, 0, {}, R"(
            AfterRoot::Buttons::Start.visible = main::menu::MUtility::GetFormatString("@synth", "run:on") != "1";
        )") && Find(d, "onInitialize", known, f) && InsertText(d, "onInitialize", known, f.list.size() - 1, {}, R"(
            if (main::menu::MUtility::GetFormatString("@synth", "run:on") == "1") { AfterRoot.setFocus(AfterRoot::Buttons::Exit); }
        )");
}

constexpr Patch kPatches[] = {
    { "projects/arcade/arcade.mproject", "Challenge Run on the title menu, its entry", TitleEntry, "" },
    { "projects/arcade/arcade.adc", "Challenge Run on the title menu", TitleScript, "" },
    { "projects/boot/boot.adc", "The name screen for a car", NameScreen, "" },
    { "projects/gtmode/gtmode.adc", "Your car's own name at the top of the pages", HeaderName, "" },
    { "projects/quick-event/quick-event.adc", "No second try after a race", NoRetry, "" },
};
}

bool hal::RunMenuFile(const char* path, std::string& text)
{
    return Apply(path, text, kPatches, "run", "", [](const Patch&) { return std::string(); });
}
std::vector<std::string> hal::RunMenuFiles()
{
    std::vector<std::string> files;
    for (const Patch& p : kPatches)
        files.push_back(p.file);
    return files;
}
