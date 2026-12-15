#include "DecoratorPopup.hpp"
#include "../core/DecoratorEngine.hpp"

using namespace geode::prelude;

DecoratorPopup* DecoratorPopup::create(EditorUI* ui) {
    auto ret = new DecoratorPopup();
    if (ret->init(ui)) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool DecoratorPopup::init(EditorUI* ui) {
    if (!Popup::init(360.f, 250.f)) return false;

    m_editorUI = ui;
    m_config = getPresetConfig(DecoStyle::NeonGlow);

    this->setID("auto-decorator-popup");
    this->setTitle("Auto Decorator (2.2091)");

    auto winSize = m_mainLayer->getContentSize();
    auto* menu = CCMenu::create();
    menu->setPosition({ 0.f, 0.f });
    m_mainLayer->addChild(menu);

    m_styleLabel = CCLabelBMFont::create("Estilo: Neon Glow", "goldFont.fnt");
    m_styleLabel->setScale(0.55f);
    m_styleLabel->setPosition({ winSize.width / 2.f, winSize.height - 55.f });
    m_mainLayer->addChild(m_styleLabel);

    auto addStyleBtn = [&](char const* text, DecoStyle style, float x) {
        auto* spr = ButtonSprite::create(text, 65, true, "bigFont.fnt", "GJ_button_04.png", 26.f, 0.45f);
        auto* btn = CCMenuItemExt::createSpriteExtra(spr, [this, style](CCObject*) {
            bool prevGlow = m_config.useGlow;
            bool prevTriggers = m_config.generateTriggers;
            bool prevWhole = m_config.decorateWholeLevel;
            m_config = getPresetConfig(style);
            m_config.useGlow = prevGlow;
            m_config.generateTriggers = prevTriggers;
            m_config.decorateWholeLevel = prevWhole;
            this->updateStyleUI();
        });
        btn->setPosition({ x, winSize.height - 88.f });
        menu->addChild(btn);
    };

    addStyleBtn("Modern", DecoStyle::Modern, 65.f);
    addStyleBtn("Neon", DecoStyle::NeonGlow, 142.f);
    addStyleBtn("Tech", DecoStyle::TechCyber, 218.f);
    addStyleBtn("Minimal", DecoStyle::Minimalist, 295.f);

    auto addToggle = [&](char const* label, bool initial, float y, std::function<void(bool)> cb) {
        auto* tog = CCMenuItemExt::createTogglerWithStandardSprites(0.75f, [cb](CCMenuItemToggler* sender) {
            cb(!sender->isToggled());
        });
        tog->toggle(initial);
        tog->setPosition({ 65.f, y });
        menu->addChild(tog);

        auto* lbl = CCLabelBMFont::create(label, "bigFont.fnt");
        lbl->setAnchorPoint({ 0.f, 0.5f });
        lbl->setScale(0.45f);
        lbl->setPosition({ 88.f, y });
        m_mainLayer->addChild(lbl);
    };

    addToggle("Usar Glow y Efectos", m_config.useGlow, 130.f, [this](bool val) { m_config.useGlow = val; });
    addToggle("Generar Triggers (Color/Pulse)", m_config.generateTriggers, 102.f, [this](bool val) { m_config.generateTriggers = val; });
    addToggle("Decorar Todo el Nivel", m_config.decorateWholeLevel, 74.f, [this](bool val) { m_config.decorateWholeLevel = val; });

    auto* decoSpr = ButtonSprite::create("Decorar", 110, true, "goldFont.fnt", "GJ_button_01.png", 32.f, 0.7f);
    auto* decoBtn = CCMenuItemExt::createSpriteExtra(decoSpr, [this](CCObject*) {
        int count = DecoratorEngine::decorate(m_editorUI, m_config);
        if (count == 0) {
            FLAlertLayer::create("Auto Decorator", "Selecciona objetos primero o activa 'Decorar Todo el Nivel'.", "OK")->show();
        } else {
            Notification::create(fmt::format("Decorado con éxito ({} objetos añadidos)", count), NotificationIcon::Success)->show();
            this->onClose(nullptr);
        }
    });
    decoBtn->setPosition({ winSize.width / 2.f, 32.f });
    menu->addChild(decoBtn);

    return true;
}

void DecoratorPopup::updateStyleUI() {
    switch (m_config.style) {
        case DecoStyle::Modern: m_styleLabel->setString("Estilo: Modern"); break;
        case DecoStyle::NeonGlow: m_styleLabel->setString("Estilo: Neon Glow"); break;
        case DecoStyle::TechCyber: m_styleLabel->setString("Estilo: Tech Cyber"); break;
        case DecoStyle::Minimalist: m_styleLabel->setString("Estilo: Minimalist"); break;
    }
}
