#include "DecoratorPopup.hpp"
#include "../core/DecoratorEngine.hpp"
#include <Geode/ui/ScrollLayer.hpp>
#include <Geode/ui/General.hpp>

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
    if (!Popup::init(440.f, 285.f)) return false;

    m_editorUI = ui;
    m_config = getPresetByIndex(0);

    this->setID("auto-decorator-popup");
    this->setTitle("Auto Decorator - 50 Estilos (GD 2.2091)");

    auto winSize = m_mainLayer->getContentSize();
    auto* menu = CCMenu::create();
    menu->setPosition({ 0.f, 0.f });
    m_mainLayer->addChild(menu);

    m_styleLabel = CCLabelBMFont::create("Estilo: KOCMOC", "goldFont.fnt");
    m_styleLabel->setScale(0.55f);
    m_styleLabel->setPosition({ winSize.width / 2.f, winSize.height - 46.f });
    m_mainLayer->addChild(m_styleLabel);

    CCSize listSize = { 205.f, 170.f };
    CCPoint listCenter = { 120.f, 142.f };

    auto* listBg = CCScale9Sprite::create("square02b_001.png");
    listBg->setColor({ 0, 0, 0 });
    listBg->setOpacity(110);
    listBg->setContentSize(listSize);
    listBg->setPosition(listCenter);
    m_mainLayer->addChild(listBg);

    auto* scroll = ScrollLayer::create(listSize);
    scroll->ignoreAnchorPointForPosition(false);
    scroll->setAnchorPoint({ 0.5f, 0.5f });
    scroll->setPosition(listCenter);
    scroll->m_contentLayer->setLayout(
        ColumnLayout::create()
            ->setGap(4.f)
            ->setAxisReverse(true)
            ->setAxisAlignment(AxisAlignment::End)
            ->setAutoGrowAxis(listSize.height)
    );
    m_mainLayer->addChild(scroll);

    auto* borders = ListBorders::create();
    borders->setContentSize(listSize);
    borders->setPosition(listCenter);
    m_mainLayer->addChild(borders);

    auto const& presets = getAllStylePresets();
    for (size_t i = 0; i < presets.size(); ++i) {
        auto const& p = presets[i];

        auto* rowNode = CCNode::create();
        rowNode->setContentSize({ listSize.width, 26.f });

        auto* rowMenu = CCMenu::create();
        rowMenu->setPosition({ 0.f, 0.f });
        rowMenu->setContentSize(rowNode->getContentSize());
        rowNode->addChild(rowMenu);

        auto* rowBg = CCScale9Sprite::create("GJ_button_04.png");
        rowBg->setContentSize({ listSize.width - 12.f, 24.f });

        auto* btn = CCMenuItemExt::createSpriteExtra(rowBg, [this, i](CCObject*) {
            bool prevGlow = m_config.useGlow;
            bool prevTriggers = m_config.generateTriggers;
            bool prevWhole = m_config.decorateWholeLevel;
            bool prev3D = m_config.use3DBevel;
            m_config = getPresetByIndex(static_cast<int>(i));
            m_config.useGlow = prevGlow;
            m_config.generateTriggers = prevTriggers;
            m_config.decorateWholeLevel = prevWhole;
            m_config.use3DBevel = prev3D;
            this->updateStyleUI();
        });
        btn->setPosition({ listSize.width / 2.f, 13.f });
        rowMenu->addChild(btn);

        auto addSwatch = [&](ccColor3B c, float x) {
            auto* sq = CCSprite::create("square02b_001.png");
            sq->setColor(c);
            sq->setScale(0.10f);
            sq->setPosition({ x, 12.f });
            rowBg->addChild(sq);
        };
        addSwatch(p.primaryColor, 14.f);
        addSwatch(p.secondaryColor, 26.f);
        addSwatch(p.glowColor, 38.f);

        auto* nameLbl = CCLabelBMFont::create(fmt::format("{}. {}", i + 1, p.name).c_str(), "bigFont.fnt");
        nameLbl->setAnchorPoint({ 0.f, 0.5f });
        nameLbl->setScale(0.32f);
        nameLbl->limitLabelWidth(135.f, 0.32f, 0.15f);
        nameLbl->setPosition({ 48.f, 12.f });
        rowBg->addChild(nameLbl);

        scroll->m_contentLayer->addChild(rowNode);
    }

    scroll->m_contentLayer->updateLayout();
    scroll->moveToTop();

    auto addToggle = [&](char const* label, bool initial, float y, std::function<void(bool)> cb) {
        auto* tog = CCMenuItemExt::createTogglerWithStandardSprites(0.7f, [cb](CCMenuItemToggler* sender) {
            cb(!sender->isToggled());
        });
        tog->toggle(initial);
        tog->setPosition({ 252.f, y });
        menu->addChild(tog);

        auto* lbl = CCLabelBMFont::create(label, "bigFont.fnt");
        lbl->setAnchorPoint({ 0.f, 0.5f });
        lbl->setScale(0.38f);
        lbl->setPosition({ 272.f, y });
        m_mainLayer->addChild(lbl);
    };

    addToggle("Glow y Blending", m_config.useGlow, 195.f, [this](bool v) { m_config.useGlow = v; });
    addToggle("Relieve 3D / Bevel", m_config.use3DBevel, 165.f, [this](bool v) { m_config.use3DBevel = v; });
    addToggle("Triggers (Color/Pulse)", m_config.generateTriggers, 135.f, [this](bool v) { m_config.generateTriggers = v; });
    addToggle("Todo el Nivel", m_config.decorateWholeLevel, 105.f, [this](bool v) { m_config.decorateWholeLevel = v; });

    auto* decoSpr = ButtonSprite::create("Decorar", 95, true, "goldFont.fnt", "GJ_button_01.png", 30.f, 0.65f);
    auto* decoBtn = CCMenuItemExt::createSpriteExtra(decoSpr, [this](CCObject*) {
        int count = DecoratorEngine::decorate(m_editorUI, m_config);
        if (count == 0) {
            FLAlertLayer::create("Auto Decorator", "Selecciona bloques primero o activa 'Todo el Nivel'.", "OK")->show();
        } else {
            Notification::create(fmt::format("{} aplicado ({} detalles)", m_config.name, count), NotificationIcon::Success)->show();
            this->onClose(nullptr);
        }
    });
    decoBtn->setPosition({ winSize.width / 2.f - 75.f, 28.f });
    menu->addChild(decoBtn);

    auto* copySpr = ButtonSprite::create("Copiar Plantilla", 120, true, "bigFont.fnt", "GJ_button_02.png", 30.f, 0.45f);
    auto* copyBtn = CCMenuItemExt::createSpriteExtra(copySpr, [this](CCObject*) {
        int count = DecoratorEngine::exportTemplateToClipboard(m_editorUI);
        if (count == 0) {
            FLAlertLayer::create("Copiar Plantilla", "Selecciona un tramo decorado primero (sin objetos de hitbox).", "OK")->show();
        } else {
            Notification::create(fmt::format("Copiados {} objetos deco al portapapeles", count), NotificationIcon::Success)->show();
        }
    });
    copyBtn->setPosition({ winSize.width / 2.f + 75.f, 28.f });
    menu->addChild(copyBtn);

    return true;
}

void DecoratorPopup::updateStyleUI() {
    m_styleLabel->setString(fmt::format("Estilo: {}", m_config.name).c_str());
}
