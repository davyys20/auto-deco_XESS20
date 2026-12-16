#pragma once
#include <Geode/Geode.hpp>
#include <Geode/utils/web.hpp>

class DecoratorPopup : public geode::Popup {
protected:
    EditorUI* m_editorUI = nullptr;
    geode::TextInput* m_promptInput = nullptr;
    cocos2d::CCLabelBMFont* m_statusLabel = nullptr;
    CCMenuItemSpriteExtra* m_generateBtn = nullptr;
    geode::async::TaskHolder<geode::utils::web::WebResponse> m_aiTask;

    bool m_useGlow = true;
    bool m_hideLayout = false;
    bool m_wholeLevel = false;
    bool m_useRefImage = false;
    bool m_isBusy = false;

    bool init(EditorUI* ui);
    void onGenerateAI(CCObject*);

public:
    static DecoratorPopup* create(EditorUI* ui);
};
