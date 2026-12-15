#pragma once
#include <Geode/Geode.hpp>
#include "../styles/StylePresets.hpp"

class DecoratorPopup : public geode::Popup {
protected:
    EditorUI* m_editorUI = nullptr;
    StyleConfig m_config;
    cocos2d::CCLabelBMFont* m_styleLabel = nullptr;

    bool init(EditorUI* ui);
    void updateStyleUI();

public:
    static DecoratorPopup* create(EditorUI* ui);
};
