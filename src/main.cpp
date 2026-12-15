#include <Geode/Geode.hpp>
#include "ui/DecoratorPopup.hpp"

using namespace geode::prelude;

$execute {
    listenForKeybindSettingPresses("open-menu-keybind", [](Keybind const&, bool down, bool repeat, double) {
        if (!down || repeat) return;
        if (auto* editor = LevelEditorLayer::get()) {
            if (auto* ui = editor->m_editorUI) {
                if (!CCDirector::sharedDirector()->getRunningScene()->getChildByID("auto-decorator-popup")) {
                    DecoratorPopup::create(ui)->show();
                }
            }
        }
    });
}
