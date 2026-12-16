#pragma once
#include <Geode/Geode.hpp>

class DecoratorPopup : public geode::Popup {
protected:
    EditorUI* m_editorUI = nullptr;
    int m_activeTab = 0; // 0 = Image2GD, 1 = Modulos

    cocos2d::CCNode* m_tabImageNode = nullptr;
    cocos2d::CCNode* m_tabModNode = nullptr;

    // Image2GD controls
    int m_imgMaxObjs = 300;
    float m_imgWidthBlocks = 6.f;
    bool m_ignoreBlackBg = true;
    bool m_addGlowPass = true;
    cocos2d::CCLabelBMFont* m_imgCountLbl = nullptr;
    cocos2d::CCLabelBMFont* m_imgWidthLbl = nullptr;

    // Modulos controls
    bool m_hideLayout = true;
    bool m_useGlow = true;
    bool m_wholeLevel = false;
    cocos2d::CCLabelBMFont* m_slotLabels[3] = { nullptr, nullptr, nullptr };

    bool init(EditorUI* ui);
    void switchTab(int tab);
    void refreshLabels();

public:
    static DecoratorPopup* create(EditorUI* ui);
};
