#pragma once
#include <Geode/Geode.hpp>
#include <Geode/ui/ScrollLayer.hpp>
#include "../styles/StylePresets.hpp"

class DecoratorPopup : public geode::Popup {
protected:
    EditorUI* m_editorUI = nullptr;
    StyleConfig m_config;
    int m_selectedPrefabIndex = -1;
    cocos2d::CCLabelBMFont* m_styleLabel = nullptr;
    geode::ScrollLayer* m_scroll = nullptr;
    CCMenuItemSpriteExtra* m_deleteBtn = nullptr;

    bool init(EditorUI* ui);
    void rebuildList();
    void updateStyleUI();

public:
    static DecoratorPopup* create(EditorUI* ui);
};
